#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <wx/bmpbuttn.h>
#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/infobar.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/timer.h>
#include <wx/weakref.h>

#include "moonpassword/logic/models.hpp"

namespace moonpassword::ui {

enum class StatusKind : std::uint8_t { Info, Success, Warning, Error };

/// Rounded card container with subtle border and padding — replaces classic Win32 group boxes.
class CardPanel : public wxPanel {
  public:
    CardPanel(wxWindow* parent, const wxString& header = {}, const wxString& description = {});

    [[nodiscard]] wxBoxSizer* body_sizer() const noexcept { return body_sizer_; }
    void set_header(const wxString& header, const wxString& description = {});
    void refresh_theme();

  private:
    void on_paint(wxPaintEvent& event);
    void wrap_description();

    wxStaticText* header_label_{nullptr};
    wxStaticText* desc_label_{nullptr};
    wxSizerItem* header_gap_{nullptr};
    wxBoxSizer* body_sizer_{nullptr};
    wxString raw_desc_;
    int last_wrap_w_{0};
    int corner_radius_{10};
};

/// Top-of-page warning & update banner strip (mirrors PageFrame/BannerModel).
class BannerBar : public wxPanel {
  public:
    explicit BannerBar(wxWindow* parent);

    void set_callbacks(std::function<void()> on_diagnostics, std::function<void()> on_update_action,
                       std::function<void()> on_dismiss_update);

    void set_warning(const std::optional<std::string>& warning_utf8);
    void set_update(const logic::UpdateInfo& info, bool suppressed);
    void refresh_theme();

  private:
    wxPanel* warning_bar_{nullptr};
    wxStaticText* warning_text_{nullptr};
    wxButton* diag_btn_{nullptr};

    wxPanel* update_bar_{nullptr};
    wxStaticText* update_text_{nullptr};
    wxButton* update_btn_{nullptr};
    wxButton* dismiss_btn_{nullptr};

    std::function<void()> on_diagnostics_;
    std::function<void()> on_update_action_;
    std::function<void()> on_dismiss_update_;
};

/// Non-blocking toast notification bar docked near the bottom of a parent window.
class ToastOverlay : public wxPanel {
  public:
    explicit ToastOverlay(wxWindow* parent);

    void show_toast(std::string_view message, StatusKind kind = StatusKind::Info,
                    int duration_ms = 3200);
    void hide_toast();
    void reposition();
    void refresh_theme();

  private:
    void on_paint(wxPaintEvent& event);

    wxStaticText* label_{nullptr};
    wxTimer timer_;
    StatusKind kind_{StatusKind::Info};
};

/// Segmented password strength bar + Chinese label + entropy bits.
class StrengthBar : public wxPanel {
  public:
    explicit StrengthBar(wxWindow* parent);

    void set_strength(const logic::PasswordStrength& s);
    void clear();
    void refresh_theme();

  private:
    class MeterCanvas;
    MeterCanvas* meter_{nullptr};
    wxStaticText* caption_{nullptr};
};

/// Live circular TOTP countdown ring + spaced code + copy action.
class TotpRing : public wxPanel {
  public:
    explicit TotpRing(wxWindow* parent);

    void set_totp(const std::string& code, int seconds_left, double fraction);
    void set_paused(bool paused);
    void set_on_copy(std::function<void(const std::string&)> cb) { on_copy_ = std::move(cb); }
    void refresh_theme();

  private:
    class RingCanvas;
    RingCanvas* ring_{nullptr};
    wxStaticText* code_label_{nullptr};
    wxStaticText* status_label_{nullptr};
    wxButton* copy_btn_{nullptr};
    std::string current_code_;
    std::function<void(const std::string&)> on_copy_;
};

/// Master password + optional key file credential input block with wipe-on-close.
class CredsPanel : public wxPanel {
  public:
    CredsPanel(wxWindow* parent, std::string_view password_label, bool show_key_file = true);
    ~CredsPanel() override;

    [[nodiscard]] logic::VaultCreds read_creds(std::string* error_out = nullptr) const;
    [[nodiscard]] std::string password_utf8() const;
    [[nodiscard]] bool has_key_file() const noexcept { return !key_file_path_.empty(); }
    void clear_secrets();
    void focus_password();
    void set_on_change(std::function<void()> cb) { on_change_ = std::move(cb); }
    void set_on_enter(std::function<void()> cb) { on_enter_ = std::move(cb); }
    void refresh_theme();

