#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace moonpassword::logic {

struct StartupOptions {
    static constexpr std::string_view kMinimizedFlag = "--minimized";
    bool minimized{false};

    [[nodiscard]] static StartupOptions parse(const std::vector<std::string>& args);
};

namespace auto_start_command {
inline constexpr std::wstring_view kRunKeyPath =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr std::wstring_view kValueName = L"MoonPassword";

[[nodiscard]] std::string build(std::string_view exe_path);
[[nodiscard]] bool matches(std::string_view stored, std::string_view exe_path);
} // namespace auto_start_command

[[nodiscard]] std::filesystem::path resolve_data_dir();
[[nodiscard]] std::string compute_instance_suffix(const std::filesystem::path& data_dir,
                                                  bool has_override);
[[nodiscard]] bool has_data_dir_override();
[[nodiscard]] std::string sha256_hex_prefix4(std::string_view data);

} // namespace moonpassword::logic
