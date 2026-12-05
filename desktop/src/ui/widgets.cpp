#include "moonpassword/ui/widgets.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>

#include <wx/dcbuffer.h>
#include <wx/filedlg.h>
#include <wx/graphics.h>
#include <wx/msgdlg.h>

#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/update_view.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui {

// ---- CardPanel ------------------------------------------------------------------

CardPanel::CardPanel(wxWindow* parent, const wxString& header, const wxString& description)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE),
      raw_desc_(description) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    auto* outer = new wxBoxSizer(wxVERTICAL);
    auto* inner = new wxBoxSizer(wxVERTICAL);

    header_label_ = new wxStaticText(this, wxID_ANY, header);
    header_label_->SetFont(ThemeManager::instance().ui_font(1, true));
    inner->Add(header_label_, 0, wxEXPAND | wxBOTTOM, 4);

    desc_label_ = new wxStaticText(this, wxID_ANY, description);
    desc_label_->SetFont(ThemeManager::instance().ui_font(-1));
    desc_label_->SetMinSize(wxSize(0, -1));
    inner->Add(desc_label_, 0, wxEXPAND);

    header_gap_ = inner->AddSpacer(12);

    if (header.IsEmpty())
        header_label_->Hide();
    if (description.IsEmpty())
        desc_label_->Hide();
    header_gap_->Show(!header.IsEmpty() || !description.IsEmpty());

    body_sizer_ = new wxBoxSizer(wxVERTICAL);
    inner->Add(body_sizer_, 1, wxEXPAND);

    outer->Add(inner, 1, wxEXPAND | wxALL, 18);
    SetSizer(outer);

    Bind(wxEVT_PAINT, &CardPanel::on_paint, this);
    Bind(wxEVT_SIZE, [this](wxSizeEvent& ev) {
        ev.Skip();
        wrap_description();
    });
    refresh_theme();
}

void CardPanel::set_header(const wxString& header, const wxString& description) {
    raw_desc_ = description;
    last_wrap_w_ = 0;
    header_label_->SetLabel(header);
    header_label_->Show(!header.IsEmpty());
    desc_label_->SetLabel(description);
    desc_label_->Show(!description.IsEmpty());
    if (header_gap_)
        header_gap_->Show(!header.IsEmpty() || !description.IsEmpty());
    wrap_description();
    Layout();
}

void CardPanel::wrap_description() {
    if (raw_desc_.IsEmpty() || !desc_label_) {
        return;
    }
    const int cw = GetClientSize().GetWidth();
    if (cw < 120 || cw == last_wrap_w_) {
        return;
    }
    last_wrap_w_ = cw;
    desc_label_->SetLabel(wrap_text_to_width(desc_label_, raw_desc_, std::max(100, cw - 36)));
    desc_label_->SetMinSize(wxSize(0, -1));
    Layout();
}

void CardPanel::refresh_theme() {
    const auto& pal = theme();
    SetBackgroundColour(pal.bg_card);
    SetForegroundColour(pal.text_primary);
    header_label_->SetForegroundColour(pal.text_primary);
    desc_label_->SetForegroundColour(pal.text_muted);
    Refresh();
}

void CardPanel::on_paint(wxPaintEvent&) {
    wxAutoBufferedPaintDC dc(this);
    const auto& pal = theme();
    wxWindow* parent = GetParent();
    const wxColour parent_bg = parent ? parent->GetBackgroundColour() : pal.bg_window;
    dc.SetBackground(wxBrush(parent_bg));
    dc.Clear();

    const wxSize sz = GetClientSize();
    if (sz.GetWidth() <= 2 || sz.GetHeight() <= 2)
        return;

    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc)
        return;
    wxGraphicsPath path = gc->CreatePath();
    path.AddRoundedRectangle(0.5, 0.5, sz.GetWidth() - 1.0, sz.GetHeight() - 1.0, corner_radius_);
    gc->SetBrush(wxBrush(pal.bg_card));
    gc->SetPen(wxPen(pal.border, 1));
    gc->DrawPath(path);
}

// ---- BannerBar ------------------------------------------------------------------

