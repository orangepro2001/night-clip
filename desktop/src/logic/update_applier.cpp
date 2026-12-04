#include "moonpassword/logic/update_applier.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <random>
#include <thread>

#include <miniz.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace moonpassword::logic {

namespace {
std::string random_hex16() {
    static constexpr char kHex[] = "0123456789abcdef";
    std::random_device rd;
    std::string out;
    out.reserve(16);
    for (int i = 0; i < 8; ++i) {
        const auto v = rd();
        out.push_back(kHex[(v >> 4) & 0xF]);
        out.push_back(kHex[v & 0xF]);
    }
    return out;
}

bool is_path_under(const std::filesystem::path& child, const std::filesystem::path& root) {
    const auto nc = child.lexically_normal();
    const auto nr = root.lexically_normal();
    auto it_r = nr.begin();
    auto it_c = nc.begin();
    for (; it_r != nr.end(); ++it_r, ++it_c) {
        if (it_r->empty() || *it_r == ".") {
            continue;
        }
        if (it_c == nc.end() || *it_c != *it_r) {
            return false;
        }
    }
    return true;
}

bool default_wait_for_pid(int pid, std::chrono::milliseconds timeout) {
#ifdef _WIN32
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
    if (h == nullptr) {
        return true; // already exited
    }
    const DWORD wait_ms =
        static_cast<DWORD>(std::clamp<std::int64_t>(timeout.count(), 0, 0x7FFFFFFFLL));
    const DWORD rc = WaitForSingleObject(h, wait_ms);
    CloseHandle(h);
    return rc == WAIT_OBJECT_0;
#else
    (void)pid;
    (void)timeout;
    return true;
#endif
}

template <typename Fn> bool retry_io(Fn&& fn, std::error_code& ec) {
    for (int attempt = 0; attempt < 10; ++attempt) {
        ec.clear();
        if (fn(ec)) {
            return true;
        }
        if (attempt + 1 < 10) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    }
    return false;
}

std::string path_to_utf8(const std::filesystem::path& p) {
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

std::filesystem::path utf8_to_path(std::string_view s) {
    return std::filesystem::path(
        std::u8string_view(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}
} // namespace

std::optional<ApplyArgs> UpdateApplier::try_parse_apply_args(const std::vector<std::string>& args) {
    bool found_flag = false;
    std::string pid_str;
    std::string target_str;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == kApplyFlag) {
            found_flag = true;
        } else if (args[i] == "--pid" && i + 1 < args.size()) {
            pid_str = args[i + 1];
        } else if (args[i] == "--target" && i + 1 < args.size()) {
            target_str = args[i + 1];
        }
    }
    if (!found_flag || pid_str.empty() || target_str.empty()) {
        return std::nullopt;
    }
    int pid = 0;
    try {
        std::size_t idx = 0;
        pid = std::stoi(pid_str, &idx);
        if (idx != pid_str.size() || pid <= 0) {
            return std::nullopt;
        }
    } catch (...) {
        return std::nullopt;
    }
    return ApplyArgs{.pid = pid, .target_dir = utf8_to_path(target_str)};
}

std::expected<std::filesystem::path, std::string>
UpdateApplier::stage(const std::filesystem::path& zip_path,
                     const std::filesystem::path& staging_root) {
    std::error_code ec;
    auto stage_dir = std::filesystem::weakly_canonical(staging_root, ec) / random_hex16();
    ec.clear();
    std::filesystem::create_directories(stage_dir, ec);
    if (ec) {
        return std::unexpected("Cannot create staging directory: " + ec.message());
    }

    auto cleanup_on_err =
        [&](std::string msg) -> std::expected<std::filesystem::path, std::string> {
        std::error_code rm_ec;
        std::filesystem::remove_all(stage_dir, rm_ec);
        return std::unexpected(std::move(msg));
    };

    mz_zip_archive zip{};
    const std::string zip_utf8 = path_to_utf8(zip_path);
    if (!mz_zip_reader_init_file(&zip, zip_utf8.c_str(), 0)) {
        return cleanup_on_err("Failed to open update archive");
    }

    struct ZipGuard {
        mz_zip_archive* z;
        ~ZipGuard() { mz_zip_reader_end(z); }
    } guard{&zip};

    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    if (count > static_cast<mz_uint>(kMaxEntries)) {
        return cleanup_on_err("update package has too many files");
    }

    std::uint64_t total_bytes = 0;
    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat st{};
        if (!mz_zip_reader_file_stat(&zip, i, &st)) {
            return cleanup_on_err("Failed reading zip entry metadata");
        }
        const std::string entry_name(st.m_filename);
        if (entry_name.empty()) {
            continue;
        }
        if (entry_name.front() == '/' || entry_name.front() == '\\' ||
            (entry_name.size() >= 2 && entry_name[1] == ':')) {
            return cleanup_on_err("update package entry escapes the folder: " + entry_name);
        }
        total_bytes += st.m_uncomp_size;
        if (total_bytes > kMaxExtractedBytes) {
            return cleanup_on_err("update package is too large");
        }
        const std::filesystem::path rel = utf8_to_path(entry_name);
        const std::filesystem::path dest = (stage_dir / rel).lexically_normal();
        if (!is_path_under(dest, stage_dir) || dest == stage_dir) {
            return cleanup_on_err("update package entry escapes the folder: " + entry_name);
        }

        if (mz_zip_reader_is_file_a_directory(&zip, i) || entry_name.back() == '/' ||
            entry_name.back() == '\\') {
            std::filesystem::create_directories(dest, ec);
            if (ec) {
                return cleanup_on_err("Failed creating directory: " + ec.message());
            }
            continue;
        }

        std::filesystem::create_directories(dest.parent_path(), ec);
        if (ec) {
            return cleanup_on_err("Failed creating parent directory: " + ec.message());
        }
        if (std::filesystem::exists(dest, ec)) {
            return cleanup_on_err("Duplicate entry in update archive: " + entry_name);
        }
        const std::string dest_utf8 = path_to_utf8(dest);
        if (!mz_zip_reader_extract_to_file(&zip, i, dest_utf8.c_str(), 0)) {
            return cleanup_on_err("Failed extracting update entry: " + entry_name);
        }
    }

