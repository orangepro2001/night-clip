#include "moonpassword/logic/key_store.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <fstream>
#include <random>

#include "moonpassword/logic/strings.hpp"

namespace moonpassword::logic {

namespace {
constexpr std::string_view kB64Alphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

bool const_time_equals(const std::vector<std::uint8_t>& a, const std::vector<std::uint8_t>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    unsigned char diff = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    }
    return diff == 0;
}

std::expected<std::vector<std::uint8_t>, std::string>
read_file_bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        return std::unexpected(path.string() + " cannot be read");
    }
    const auto sz = in.tellg();
    if (sz < 0) {
        return std::unexpected(path.string() + " cannot be read");
    }
    in.seekg(0);
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(sz));
    if (!buf.empty() && !in.read(reinterpret_cast<char*>(buf.data()), sz)) {
        return std::unexpected(path.string() + " read failed");
    }
    return buf;
}

std::optional<std::vector<std::uint8_t>> try_read_plain(const std::filesystem::path& path) {
    auto bytes = read_file_bytes(path);
    if (!bytes) {
        return std::nullopt;
    }
    std::string text(bytes->begin(), bytes->end());
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.pop_back();
    }
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    auto decoded = base64_decode(std::string_view(text).substr(start));
    if (!decoded || decoded->size() != DpapiKeyStore::kKeyBytes) {
        return std::nullopt;
    }
    return decoded;
}

std::vector<std::uint8_t> default_random_bytes() {
    std::vector<std::uint8_t> buf(DpapiKeyStore::kKeyBytes);
    std::random_device rd;
    for (auto& b : buf) {
        b = static_cast<std::uint8_t>(rd() & 0xFF);
    }
    return buf;
}

void wipe_vec(std::vector<std::uint8_t>& v) noexcept {
    if (!v.empty()) {
        secure_zero(v.data(), v.size());
        v.clear();
    }
}
} // namespace

void secure_zero(void* ptr, std::size_t size) noexcept {
    if (ptr == nullptr || size == 0) {
        return;
    }
    volatile unsigned char* p = static_cast<volatile unsigned char*>(ptr);
    for (std::size_t i = 0; i < size; ++i) {
        p[i] = 0;
    }
}

void secure_zero_string(std::string& s) noexcept {
    if (!s.empty()) {
        secure_zero(s.data(), s.size());
        s.clear();
    }
}

std::string base64_encode(const std::vector<std::uint8_t>& bytes) {
    std::string out;
    out.reserve(((bytes.size() + 2) / 3) * 4);
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        const std::uint32_t b0 = bytes[i];
        const std::uint32_t b1 = (i + 1 < bytes.size()) ? bytes[i + 1] : 0;
        const std::uint32_t b2 = (i + 2 < bytes.size()) ? bytes[i + 2] : 0;
        const std::uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
        out.push_back(kB64Alphabet[(triple >> 18) & 0x3F]);
        out.push_back(kB64Alphabet[(triple >> 12) & 0x3F]);
        out.push_back((i + 1 < bytes.size()) ? kB64Alphabet[(triple >> 6) & 0x3F] : '=');
        out.push_back((i + 2 < bytes.size()) ? kB64Alphabet[triple & 0x3F] : '=');
    }
    return out;
}

std::optional<std::vector<std::uint8_t>> base64_decode(std::string_view b64) {
    if (b64.empty()) {
        return std::vector<std::uint8_t>{};
    }
    if (b64.size() % 4 != 0) {
        return std::nullopt;
    }
    static constexpr auto build_table = []() {
        std::array<int, 256> t{};
        t.fill(-1);
        for (int i = 0; i < 64; ++i) {
            t[static_cast<unsigned char>(kB64Alphabet[static_cast<std::size_t>(i)])] = i;
        }
        return t;
    };
    static constexpr std::array<int, 256> kTable = build_table();

    std::size_t out_len = (b64.size() / 4) * 3;
    if (b64[b64.size() - 1] == '=') {
        --out_len;
    }
    if (b64[b64.size() - 2] == '=') {
        --out_len;
    }
    std::vector<std::uint8_t> out;
    out.reserve(out_len);
    for (std::size_t i = 0; i < b64.size(); i += 4) {
        int vals[4]{};
        int pads = 0;
        for (int j = 0; j < 4; ++j) {
            const char c = b64[i + static_cast<std::size_t>(j)];
            if (c == '=') {
                if (i + 4 != b64.size() || j < 2) {
                    return std::nullopt;
                }
                vals[j] = 0;
                ++pads;
            } else {
                const int d = kTable[static_cast<unsigned char>(c)];
                if (d < 0 || pads > 0) {
                    return std::nullopt;
                }
                vals[j] = d;
            }
        }
        const std::uint32_t triple = (static_cast<std::uint32_t>(vals[0]) << 18) |
                                     (static_cast<std::uint32_t>(vals[1]) << 12) |
                                     (static_cast<std::uint32_t>(vals[2]) << 6) |
                                     static_cast<std::uint32_t>(vals[3]);
        out.push_back(static_cast<std::uint8_t>((triple >> 16) & 0xFF));
        if (pads < 2) {
            out.push_back(static_cast<std::uint8_t>((triple >> 8) & 0xFF));
        }
        if (pads < 1) {
            out.push_back(static_cast<std::uint8_t>(triple & 0xFF));
        }
    }
    return out;
}