BannerBar::BannerBar(wxWindow* parent) : wxPanel(parent, wxID_ANY) {
    auto* root = new wxBoxSizer(wxVERTICAL);

    warning_bar_ = new wxPanel(this, wxID_ANY);
    auto* warn_row = new wxBoxSizer(wxHORIZONTAL);
    warning_text_ = new wxStaticText(warning_bar_, wxID_ANY, wxEmptyString);
    diag_btn_ = make_secondary_button(warning_bar_, logic::strings::kBannerDiagnose);
    warn_row->Add(warning_text_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    warn_row->Add(diag_btn_, 0, wxALIGN_CENTER_VERTICAL);
    auto* warn_pad = new wxBoxSizer(wxVERTICAL);
    warn_pad->Add(warn_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, 10);
    warning_bar_->SetSizer(warn_pad);
    warning_bar_->Hide();

    update_bar_ = new wxPanel(this, wxID_ANY);
    auto* upd_row = new wxBoxSizer(wxHORIZONTAL);
    update_text_ = new wxStaticText(update_bar_, wxID_ANY, wxEmptyString);
    update_btn_ = make_primary_button(update_bar_, logic::strings::kUpdateButtonDownload);
    dismiss_btn_ = make_secondary_button(update_bar_, logic::strings::kBannerNotNow);
    upd_row->Add(update_text_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    upd_row->Add(dismiss_btn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    upd_row->Add(update_btn_, 0, wxALIGN_CENTER_VERTICAL);
    auto* upd_pad = new wxBoxSizer(wxVERTICAL);
    upd_pad->Add(upd_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, 10);
    update_bar_->SetSizer(upd_pad);
    update_bar_->Hide();

    root->Add(warning_bar_, 0, wxEXPAND | wxBOTTOM, 4);
    root->Add(update_bar_, 0, wxEXPAND | wxBOTTOM, 4);
    SetSizer(root);
    Hide();

    diag_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (on_diagnostics_)
            on_diagnostics_();
    });
    update_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (on_update_action_)
            on_update_action_();
    });
    dismiss_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (on_dismiss_update_)
            on_dismiss_update_();
    });
    refresh_theme();
}

void BannerBar::set_callbacks(std::function<void()> on_diagnostics,
                              std::function<void()> on_update_action,
                              std::function<void()> on_dismiss_update) {
    on_diagnostics_ = std::move(on_diagnostics);
    on_update_action_ = std::move(on_update_action);
    on_dismiss_update_ = std::move(on_dismiss_update);
}

void BannerBar::set_warning(const std::optional<std::string>& warning_utf8) {
    if (warning_utf8 && !warning_utf8->empty()) {
        warning_text_->SetLabel(wx_str(*warning_utf8));
        warning_bar_->Show();
    } else {
        warning_bar_->Hide();
    }
    const bool any = warning_bar_->IsShown() || update_bar_->IsShown();
    Show(any);
    if (GetParent())
        GetParent()->Layout();
}

void BannerBar::set_update(const logic::UpdateInfo& info, bool suppressed) {
    const bool show = logic::update_view::is_actionable(info) && (info.mandatory || !suppressed);
    if (show) {
        std::string msg = info.state == "ready"
                              ? logic::strings::update_banner_ready(info.latest_name)
                              : logic::strings::update_banner_available(info.latest_name);
        if (info.mandatory)
            msg += std::string(logic::strings::kUpdateMandatorySuffix);
        update_text_->SetLabel(wx_str(msg));
        update_btn_->SetLabel(wx_str(logic::update_view::button_text(info)));
        dismiss_btn_->Show(!info.mandatory);
        update_bar_->Show();
    } else {
        update_bar_->Hide();
    }
    const bool any = warning_bar_->IsShown() || update_bar_->IsShown();
    Show(any);
    if (GetParent())
        GetParent()->Layout();
}

void BannerBar::refresh_theme() {
    const auto& pal = theme();
    SetBackgroundColour(pal.bg_window);
    warning_bar_->SetBackgroundColour(pal.warning_bg);
    warning_text_->SetForegroundColour(pal.text_primary);
    update_bar_->SetBackgroundColour(pal.info_bg);
    update_text_->SetForegroundColour(pal.text_primary);
    Refresh();
}

// ---- ToastOverlay ---------------------------------------------------------------

ToastOverlay::ToastOverlay(wxWindow* parent)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE), timer_(this) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    auto* sizer = new wxBoxSizer(wxHORIZONTAL);
    label_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    label_->SetFont(ThemeManager::instance().ui_font(0, true));
    sizer->Add(label_, 1, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, 12);
    SetSizer(sizer);
    Hide();

    Bind(wxEVT_PAINT, &ToastOverlay::on_paint, this);
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { hide_toast(); });
    refresh_theme();
}

void ToastOverlay::show_toast(std::string_view message, StatusKind kind, int duration_ms) {
    kind_ = kind;
    label_->SetLabel(wx_str(message));
    refresh_theme();
    Fit();
    reposition();
    Show();
    Raise();
    Refresh();
    if (duration_ms > 0) {
        timer_.StartOnce(duration_ms);
    }
}

void ToastOverlay::hide_toast() {
    timer_.Stop();
    Hide();
}

void ToastOverlay::reposition() {
    if (!GetParent())
        return;
    const wxSize parent_sz = GetParent()->GetClientSize();
    wxSize best = GetBestSize();
    const int max_w = std::max(240, parent_sz.GetWidth() - 48);
    best.SetWidth(std::min(best.GetWidth() + 12, max_w));
    SetSize(best);
    const int x = std::max(16, (parent_sz.GetWidth() - best.GetWidth()) / 2);
    const int y = std::max(16, parent_sz.GetHeight() - best.GetHeight() - 22);
    SetPosition(wxPoint(x, y));
}

