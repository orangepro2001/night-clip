#include "moonpassword/logic/shell_prefs.hpp"

#include <cctype>
#include <fstream>

#include <nlohmann/json.hpp>

namespace moonpassword::logic {

namespace {
char upper_ascii(char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }
bool is_hex_digit(char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }
} // namespace

std::string ShellPrefs::normalize_theme(std::string_view value) {
    if (value == "light" || value == "dark") {
        return std::string(value);
    }
    return "system";
}

std::string ShellPrefs::normalize_ssh_notify(std::string_view value) {
    if (value == "all" || value == "off") {
        return std::string(value);
    }
    return "first";
}

std::optional<std::string> ShellPrefs::normalize_accent(std::string_view value) {
    if (value.size() != 7 || value[0] != '#') {
        return std::nullopt;
    }
    std::string out = "#";
    for (std::size_t i = 1; i < 7; ++i) {
        if (!is_hex_digit(value[i])) {
            return std::nullopt;
        }
        out.push_back(upper_ascii(value[i]));
    }
    return out;
}

ShellPrefs ShellPrefs::load(const std::filesystem::path& data_dir) {
    ShellPrefs prefs;
    const auto path = data_dir / kFileName;
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return prefs;
    }
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto doc = nlohmann::json::parse(content, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return prefs;
    }
    auto get_bool = [&](const char* k, bool def) {
        return doc.contains(k) && doc.at(k).is_boolean() ? doc.at(k).get<bool>() : def;
    };
    auto get_str = [&](const char* k) -> std::string {
        return doc.contains(k) && doc.at(k).is_string() ? doc.at(k).get<std::string>()
                                                        : std::string{};
    };
    prefs.first_run_done = get_bool("first_run_done", false);
    prefs.prevent_capture = get_bool("prevent_capture", true);
    prefs.notifications = get_bool("notifications", true);
    prefs.theme = normalize_theme(get_str("theme"));
    prefs.accent = normalize_accent(get_str("accent"));
    prefs.sidebar_open = get_bool("sidebar_open", true);
    prefs.ssh_notify = normalize_ssh_notify(get_str("ssh_notify"));
    if (const auto g = get_str("git_ssh_command_set"); !g.empty()) {
        prefs.git_ssh_command_set = g;
    }
    return prefs;
}

void ShellPrefs::save(const std::filesystem::path& data_dir) const {
    std::error_code ec;
    std::filesystem::create_directories(data_dir, ec);
    if (ec) {
        return;
    }
    nlohmann::json doc{
        {"first_run_done", first_run_done},
        {"prevent_capture", prevent_capture},
        {"notifications", notifications},
        {"theme", normalize_theme(theme)},
        {"accent",
         accent ? nlohmann::json(normalize_accent(*accent).value_or("")) : nlohmann::json(nullptr)},
        {"sidebar_open", sidebar_open},
        {"ssh_notify", normalize_ssh_notify(ssh_notify)},
        {"git_ssh_command_set",
         git_ssh_command_set ? nlohmann::json(*git_ssh_command_set) : nlohmann::json(nullptr)},
    };
    if (doc["accent"].is_string() && doc["accent"].get<std::string>().empty()) {
        doc["accent"] = nullptr;
    }
    const auto path = data_dir / kFileName;
    const auto tmp = std::filesystem::path(path.string() + ".tmp");
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            return;
        }
        const std::string s = doc.dump();
        out.write(s.data(), static_cast<std::streamsize>(s.size()));
        out.flush();
        if (!out) {
            return;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        std::filesystem::rename(tmp, path, ec);
    }
}

} // namespace moonpassword::logic
