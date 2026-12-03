#include "moonpassword/ui/theme.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include <wx/settings.h>

namespace moonpassword::ui {

namespace {

wxColour pick_accent(const std::optional<std::string>& pref, bool dark) {
    if (pref && pref->size() == 7 && (*pref)[0] == '#') {
        unsigned long hex = std::strtoul(pref->c_str() + 1, nullptr, 16);
        return ThemePalette::from_rgb(static_cast<std::uint32_t>(hex));
    }
    return dark ? ThemePalette::from_rgb(0x818CF8) : ThemePalette::from_rgb(0x4F46E5);
}

} // namespace

std::string ThemePalette::hex_string(const wxColour& c) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.Red(), c.Green(), c.Blue());
    return std::string(buf);
}

ThemeManager& ThemeManager::instance() {
    static ThemeManager mgr;
    return mgr;
}

ThemeManager::ThemeManager() { rebuild_palette(std::nullopt); }

bool ThemeManager::system_prefers_dark() const noexcept {
    return wxSystemSettings::GetAppearance().IsDark();
}

void ThemeManager::configure(std::string_view theme_pref,
                             const std::optional<std::string>& accent_pref) {
    if (theme_pref == "dark") {
        requested_ = ThemeMode::Dark;
    } else if (theme_pref == "light") {
        requested_ = ThemeMode::Light;
    } else {
        requested_ = ThemeMode::System;
    }
    accent_ = accent_pref;
    rebuild_palette(accent_pref);
}

void ThemeManager::rebuild_palette(const std::optional<std::string>& accent_pref) {
    const bool dark = (requested_ == ThemeMode::Dark) ||
                      (requested_ == ThemeMode::System && system_prefers_dark());

    ThemePalette p;
    p.dark = dark;
    p.accent = pick_accent(accent_pref, dark);
    p.accent_fg = ThemePalette::from_rgb(0xFFFFFF);

    if (dark) {
        p.bg_window = ThemePalette::from_rgb(0x16181E);
        p.bg_sidebar = ThemePalette::from_rgb(0x1B1E26);
        p.bg_card = ThemePalette::from_rgb(0x20242E);
        p.bg_subtle = ThemePalette::from_rgb(0x262B37);
        p.bg_hover = ThemePalette::from_rgb(0x2C3240);
        p.bg_selected = ThemePalette::from_rgb(0x2A324D);

        p.border = ThemePalette::from_rgb(0x2E3442);
        p.border_strong = ThemePalette::from_rgb(0x3E4658);

        p.text_primary = ThemePalette::from_rgb(0xF3F4F6);
        p.text_secondary = ThemePalette::from_rgb(0xD1D5DB);
        p.text_muted = ThemePalette::from_rgb(0x9CA3AF);

        p.accent_soft = ThemePalette::from_rgb(0x272D47);

        p.danger = ThemePalette::from_rgb(0xF87171);
        p.danger_bg = ThemePalette::from_rgb(0x3B181B);
        p.warning = ThemePalette::from_rgb(0xFBBF24);
        p.warning_bg = ThemePalette::from_rgb(0x382914);
        p.success = ThemePalette::from_rgb(0x34D399);
        p.success_bg = ThemePalette::from_rgb(0x133429);
        p.info = ThemePalette::from_rgb(0x60A5FA);
        p.info_bg = ThemePalette::from_rgb(0x172A46);
    } else {
        p.bg_window = ThemePalette::from_rgb(0xF5F6FA);
        p.bg_sidebar = ThemePalette::from_rgb(0xECEEF4);
        p.bg_card = ThemePalette::from_rgb(0xFFFFFF);
        p.bg_subtle = ThemePalette::from_rgb(0xF0F2F7);
        p.bg_hover = ThemePalette::from_rgb(0xE8ECF5);
        p.bg_selected = ThemePalette::from_rgb(0xE6EBFE);

        p.border = ThemePalette::from_rgb(0xE1E5EE);
        p.border_strong = ThemePalette::from_rgb(0xCBD2E1);

        p.text_primary = ThemePalette::from_rgb(0x111827);
        p.text_secondary = ThemePalette::from_rgb(0x4B5563);
        p.text_muted = ThemePalette::from_rgb(0x6B7280);

        p.accent_soft = ThemePalette::from_rgb(0xE0E7FF);

        p.danger = ThemePalette::from_rgb(0xDC2626);
        p.danger_bg = ThemePalette::from_rgb(0xFEE2E2);
        p.warning = ThemePalette::from_rgb(0xD97706);
        p.warning_bg = ThemePalette::from_rgb(0xFEF3C7);
        p.success = ThemePalette::from_rgb(0x059669);
        p.success_bg = ThemePalette::from_rgb(0xD1FAE5);
        p.info = ThemePalette::from_rgb(0x2563EB);
        p.info_bg = ThemePalette::from_rgb(0xDBEAFE);
    }

    palette_ = std::move(p);
}

wxFont ThemeManager::ui_font(int point_delta, bool bold) const {
    wxFont f = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    if (!f.IsOk()) {
        f = wxFont(10, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    }
    const int base_pt = f.GetPointSize() > 0 ? f.GetPointSize() : 10;
    f.SetPointSize(std::max(8, base_pt + point_delta));
    if (bold) {
        f.MakeBold();
    }
    return f;
}

wxFont ThemeManager::mono_font(int point_delta, bool bold) const {
    wxFont f(10 + point_delta, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL,
             bold ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL, false, "Consolas");
    if (!f.IsOk()) {
        f = wxFont(10 + point_delta, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL,
                   bold ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL);
    }
    return f;
}

void ThemeManager::apply_window_colors(wxWindow* w, const wxColour& bg, const wxColour& fg) {
    if (!w)
        return;
    w->SetBackgroundColour(bg);
    w->SetForegroundColour(fg);
}

wxString wx_str(std::string_view utf8) { return wxString::FromUTF8(utf8.data(), utf8.size()); }

std::string utf8_str(const wxString& s) {
    auto buf = s.ToUTF8();
    return std::string(buf.data() ? buf.data() : "", buf.length());
}

} // namespace moonpassword::ui