void ToastOverlay::refresh_theme() {
    const auto& pal = theme();
    wxColour bg = pal.bg_card;
    wxColour fg = pal.text_primary;
    switch (kind_) {
    case StatusKind::Success:
        bg = pal.success_bg;
        break;
    case StatusKind::Warning:
        bg = pal.warning_bg;
        break;
    case StatusKind::Error:
        bg = pal.danger_bg;
        break;
    case StatusKind::Info:
    default:
        bg = pal.info_bg;
        break;
    }
    SetBackgroundColour(bg);
    label_->SetForegroundColour(fg);
    Refresh();
}

void ToastOverlay::on_paint(wxPaintEvent&) {
    wxAutoBufferedPaintDC dc(this);
    const auto& pal = theme();
    const wxSize sz = GetClientSize();
    wxColour accent = pal.info;
    wxColour bg = pal.info_bg;
    if (kind_ == StatusKind::Success) {
        accent = pal.success;
        bg = pal.success_bg;
    } else if (kind_ == StatusKind::Warning) {
        accent = pal.warning;
        bg = pal.warning_bg;
    } else if (kind_ == StatusKind::Error) {
        accent = pal.danger;
        bg = pal.danger_bg;
    }
    dc.SetBackground(wxBrush(bg));
    dc.Clear();
    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc)
        return;
    wxGraphicsPath p = gc->CreatePath();
    p.AddRoundedRectangle(0.5, 0.5, sz.GetWidth() - 1.0, sz.GetHeight() - 1.0, 8.0);
    gc->SetBrush(wxBrush(bg));
    gc->SetPen(wxPen(accent, 1));
    gc->DrawPath(p);
}

// ---- StrengthBar ----------------------------------------------------------------

class StrengthBar::MeterCanvas : public wxPanel {
  public:
    explicit MeterCanvas(wxWindow* parent)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(-1, 8)) {
        SetMinSize(wxSize(120, 8));
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        Bind(wxEVT_PAINT, [this](wxPaintEvent&) { paint(); });
    }

    void set_data(int segments, const wxColour& fill) {
        segments_ = std::clamp(segments, 0, 5);
        fill_ = fill;
        Refresh();
    }

  private:
    void paint() {
        wxAutoBufferedPaintDC dc(this);
        const auto& pal = theme();
        wxColour parent_bg = GetParent() ? GetParent()->GetBackgroundColour() : pal.bg_card;
        dc.SetBackground(wxBrush(parent_bg));
        dc.Clear();

        const wxSize sz = GetClientSize();
        if (sz.GetWidth() <= 20 || sz.GetHeight() <= 2)
            return;
        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        if (!gc)
            return;
        constexpr double gap = 6.0;
        const double seg_w = (sz.GetWidth() - gap * 4.0) / 5.0;
        const double h = static_cast<double>(sz.GetHeight());
        for (int i = 0; i < 5; ++i) {
            wxGraphicsPath p = gc->CreatePath();
            p.AddRoundedRectangle(i * (seg_w + gap), 0.0, seg_w, h, h * 0.45);
            gc->SetBrush(wxBrush(i < segments_ ? fill_ : pal.bg_subtle));
            gc->FillPath(p);
        }
    }

    int segments_{0};
    wxColour fill_;
};

StrengthBar::StrengthBar(wxWindow* parent) : wxPanel(parent, wxID_ANY) {
    auto* col = new wxBoxSizer(wxVERTICAL);
    meter_ = new MeterCanvas(this);
    caption_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    caption_->SetFont(ThemeManager::instance().ui_font(-1));
    col->Add(meter_, 0, wxEXPAND | wxBOTTOM, 4);
    col->Add(caption_, 0, wxEXPAND);
    SetSizer(col);
    refresh_theme();
}

void StrengthBar::set_strength(const logic::PasswordStrength& s) {
    const int segs = logic::strength_display::segments(s.label);
    const std::uint32_t rgb = logic::strength_display::color_rgb(s.label);
    const wxColour fill = ThemePalette::from_rgb(rgb);
    meter_->set_data(segs, fill);
    const std::string text =
        logic::strength_display::text(s.label) + " · " + logic::strength_display::bits_text(s.bits);
    caption_->SetLabel(wx_str(text));
    caption_->SetForegroundColour(fill);
    Layout();
}

void StrengthBar::clear() {
    meter_->set_data(0, theme().bg_subtle);
    caption_->SetLabel(wxEmptyString);
    Layout();
}

void StrengthBar::refresh_theme() {
    SetBackgroundColour(GetParent() ? GetParent()->GetBackgroundColour() : theme().bg_card);
    meter_->Refresh();
}

// ---- TotpRing -------------------------------------------------------------------