void KeyLoadResult::wipe() noexcept { secure_zero_string(key_base64); }

std::expected<KeyLoadResult, std::string>
DpapiKeyStore::load_or_create(const std::filesystem::path& data_dir) {
    std::error_code ec;
    std::filesystem::create_directories(data_dir, ec);
    if (ec) {
        return std::unexpected("Cannot create data dir: " + ec.message());
    }

    const auto dpapi_path = data_dir / kDpapiFileName;
    const auto plain_path = data_dir / kPlainFileName;

    if (std::filesystem::exists(dpapi_path, ec)) {
        auto key_res = read_protected(dpapi_path);
        if (!key_res) {
            return std::unexpected(key_res.error());
        }
        if (std::filesystem::exists(plain_path, ec)) {
            if (auto old = try_read_plain(plain_path)) {
                if (const_time_equals(*old, *key_res)) {
                    std::filesystem::remove(plain_path, ec);
                }
                wipe_vec(*old);
            }
        }
        KeyLoadResult res{.key_base64 = base64_encode(*key_res), .source = KeySource::Dpapi};
        wipe_vec(*key_res);
        return res;
    }

    if (std::filesystem::exists(plain_path, ec)) {
        auto plain = try_read_plain(plain_path);
        if (!plain) {
            return std::unexpected(plain_path.string() +
                                   " is not a valid 32-byte base64 key; refusing to replace it.");
        }
        auto wr = write_protected(dpapi_path, *plain);
        if (wr) {
            std::filesystem::remove(plain_path, ec);
            KeyLoadResult res{.key_base64 = base64_encode(*plain), .source = KeySource::Migrated};
            wipe_vec(*plain);
            return res;
        }
        std::filesystem::remove(data_dir / (std::string(kDpapiFileName) + ".tmp"), ec);
        KeyLoadResult res{
            .key_base64 = base64_encode(*plain),
            .source = KeySource::PlaintextFallback,
            .warning = std::string(strings::kKeyMigrationWarning),
        };
        wipe_vec(*plain);
        return res;
    }

    std::vector<std::uint8_t> fresh = random_fn_ ? random_fn_() : default_random_bytes();
    if (fresh.size() != kKeyBytes) {
        wipe_vec(fresh);
        return std::unexpected("internal: wrong key size");
    }
    auto wr = write_protected(dpapi_path, fresh);
    if (!wr) {
        std::filesystem::remove(data_dir / (std::string(kDpapiFileName) + ".tmp"), ec);
        if (std::filesystem::exists(dpapi_path, ec)) {
            auto existing = read_protected(dpapi_path);
            wipe_vec(fresh);
            if (!existing) {
                return std::unexpected(existing.error());
            }
            KeyLoadResult res{.key_base64 = base64_encode(*existing), .source = KeySource::Dpapi};
            wipe_vec(*existing);
            return res;
        }
        wipe_vec(fresh);
        return std::unexpected(wr.error());
    }
    KeyLoadResult res{.key_base64 = base64_encode(fresh), .source = KeySource::Created};
    wipe_vec(fresh);
    return res;
}

std::expected<std::vector<std::uint8_t>, std::string>
DpapiKeyStore::read_protected(const std::filesystem::path& path) {
    auto blob = read_file_bytes(path);
    if (!blob) {
        return std::unexpected(blob.error() + "; refusing to replace it.");
    }
    auto key = protector_.unprotect(*blob);
    if (!key) {
        return std::unexpected(
            path.string() + " cannot be decrypted (" + key.error() +
            "); refusing to replace it because the existing database could no longer be opened.");
    }
    if (key->size() != kKeyBytes) {
        wipe_vec(*key);
        return std::unexpected(path.string() +
                               " does not contain a 32-byte key; refusing to replace it.");
    }
    return key;
}

std::expected<void, std::string>
DpapiKeyStore::write_protected(const std::filesystem::path& path,
                               const std::vector<std::uint8_t>& key) {
    auto blob = protector_.protect(key);
    if (!blob) {
        return std::unexpected(blob.error());
    }
    const auto tmp = std::filesystem::path(path.string() + ".tmp");
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            return std::unexpected("Cannot open " + tmp.string() + " for writing");
        }
        if (!blob->empty()) {
            out.write(reinterpret_cast<const char*>(blob->data()),
                      static_cast<std::streamsize>(blob->size()));
        }
        out.flush();
        if (!out) {
            return std::unexpected("Failed writing " + tmp.string());
        }
    }
    auto read_back = read_file_bytes(tmp);
    if (!read_back) {
        return std::unexpected(read_back.error());
    }
    auto plain_back = protector_.unprotect(*read_back);
    if (!plain_back) {
        return std::unexpected("DPAPI round-trip decrypt failed: " + plain_back.error());
    }
    const bool same = const_time_equals(*plain_back, key);
    wipe_vec(*plain_back);
    if (!same) {
        return std::unexpected("DPAPI round-trip returned a different key");
    }
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) {
        return std::unexpected("target key file already exists");
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        return std::unexpected("Failed moving protected key into place: " + ec.message());
    }
    return {};
}

} // namespace moonpassword::logic
