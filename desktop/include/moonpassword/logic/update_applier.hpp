#pragma once

#include <chrono>
#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace moonpassword::logic {

struct ApplyArgs {
    int pid{0};
    std::filesystem::path target_dir;
};

class UpdateApplier {
  public:
    static constexpr const char* kExeName = "MoonPassword.exe";
    static constexpr const char* kApplyFlag = "--apply-update";
    static constexpr std::uint64_t kMaxExtractedBytes = 1ULL << 30; // 1 GiB
    static constexpr int kMaxEntries = 5000;

    [[nodiscard]] static std::optional<ApplyArgs>
    try_parse_apply_args(const std::vector<std::string>& args);

    [[nodiscard]] static std::expected<std::filesystem::path, std::string>
    stage(const std::filesystem::path& zip_path, const std::filesystem::path& staging_root);

    using WaitPidFn = std::function<bool(int pid, std::chrono::milliseconds timeout)>;

    [[nodiscard]] static std::expected<void, std::string>
    apply(const std::filesystem::path& staged_dir, const std::filesystem::path& target_dir,
          int wait_for_pid, std::chrono::milliseconds timeout, const WaitPidFn& wait_fn = {});

    static void cleanup(const std::filesystem::path& staging_root,
                        const std::filesystem::path& target_dir);
};

} // namespace moonpassword::logic