class TotpRing::RingCanvas : public wxPanel {
  public:
    explicit RingCanvas(wxWindow* parent)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(36, 36)) {
        SetMinSize(wxSize(36, 36));
        SetMaxSize(wxSize(36, 36));
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        Bind(wxEVT_PAINT, [this](wxPaintEvent&) { paint(); });
    }

    void set_progress(double frac, int seconds_left, const wxColour& color) {
        fraction_ = std::clamp(frac, 0.0, 1.0);
        seconds_ = std::max(0, seconds_left);
        color_ = color;
        Refresh();
    }

  private:
    void paint() {
        wxAutoBufferedPaintDC dc(this);
        const auto& pal = theme();
        wxColour parent_bg = GetParent() ? GetParent()->GetBackgroundColour() : pal.bg_card;
        dc.SetBackground(wxBrush(parent_bg));
        dc.Clear();

        const wxSize sz = GetClientSize();
        const double cx = sz.GetWidth() / 2.0;
        const double cy = sz.GetHeight() / 2.0;
        const double r = std::min(cx, cy) - 4.0;

        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        if (gc && r > 4.0) {
            wxGraphicsPath track = gc->CreatePath();
            track.AddCircle(cx, cy, r);
            gc->SetPen(wxPen(pal.border, 3));
            gc->SetBrush(*wxTRANSPARENT_BRUSH);
            gc->StrokePath(track);

            if (fraction_ > 0.0) {
                constexpr double kPi = 3.14159265358979323846;
                const double start = -kPi / 2.0;
                const double sweep = fraction_ * 2.0 * kPi;
                wxGraphicsPath arc = gc->CreatePath();
                arc.AddArc(cx, cy, r, start, start + sweep, true);
                gc->SetPen(wxPen(color_, 3));
                gc->StrokePath(arc);
            }
        }

        dc.SetFont(ThemeManager::instance().ui_font(-2, true));
        dc.SetTextForeground(color_);
        const wxString txt = wxString::Format("%d", seconds_);
        const wxSize ext = dc.GetTextExtent(txt);
        dc.DrawText(txt, static_cast<int>(cx - ext.GetWidth() / 2.0),
                    static_cast<int>(cy - ext.GetHeight() / 2.0));
    }

    double fraction_{0.0};
    int seconds_{0};
    wxColour color_;
};

TotpRing::TotpRing(wxWindow* parent) : wxPanel(parent, wxID_ANY) {
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    ring_ = new RingCanvas(this);
    code_label_ = new wxStaticText(this, wxID_ANY, "--- ---");
    code_label_->SetFont(ThemeManager::instance().mono_font(4, true));
    status_label_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    status_label_->SetFont(ThemeManager::instance().ui_font(-1));
    copy_btn_ = make_secondary_button(this, logic::strings::kBtnCopyField);

    auto* text_col = new wxBoxSizer(wxVERTICAL);
    text_col->Add(code_label_, 0, wxEXPAND);
    text_col->Add(status_label_, 0, wxEXPAND);

    row->Add(ring_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    row->Add(text_col, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    row->Add(copy_btn_, 0, wxALIGN_CENTER_VERTICAL);
    SetSizer(row);

    copy_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (!current_code_.empty() && on_copy_) {
            on_copy_(current_code_);
        }
    });
    refresh_theme();
}

void TotpRing::set_totp(const std::string& code, int seconds_left, double fraction) {
    current_code_ = code;
    const wxColour color = ThemePalette::from_rgb(logic::TotpCountdown::color_rgb(seconds_left));
    ring_->set_progress(fraction, seconds_left, color);
    code_label_->SetLabel(wx_str(logic::TotpCountdown::group_digits(code)));
    code_label_->SetForegroundColour(theme().text_primary);
    status_label_->SetLabel(wxEmptyString);
    copy_btn_->Enable(!code.empty());
    Layout();
}

void TotpRing::set_paused(bool paused) {
    if (paused) {
        status_label_->SetLabel(wx_str(logic::strings::kTotpPaused));
        status_label_->SetForegroundColour(theme().text_muted);
    } else {
        status_label_->SetLabel(wxEmptyString);
    }
    Layout();
}

void TotpRing::refresh_theme() {
    SetBackgroundColour(GetParent() ? GetParent()->GetBackgroundColour() : theme().bg_card);
    code_label_->SetForegroundColour(theme().text_primary);
    ring_->Refresh();
}

// ---- CredsPanel -----------------------------------------------------------------

