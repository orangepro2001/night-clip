#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace moonpassword::logic {

struct ShellPrefs {
    static constexpr std::string_view kFileName = "shell.json";

    bool first_run_done{false};
    bool notifications{true};
    bool prevent_capture{true};
    std::string theme{"system"}; // system, light, dark
    std::optional<std::string> accent;
    bool sidebar_open{true};
    std::string ssh_notify{"first"}; // first, all, off
    std::optional<std::string> git_ssh_command_set;

    [[nodiscard]] static std::string normalize_theme(std::string_view value);
    [[nodiscard]] static std::string normalize_ssh_notify(std::string_view value);
    [[nodiscard]] static std::optional<std::string> normalize_accent(std::string_view value);

    [[nodiscard]] static ShellPrefs load(const std::filesystem::path& data_dir);
    void save(const std::filesystem::path& data_dir) const;
};

} // namespace moonpassword::logic