  private:
    void toggle_reveal();
    void pick_key_file();
    void clear_key_file();

    wxTextCtrl* pw_masked_{nullptr};
    wxTextCtrl* pw_plain_{nullptr};
    wxButton* toggle_btn_{nullptr};
    wxStaticText* key_label_{nullptr};
    wxButton* clear_key_btn_{nullptr};
    bool revealed_{false};
    std::string key_file_path_;
    std::function<void()> on_change_;
    std::function<void()> on_enter_;
};

/// Implemented by AppController to track sensitive modal dialogs across lock events & capture
/// policy.
class ISensitiveDialogHost {
  public:
    virtual ~ISensitiveDialogHost() = default;
    virtual void register_sensitive_dialog(wxDialog* dlg, bool sensitive) = 0;
    virtual void unregister_sensitive_dialog(wxDialog* dlg) = 0;
    virtual void apply_privacy_to_window(wxWindow* win, bool sensitive) = 0;
};

/// Base class for top-level navigation pages (Vault, Settings, Diagnostics).
class AppPagePanel : public wxPanel {
  public:
    using wxPanel::wxPanel;
    virtual void refresh_theme() {}
    virtual void focus_search() {}
};

/// Base modal dialog enforcing capture exclusion, lock-time auto-close, Escape handling, and modern
/// spacing.
class VaultDialogBase : public wxDialog {
  public:
    VaultDialogBase(wxWindow* parent, ISensitiveDialogHost* host, const wxString& title,
                    const wxSize& initial_size, bool sensitive = true, bool resizable = false);
    ~VaultDialogBase() override;

    void close_for_lock();

  protected:
    /// Subclasses wipe secret fields here when closed or locked.
    virtual void wipe_secrets() {}

    [[nodiscard]] wxBoxSizer* root_sizer() const noexcept { return root_sizer_; }
    void finish_layout(bool fit_height = false);

  private:
    ISensitiveDialogHost* host_{nullptr};
    bool sensitive_{true};
    wxBoxSizer* root_sizer_{nullptr};
};

// ---- Small styled UI helpers ----------------------------------------------------
[[nodiscard]] wxStaticText* make_title_label(wxWindow* parent, std::string_view text);
[[nodiscard]] wxStaticText* make_section_label(wxWindow* parent, std::string_view text);
[[nodiscard]] wxStaticText* make_muted_label(wxWindow* parent, std::string_view text,
                                             int wrap_width = -1);
[[nodiscard]] wxButton* make_primary_button(wxWindow* parent, std::string_view label,
                                            wxWindowID id = wxID_ANY);
[[nodiscard]] wxButton* make_secondary_button(wxWindow* parent, std::string_view label,
                                              wxWindowID id = wxID_ANY);
[[nodiscard]] wxButton* make_danger_button(wxWindow* parent, std::string_view label,
                                           wxWindowID id = wxID_ANY);

/// Subtle 1px hairline divider that automatically follows the active theme border color.
[[nodiscard]] wxPanel* make_divider(wxWindow* parent, bool vertical = false);

/// Wraps text (including CJK without spaces and long unbroken tokens) so no line exceeds max_width.
[[nodiscard]] wxString wrap_text_to_width(wxWindow* win, const wxString& text, int max_width);

struct ResponsiveLabel {
    wxWeakRef<wxStaticText> ctrl;
    wxString raw;
    int inset{0};
};

/// Prunes destroyed labels, re-wraps surviving labels to (viewport_width - outer_pad - inset),
/// and sets min-width to 0 so labels never inflate a scrolled pane's virtual width.
void apply_responsive_wraps(std::vector<ResponsiveLabel>& labels, int viewport_width,
                            int outer_pad);

[[nodiscard]] bool confirm_dialog(wxWindow* parent, ISensitiveDialogHost* host,
                                  std::string_view title, std::string_view message,
                                  std::string_view confirm_label, bool danger = false);

void alert_dialog(wxWindow* parent, std::string_view title, std::string_view message,
                  bool is_error = false);

[[nodiscard]] std::optional<std::string>
prompt_text_dialog(wxWindow* parent, ISensitiveDialogHost* host, std::string_view title,
                   std::string_view prompt, std::string_view initial, std::string_view ok_label,
                   std::function<std::optional<std::string>(std::string_view)> validate,
                   std::string_view invalid_msg, bool multiline = false);

} // namespace moonpassword::ui