CredsPanel::CredsPanel(wxWindow* parent, std::string_view password_label, bool show_key_file)
    : wxPanel(parent, wxID_ANY) {
    auto* col = new wxBoxSizer(wxVERTICAL);

    auto* lbl = new wxStaticText(this, wxID_ANY, wx_str(password_label));
    lbl->SetFont(ThemeManager::instance().ui_font(0, true));
    col->Add(lbl, 0, wxBOTTOM, 4);

    auto* pw_row = new wxBoxSizer(wxHORIZONTAL);
    pw_masked_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                wxTE_PASSWORD | wxTE_PROCESS_ENTER);
    pw_plain_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                               wxTE_PROCESS_ENTER);
    pw_plain_->Hide();
    toggle_btn_ = make_secondary_button(this, logic::strings::kBtnShowPassword);
    pw_row->Add(pw_masked_, 1, wxEXPAND | wxRIGHT, 6);
    pw_row->Add(pw_plain_, 1, wxEXPAND | wxRIGHT, 6);
    pw_row->Add(toggle_btn_, 0, wxALIGN_CENTER_VERTICAL);
    col->Add(pw_row, 0, wxEXPAND | wxBOTTOM, show_key_file ? 10 : 0);

    if (show_key_file) {
        auto* kf_lbl = new wxStaticText(this, wxID_ANY, wx_str(logic::strings::kLabelKeyFile));
        kf_lbl->SetFont(ThemeManager::instance().ui_font(-1));
        col->Add(kf_lbl, 0, wxBOTTOM, 4);

        auto* kf_row = new wxBoxSizer(wxHORIZONTAL);
        auto* pick_btn = make_secondary_button(this, logic::strings::kBtnPickKeyFile);
        clear_key_btn_ = make_secondary_button(this, logic::strings::kBtnNoKeyFile);
        key_label_ = new wxStaticText(this, wxID_ANY, wx_str(logic::strings::kKeyFileNone));
        kf_row->Add(pick_btn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        kf_row->Add(clear_key_btn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        kf_row->Add(key_label_, 1, wxALIGN_CENTER_VERTICAL);
        clear_key_btn_->Hide();
        col->Add(kf_row, 0, wxEXPAND);

        pick_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { pick_key_file(); });
        clear_key_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { clear_key_file(); });
    }

    SetSizer(col);

    auto sync_and_notify = [this](wxTextCtrl* from, wxTextCtrl* to) {
        if (to->GetValue() != from->GetValue()) {
            to->ChangeValue(from->GetValue());
        }
        if (on_change_)
            on_change_();
    };
    pw_masked_->Bind(wxEVT_TEXT, [this, sync_and_notify](wxCommandEvent&) {
        sync_and_notify(pw_masked_, pw_plain_);
    });
    pw_plain_->Bind(wxEVT_TEXT, [this, sync_and_notify](wxCommandEvent&) {
        sync_and_notify(pw_plain_, pw_masked_);
    });
    pw_masked_->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) {
        if (on_enter_)
            on_enter_();
    });
    pw_plain_->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) {
        if (on_enter_)
            on_enter_();
    });
    toggle_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { toggle_reveal(); });
    refresh_theme();
}

CredsPanel::~CredsPanel() { clear_secrets(); }

std::string CredsPanel::password_utf8() const {
    return utf8_str(revealed_ ? pw_plain_->GetValue() : pw_masked_->GetValue());
}

logic::VaultCreds CredsPanel::read_creds(std::string* error_out) const {
    logic::VaultCreds creds;
    creds.password = password_utf8();
    if (key_file_path_.empty()) {
        return creds;
    }

    std::error_code ec;
    const std::filesystem::path p(key_file_path_);
    if (!std::filesystem::exists(p, ec)) {
        if (error_out)
            *error_out = std::string(logic::strings::kKeyFileMissing);
        creds.wipe();
        return creds;
    }
    const auto sz = static_cast<std::int64_t>(std::filesystem::file_size(p, ec));
    if (ec) {
        if (error_out)
            *error_out = std::string(logic::strings::kKeyFileUnreadable);
        creds.wipe();
        return creds;
    }
    if (auto err = logic::key_file_rules::check_size(sz)) {
        if (error_out)
            *error_out = *err;
        creds.wipe();
        return creds;
    }
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        if (error_out)
            *error_out = std::string(logic::strings::kKeyFileUnreadable);
        creds.wipe();
        return creds;
    }
    creds.key_file.resize(static_cast<std::size_t>(sz));
    if (sz > 0 && !in.read(reinterpret_cast<char*>(creds.key_file.data()), sz)) {
        if (error_out)
            *error_out = std::string(logic::strings::kKeyFileUnreadable);
        creds.wipe();
        return creds;
    }
    return creds;
}

void CredsPanel::clear_secrets() {
    if (pw_masked_)
        pw_masked_->ChangeValue(wxEmptyString);
    if (pw_plain_)
        pw_plain_->ChangeValue(wxEmptyString);
    key_file_path_.clear();
    if (key_label_)
        key_label_->SetLabel(wx_str(logic::strings::kKeyFileNone));
    if (clear_key_btn_)
        clear_key_btn_->Hide();
}

void CredsPanel::focus_password() {
    if (revealed_ && pw_plain_) {
        pw_plain_->SetFocus();
    } else if (pw_masked_) {
        pw_masked_->SetFocus();
    }
}