    if (!std::filesystem::exists(stage_dir / kExeName, ec)) {
        return cleanup_on_err(std::string("update package does not contain ") + kExeName);
    }
    return stage_dir;
}

std::expected<void, std::string> UpdateApplier::apply(const std::filesystem::path& staged_dir,
                                                      const std::filesystem::path& target_dir,
                                                      int wait_for_pid,
                                                      std::chrono::milliseconds timeout,
                                                      const WaitPidFn& wait_fn) {
    std::error_code ec;
    const auto s_norm = std::filesystem::weakly_canonical(staged_dir, ec);
    const auto t_norm = std::filesystem::weakly_canonical(target_dir, ec);
    if (!s_norm.empty() && s_norm == t_norm) {
        return std::unexpected("staging and target folders are the same");
    }
    if (!std::filesystem::exists(staged_dir / kExeName, ec)) {
        return std::unexpected(std::string(kExeName) + " missing from the staged update");
    }

    const bool exited =
        wait_fn ? wait_fn(wait_for_pid, timeout) : default_wait_for_pid(wait_for_pid, timeout);
    if (!exited) {
        return std::unexpected("the running MoonPassword did not exit in time");
    }

    std::filesystem::create_directories(target_dir, ec);
    if (ec) {
        return std::unexpected("Cannot create target directory: " + ec.message());
    }

    struct MovedBackup {
        std::filesystem::path dest;
        std::filesystem::path backup;
    };
    std::vector<MovedBackup> moved_aside;
    std::vector<std::filesystem::path> created;

    auto rollback = [&]() {
        std::error_code rb_ec;
        for (const auto& p : created) {
            std::filesystem::remove(p, rb_ec);
        }
        for (const auto& m : moved_aside) {
            std::filesystem::remove(m.dest, rb_ec);
            std::filesystem::rename(m.backup, m.dest, rb_ec);
        }
    };

    for (std::filesystem::recursive_directory_iterator it(staged_dir, ec), end; it != end && !ec;
         it.increment(ec)) {
        if (!it->is_regular_file(ec)) {
            continue;
        }
        const auto rel = std::filesystem::relative(it->path(), staged_dir, ec);
        if (ec) {
            rollback();
            return std::unexpected("Failed computing relative path: " + ec.message());
        }
        const auto dest = target_dir / rel;
        std::filesystem::create_directories(dest.parent_path(), ec);
        if (ec) {
            rollback();
            return std::unexpected("Failed creating directory: " + ec.message());
        }
        if (std::filesystem::exists(dest, ec)) {
            auto backup = dest;
            backup += ".old";
            const bool moved = retry_io(
                [&](std::error_code& rec) {
                    std::filesystem::remove(backup, rec);
                    rec.clear();
                    std::filesystem::rename(dest, backup, rec);
                    return !rec;
                },
                ec);
            if (!moved) {
                rollback();
                return std::unexpected("Failed backing up existing file: " + ec.message());
            }
            moved_aside.push_back(MovedBackup{.dest = dest, .backup = backup});
        }
        const bool copied = retry_io(
            [&](std::error_code& cec) {
                return std::filesystem::copy_file(it->path(), dest,
                                                  std::filesystem::copy_options::none, cec);
            },
            ec);
        if (!copied) {
            rollback();
            return std::unexpected("Failed copying update file: " + ec.message());
        }
        created.push_back(dest);
    }
    if (ec) {
        rollback();
        return std::unexpected("Failed iterating staged files: " + ec.message());
    }

    for (const auto& m : moved_aside) {
        std::error_code rm_ec;
        std::filesystem::remove(m.backup, rm_ec);
    }
    return {};
}

void UpdateApplier::cleanup(const std::filesystem::path& staging_root,
                            const std::filesystem::path& target_dir) {
    std::error_code ec;
    if (std::filesystem::exists(staging_root, ec)) {
        std::filesystem::remove_all(staging_root, ec);
    }
    if (!std::filesystem::exists(target_dir, ec)) {
        return;
    }
    std::vector<std::filesystem::path> old_files;
    for (std::filesystem::recursive_directory_iterator it(target_dir, ec), end; it != end && !ec;
         it.increment(ec)) {
        if (it->is_regular_file(ec) && it->path().extension() == ".old") {
            old_files.push_back(it->path());
        }
    }
    for (const auto& f : old_files) {
        std::filesystem::remove(f, ec);
    }
}

} // namespace moonpassword::logic
