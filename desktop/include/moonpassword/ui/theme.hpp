#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include <wx/colour.h>
#include <wx/font.h>
#include <wx/window.h>

namespace moonpassword::ui {

enum class ThemeMode : std::uint8_t { System, Light, Dark };

struct ThemePalette {
    bool dark{false};

    wxColour bg_window;
    wxColour bg_sidebar;
    wxColour bg_card;
    wxColour bg_subtle;
    wxColour bg_hover;
    wxColour bg_selected;

    wxColour border;
    wxColour border_strong;

    wxColour text_primary;
    wxColour text_secondary;
    wxColour text_muted;

    wxColour accent;
    wxColour accent_soft;
    wxColour accent_fg;

    wxColour danger;
    wxColour danger_bg;
    wxColour warning;
    wxColour warning_bg;
    wxColour success;
    wxColour success_bg;
    wxColour info;
    wxColour info_bg;

    [[nodiscard]] wxColour rgb(std::uint32_t hex) const noexcept {
        return wxColour((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF);
    }

    [[nodiscard]] static wxColour from_rgb(std::uint32_t hex) noexcept {
        return wxColour((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF);
    }

    [[nodiscard]] static std::string hex_string(const wxColour& c);
};

class ThemeManager {
  public:
    static ThemeManager& instance();

    void configure(std::string_view theme_pref, const std::optional<std::string>& accent_pref);

    [[nodiscard]] const ThemePalette& palette() const noexcept { return palette_; }
    [[nodiscard]] bool is_dark() const noexcept { return palette_.dark; }
    [[nodiscard]] ThemeMode requested_mode() const noexcept { return requested_; }
    [[nodiscard]] bool system_prefers_dark() const noexcept;

    [[nodiscard]] wxFont ui_font(int point_delta = 0, bool bold = false) const;
    [[nodiscard]] wxFont mono_font(int point_delta = 0, bool bold = false) const;

    static void apply_window_colors(wxWindow* w, const wxColour& bg, const wxColour& fg);

  private:
    ThemeManager();
    void rebuild_palette(const std::optional<std::string>& accent_pref);

    ThemeMode requested_{ThemeMode::System};
    std::optional<std::string> accent_;
    ThemePalette palette_;
};

inline const ThemePalette& theme() noexcept { return ThemeManager::instance().palette(); }

[[nodiscard]] wxString wx_str(std::string_view utf8);
[[nodiscard]] std::string utf8_str(const wxString& s);

} // namespace moonpassword::ui