void CredsPanel::toggle_reveal() {
    revealed_ = !revealed_;
    if (revealed_) {
        pw_plain_->ChangeValue(pw_masked_->GetValue());
        pw_masked_->Hide();
        pw_plain_->Show();
        pw_plain_->SetFocus();
        pw_plain_->SetInsertionPointEnd();
        toggle_btn_->SetLabel(wx_str(logic::strings::kBtnHidePassword));
    } else {
        pw_masked_->ChangeValue(pw_plain_->GetValue());
        pw_plain_->Hide();
        pw_masked_->Show();
        pw_masked_->SetFocus();
        pw_masked_->SetInsertionPointEnd();
        toggle_btn_->SetLabel(wx_str(logic::strings::kBtnShowPassword));
    }
    Layout();
}

void CredsPanel::pick_key_file() {
    wxFileDialog dlg(this, wx_str(logic::strings::kBtnPickKeyFile), wxEmptyString, wxEmptyString,
                     "*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dlg.ShowModal() != wxID_OK)
        return;
    key_file_path_ = utf8_str(dlg.GetPath());
    const std::string name = std::filesystem::path(key_file_path_).filename().string();
    if (key_label_)
        key_label_->SetLabel(wx_str(logic::strings::key_file_chosen(name)));
    if (clear_key_btn_)
        clear_key_btn_->Show();
    Layout();
    if (on_change_)
        on_change_();
}

void CredsPanel::clear_key_file() {
    key_file_path_.clear();
    if (key_label_)
        key_label_->SetLabel(wx_str(logic::strings::kKeyFileNone));
    if (clear_key_btn_)
        clear_key_btn_->Hide();
    Layout();
    if (on_change_)
        on_change_();
}

void CredsPanel::refresh_theme() {
    const auto& pal = theme();
    SetBackgroundColour(GetParent() ? GetParent()->GetBackgroundColour() : pal.bg_card);
    if (key_label_)
        key_label_->SetForegroundColour(pal.text_muted);
}

// ---- VaultDialogBase ------------------------------------------------------------

VaultDialogBase::VaultDialogBase(wxWindow* parent, ISensitiveDialogHost* host,
                                 const wxString& title, const wxSize& initial_size, bool sensitive,
                                 bool resizable)
    : wxDialog(parent, wxID_ANY, title, wxDefaultPosition, initial_size,
               wxDEFAULT_DIALOG_STYLE | (resizable ? wxRESIZE_BORDER : 0)),
      host_(host), sensitive_(sensitive) {
    const auto& pal = theme();
    SetBackgroundColour(pal.bg_window);
    SetForegroundColour(pal.text_primary);

    auto* pad = new wxBoxSizer(wxVERTICAL);
    root_sizer_ = new wxBoxSizer(wxVERTICAL);
    pad->Add(root_sizer_, 1, wxEXPAND | wxALL, 20);
    SetSizer(pad);

    Bind(wxEVT_SHOW, [this](wxShowEvent& ev) {
        if (ev.IsShown() && host_) {
            host_->apply_privacy_to_window(this, sensitive_);
        }
        ev.Skip();
    });
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& ev) {
        if (ev.GetKeyCode() == WXK_ESCAPE) {
            EndModal(wxID_CANCEL);
            return;
        }
        ev.Skip();
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& ev) {
        wipe_secrets();
        ev.Skip();
    });

    if (host_) {
        host_->register_sensitive_dialog(this, sensitive_);
    }
}

VaultDialogBase::~VaultDialogBase() {
    wipe_secrets();
    if (host_) {
        host_->unregister_sensitive_dialog(this);
    }
}

void VaultDialogBase::close_for_lock() {
    wipe_secrets();
    if (IsModal()) {
        EndModal(wxID_CANCEL);
    } else {
        Close();
    }
}

void VaultDialogBase::finish_layout(bool fit_height) {
    if (fit_height) {
        Layout();
        Fit();
    } else {
        Layout();
    }
    CentreOnParent();
}

// ---- Small UI helpers -----------------------------------------------------------

wxStaticText* make_title_label(wxWindow* parent, std::string_view text) {
    auto* t = new wxStaticText(parent, wxID_ANY, wx_str(text));
    t->SetFont(ThemeManager::instance().ui_font(4, true));
    t->SetForegroundColour(theme().text_primary);
    return t;
}

wxStaticText* make_section_label(wxWindow* parent, std::string_view text) {
    auto* t = new wxStaticText(parent, wxID_ANY, wx_str(text));
    t->SetFont(ThemeManager::instance().ui_font(1, true));
    t->SetForegroundColour(theme().text_primary);
    return t;
}

wxStaticText* make_muted_label(wxWindow* parent, std::string_view text, int wrap_width) {
    auto* t = new wxStaticText(parent, wxID_ANY, wx_str(text));
    t->SetFont(ThemeManager::instance().ui_font(-1));
    t->SetForegroundColour(theme().text_muted);
    if (wrap_width > 0) {
        t->Wrap(wrap_width);
    }
    return t;
}

namespace {

void style_action_button(wxButton* b) {
    const wxSize best = b->GetBestSize();
    b->SetMinSize(wxSize(best.GetWidth() + 8, std::max(best.GetHeight() + 2, 28)));
}

bool is_break_after(wxUniChar ch) {
    const auto cp = static_cast<unsigned int>(ch.GetValue());
    if (cp == ' ' || cp == '\t' || cp == '/' || cp == '-' || cp == '_' || cp == ',' || cp == ';' ||
        cp == ':') {
        return true;
    }
    return cp == 0x3001 || cp == 0x3002 || cp == 0xFF0C || cp == 0xFF1A || cp == 0xFF1B ||
           cp >= 0x2E80;
}

std::size_t find_last_break(const wxString& s) {
    for (std::size_t i = s.length(); i > 0; --i) {
        if (is_break_after(s[i - 1])) {
            return i;
        }
    }
    return 0;
}

} // namespace

wxString wrap_text_to_width(wxWindow* win, const wxString& text, int max_width) {
    if (!win || max_width <= 0 || text.IsEmpty()) {
        return text;
    }

    wxString result;
    std::size_t pos = 0;
    const std::size_t len = text.length();
    while (pos <= len) {
        const std::size_t nl = text.find('\n', pos);
        const std::size_t end = (nl == wxString::npos) ? len : nl;
        const wxString para = text.Mid(pos, end - pos);

        if (pos > 0) {
            result += '\n';
        }

        if (!para.IsEmpty()) {
            wxString line;
            std::size_t last_break = 0;
            for (const wxUniChar ch : para) {
                line += ch;
                if (is_break_after(ch)) {
                    last_break = line.length();
                }
                while (line.length() > 1 && win->GetTextExtent(line).GetWidth() > max_width) {
                    const std::size_t split_at = (last_break > 0 && last_break < line.length())
                                                     ? last_break
                                                     : (line.length() - 1);
                    wxString head = line.Left(split_at);
                    while (!head.IsEmpty() && head.Last() == ' ') {
                        head.RemoveLast();
                    }
                    if (!result.IsEmpty() && result.Last() != '\n') {
                        result += '\n';
                    }
                    result += head;
                    line = line.Mid(split_at);
                    while (!line.IsEmpty() && line[0] == ' ') {
                        line.Remove(0, 1);
                    }
                    last_break = find_last_break(line);
                }
            }
            if (!line.IsEmpty()) {
                if (!result.IsEmpty() && result.Last() != '\n') {
                    result += '\n';
                }
                result += line;
            }
        }

        if (nl == wxString::npos) {
            break;
        }
        pos = nl + 1;
    }
    return result;
}

void apply_responsive_wraps(std::vector<ResponsiveLabel>& labels, int viewport_width,
                            int outer_pad) {
    std::erase_if(labels, [](const ResponsiveLabel& item) { return !item.ctrl; });
    for (const auto& item : labels) {
        const int target_w = std::max(100, viewport_width - outer_pad - item.inset);
        item.ctrl->SetLabel(wrap_text_to_width(item.ctrl.get(), item.raw, target_w));
        item.ctrl->SetMinSize(wxSize(0, -1));
    }
}

wxButton* make_primary_button(wxWindow* parent, std::string_view label, wxWindowID id) {
    auto* b = new wxButton(parent, id, wx_str(label));
    b->SetBackgroundColour(theme().accent);
    b->SetForegroundColour(theme().accent_fg);
    style_action_button(b);
    return b;
}

wxButton* make_secondary_button(wxWindow* parent, std::string_view label, wxWindowID id) {
    auto* b = new wxButton(parent, id, wx_str(label));
    style_action_button(b);
    return b;
}

wxButton* make_danger_button(wxWindow* parent, std::string_view label, wxWindowID id) {
    auto* b = new wxButton(parent, id, wx_str(label));
    b->SetForegroundColour(theme().danger);
    style_action_button(b);
    return b;
}

namespace {

class HairlineDivider final : public wxPanel {
  public:
    HairlineDivider(wxWindow* parent, bool vertical)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, vertical ? wxSize(1, -1) : wxSize(-1, 1)) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        const wxSize sz = vertical ? wxSize(1, -1) : wxSize(-1, 1);
        SetMinSize(sz);
        SetMaxSize(sz);
        Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
            wxAutoBufferedPaintDC dc(this);
            dc.SetBackground(wxBrush(theme().border));
            dc.Clear();
        });
    }
};

} // namespace

wxPanel* make_divider(wxWindow* parent, bool vertical) {
    return new HairlineDivider(parent, vertical);
}

bool confirm_dialog(wxWindow* parent, ISensitiveDialogHost* host, std::string_view title,
                    std::string_view message, std::string_view confirm_label, bool danger) {
    class ConfirmDlg : public VaultDialogBase {
      public:
        ConfirmDlg(wxWindow* p, ISensitiveDialogHost* h, std::string_view ttl, std::string_view msg,
                   std::string_view ok_lbl, bool is_danger)
            : VaultDialogBase(p, h, wx_str(ttl), wxSize(430, -1), false) {
            auto* text = new wxStaticText(this, wxID_ANY, wx_str(msg));
            text->Wrap(380);
            root_sizer()->Add(text, 0, wxEXPAND | wxBOTTOM, 16);

            auto* row = new wxBoxSizer(wxHORIZONTAL);
            row->AddStretchSpacer();
            auto* cancel_btn = make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL);
            auto* ok_btn = is_danger ? make_danger_button(this, ok_lbl, wxID_OK)
                                     : make_primary_button(this, ok_lbl, wxID_OK);
            ok_btn->SetDefault();
            row->Add(cancel_btn, 0, wxRIGHT, 8);
            row->Add(ok_btn, 0);
            root_sizer()->Add(row, 0, wxEXPAND);
            finish_layout(true);
        }
    };
    ConfirmDlg dlg(parent, host, title, message, confirm_label, danger);
    return dlg.ShowModal() == wxID_OK;
}

void alert_dialog(wxWindow* parent, std::string_view title, std::string_view message,
                  bool is_error) {
    wxMessageBox(wx_str(message), wx_str(title),
                 wxOK | (is_error ? wxICON_ERROR : wxICON_INFORMATION), parent);
}

std::optional<std::string>
prompt_text_dialog(wxWindow* parent, ISensitiveDialogHost* host, std::string_view title,
                   std::string_view prompt, std::string_view initial, std::string_view ok_label,
                   std::function<std::optional<std::string>(std::string_view)> validate,
                   std::string_view invalid_msg, bool multiline) {
    class PromptDlg : public VaultDialogBase {
      public:
        PromptDlg(wxWindow* p, ISensitiveDialogHost* h, std::string_view ttl, std::string_view pr,
                  std::string_view init, std::string_view ok_lbl,
                  std::function<std::optional<std::string>(std::string_view)> val_fn,
                  std::string_view inv, bool multi)
            : VaultDialogBase(p, h, wx_str(ttl), wxSize(440, -1), false),
              validate_(std::move(val_fn)), invalid_msg_(inv) {
            auto* pr_lbl = make_section_label(this, pr);
            root_sizer()->Add(pr_lbl, 0, wxEXPAND | wxBOTTOM, 6);

            long style = multi ? (wxTE_MULTILINE) : wxTE_PROCESS_ENTER;
            box_ = new wxTextCtrl(this, wxID_ANY, wx_str(init), wxDefaultPosition,
                                  multi ? wxSize(-1, 110) : wxDefaultSize, style);
            root_sizer()->Add(box_, 0, wxEXPAND | wxBOTTOM, 6);

            err_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
            err_lbl_->SetForegroundColour(theme().danger);
            err_lbl_->Hide();
            root_sizer()->Add(err_lbl_, 0, wxEXPAND | wxBOTTOM, 10);

            auto* row = new wxBoxSizer(wxHORIZONTAL);
            row->AddStretchSpacer();
            auto* cancel_btn = make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL);
            auto* ok_btn = make_primary_button(this, ok_lbl, wxID_OK);
            if (!multi)
                ok_btn->SetDefault();
            row->Add(cancel_btn, 0, wxRIGHT, 8);
            row->Add(ok_btn, 0);
            root_sizer()->Add(row, 0, wxEXPAND);

            auto try_submit = [this]() {
                std::string raw = utf8_str(box_->GetValue());
                if (validate_) {
                    auto acc = validate_(raw);
                    if (!acc) {
                        err_lbl_->SetLabel(wx_str(invalid_msg_));
                        err_lbl_->Show();
                        Layout();
                        return;
                    }
                    accepted_ = *acc;
                } else {
                    accepted_ = raw;
                }
                EndModal(wxID_OK);
            };
            ok_btn->Bind(wxEVT_BUTTON, [try_submit](wxCommandEvent&) { try_submit(); });
            if (!multi) {
                box_->Bind(wxEVT_TEXT_ENTER, [try_submit](wxCommandEvent&) { try_submit(); });
            }
            box_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
                if (err_lbl_->IsShown()) {
                    err_lbl_->Hide();
                    Layout();
                }
            });
            finish_layout(true);
            box_->SetFocus();
            box_->SelectAll();
        }

        [[nodiscard]] const std::string& accepted() const noexcept { return accepted_; }

      private:
        std::function<std::optional<std::string>(std::string_view)> validate_;
        std::string invalid_msg_;
        std::string accepted_;
        wxTextCtrl* box_{nullptr};
        wxStaticText* err_lbl_{nullptr};
    };

    PromptDlg dlg(parent, host, title, prompt, initial, ok_label, std::move(validate), invalid_msg,
                  multiline);
    if (dlg.ShowModal() == wxID_OK) {
        return dlg.accepted();
    }
    return std::nullopt;
}

} // namespace moonpassword::ui
