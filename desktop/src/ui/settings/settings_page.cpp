#include "moonpassword/ui/settings_views.hpp"

#include <algorithm>
#include <array>

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/gauge.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>

#include "moonpassword/logic/build_info.hpp"
#include "moonpassword/logic/shell_prefs.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/update_view.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui {

namespace {

constexpr std::array<const char*, 3> kThemeKeys = {"system", "light", "dark"};
constexpr std::array<const char*, 6> kAccentKeys = {"#4F46E5", "#2563EB", "#0D9488",
                                                    "#059669", "#D97706", "#E11D48"};
constexpr std::array<const char*, 6> kAccentLabels = {"月影靛蓝", "海洋蓝", "青碧",
                                                      "翡翠绿",   "琥珀",   "玫瑰"};
constexpr int kMaxSettingsWidth = 760;
constexpr int kSettingsPad = 24;

class SettingsPage final : public AppPagePanel {
  public:
    SettingsPage(wxWindow* parent, AppController& controller)
        : AppPagePanel(parent), controller_(controller) {
        scroll_ = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
        scroll_->SetScrollRate(0, 16);
        auto* root = new wxBoxSizer(wxVERTICAL);
        root->Add(scroll_, 1, wxEXPAND);
        SetSizer(root);

        col_ = new wxBoxSizer(wxVERTICAL);
        col_->Add(make_title_label(scroll_, logic::strings::kSettingsTitle), 0, wxBOTTOM, 4);
        auto* saved_lbl = make_muted_label(scroll_, logic::strings::kSettingsAutoSaved);
        register_wrap_label(saved_lbl, logic::strings::kSettingsAutoSaved, 0);
        col_->Add(saved_lbl, 0, wxEXPAND | wxBOTTOM, 18);

        // ---- Appearance Card ----------------------------------------------------
        appearance_card_ = new CardPanel(scroll_, wx_str(logic::strings::kSettingsAppearanceTitle),
                                         wx_str(logic::strings::kSettingsThemeHint));
        auto* app_body = appearance_card_->body_sizer();

        auto* theme_row = new wxBoxSizer(wxHORIZONTAL);
        theme_row->Add(make_section_label(appearance_card_, logic::strings::kSettingsTheme), 1,
                       wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
        wxArrayString theme_items;
        theme_items.Add(wx_str(logic::strings::kThemeSystem));
        theme_items.Add(wx_str(logic::strings::kThemeLight));
        theme_items.Add(wx_str(logic::strings::kThemeDark));
        theme_choice_ =
            new wxChoice(appearance_card_, wxID_ANY, wxDefaultPosition, wxDefaultSize, theme_items);
        theme_choice_->SetMinSize(wxSize(168, 28));
        theme_row->Add(theme_choice_, 0, wxALIGN_CENTER_VERTICAL);
        app_body->Add(theme_row, 0, wxEXPAND);
        app_body->Add(make_divider(appearance_card_), 0, wxEXPAND | wxTOP | wxBOTTOM, 10);

        auto* accent_row = new wxBoxSizer(wxHORIZONTAL);
        accent_row->Add(make_section_label(appearance_card_, logic::strings::kSettingsAccent), 1,
                        wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
        wxArrayString accent_items;
        for (const char* lbl : kAccentLabels)
            accent_items.Add(wx_str(lbl));
        accent_choice_ = new wxChoice(appearance_card_, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                      accent_items);
        accent_choice_->SetMinSize(wxSize(168, 28));
        accent_row->Add(accent_choice_, 0, wxALIGN_CENTER_VERTICAL);
        app_body->Add(accent_row, 0, wxEXPAND | wxBOTTOM, 8);

        restart_row_ = new wxBoxSizer(wxHORIZONTAL);
        restart_lbl_ = new wxStaticText(appearance_card_, wxID_ANY,
                                        wx_str(logic::strings::kSettingsRestartPrompt));
        restart_lbl_->SetForegroundColour(theme().info);
        restart_btn_ = make_secondary_button(appearance_card_, logic::strings::kBtnRestartNow);
        restart_row_->Add(restart_lbl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        restart_row_->Add(restart_btn_, 0);
        restart_row_->Show(false);
        app_body->Add(restart_row_, 0, wxEXPAND);
        col_->Add(appearance_card_, 0, wxEXPAND | wxBOTTOM, 16);

        // ---- General Card -------------------------------------------------------
        general_card_ = new CardPanel(scroll_, wx_str(logic::strings::kSettingsGeneralTitle));
        auto* gen_body = general_card_->body_sizer();
        autostart_chk_ =
            new wxCheckBox(general_card_, wxID_ANY, wx_str(logic::strings::kSettingsAutoStart));
        capture_chk_ =
            new wxCheckBox(general_card_, wxID_ANY, wx_str(logic::strings::kVaultPreventCapture));
        notify_chk_ =
            new wxCheckBox(general_card_, wxID_ANY, wx_str(logic::strings::kSettingsNotifications));
        gen_body->Add(autostart_chk_, 0);
        gen_body->Add(make_divider(general_card_), 0, wxEXPAND | wxTOP | wxBOTTOM, 10);
        gen_body->Add(capture_chk_, 0, wxBOTTOM, 3);
        auto* cap_note = make_muted_label(general_card_, logic::strings::kVaultPreventCaptureNote);
        register_wrap_label(cap_note, logic::strings::kVaultPreventCaptureNote, 38);
        gen_body->Add(cap_note, 0, wxEXPAND);
        gen_body->Add(make_divider(general_card_), 0, wxEXPAND | wxTOP | wxBOTTOM, 10);
        gen_body->Add(notify_chk_, 0, wxBOTTOM, 3);
        auto* not_note =
            make_muted_label(general_card_, logic::strings::kSettingsNotificationsHint);
        register_wrap_label(not_note, logic::strings::kSettingsNotificationsHint, 38);
        gen_body->Add(not_note, 0, wxEXPAND);
        col_->Add(general_card_, 0, wxEXPAND | wxBOTTOM, 16);

        // ---- Account, Sync, SSH Cards ------------------------------------------
        account_card_ = new AccountSettingsCard(scroll_, controller_);
        col_->Add(account_card_, 0, wxEXPAND | wxBOTTOM, 16);

        sync_card_ = new VaultSyncSettingsCard(scroll_, controller_);
        col_->Add(sync_card_, 0, wxEXPAND | wxBOTTOM, 16);

        ssh_card_ = new SshSettingsCard(scroll_, controller_);
        col_->Add(ssh_card_, 0, wxEXPAND | wxBOTTOM, 16);

        // ---- Update Card --------------------------------------------------------
        update_card_ = new CardPanel(scroll_, wx_str(logic::strings::kSettingsUpdateTitle));
        auto* upd_body = update_card_->body_sizer();
        auto* upd_row = new wxBoxSizer(wxHORIZONTAL);
        update_lbl_ = new wxStaticText(update_card_, wxID_ANY, wxEmptyString);
        update_btn_ = make_primary_button(update_card_, logic::strings::kUpdateButtonCheck);
        upd_row->Add(update_lbl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
        upd_row->Add(update_btn_, 0);
        upd_body->Add(upd_row, 0, wxEXPAND | wxBOTTOM, 8);

        update_progress_ = new wxGauge(update_card_, wxID_ANY, 100);
        update_progress_->Hide();
        upd_body->Add(update_progress_, 0, wxEXPAND | wxBOTTOM, 8);

        auto_upd_chk_ = new wxCheckBox(update_card_, wxID_ANY, wx_str(logic::strings::kUpdateAuto));
        upd_body->Add(auto_upd_chk_, 0, wxBOTTOM, 3);
        auto* upd_hint = make_muted_label(update_card_, logic::strings::kUpdateAutoHint);
        register_wrap_label(upd_hint, logic::strings::kUpdateAutoHint, 38);
        upd_body->Add(upd_hint, 0, wxEXPAND);
        col_->Add(update_card_, 0, wxEXPAND | wxBOTTOM, 16);

        // ---- About Card ---------------------------------------------------------
        about_card_ = new CardPanel(scroll_, wx_str(logic::strings::kSettingsAboutTitle));
        auto* abt_body = about_card_->body_sizer();
        abt_body->Add(new wxStaticText(about_card_, wxID_ANY,
                                       wx_str(std::string(logic::strings::kAboutVersionLabel) +
                                              ": " + std::string(logic::build_info::kVersionName))),
                      0, wxBOTTOM, 4);
        abt_body->Add(new wxStaticText(about_card_, wxID_ANY,
                                       wx_str(std::string(logic::strings::kAboutDeviceLabel) +
                                              ": " + controller_.platform().system->device_name())),
                      0);
        col_->Add(about_card_, 0, wxEXPAND);

        auto* outer = new wxBoxSizer(wxHORIZONTAL);
        left_sp_ = outer->AddSpacer(kSettingsPad);
        outer->Add(col_, 1, wxEXPAND | wxTOP | wxBOTTOM, kSettingsPad);
        right_sp_ = outer->AddSpacer(kSettingsPad);
        scroll_->SetSizer(outer);
        scroll_->Bind(wxEVT_SIZE, [this](wxSizeEvent& ev) {
            ev.Skip();
            schedule_relayout(false);
        });

        // ---- Bindings -----------------------------------------------------------
        auto on_theme_change = [this](wxCommandEvent&) {
            if (syncing_)
                return;
            const int t_idx = std::clamp(theme_choice_->GetSelection(), 0, 2);
            const int a_idx = std::clamp(accent_choice_->GetSelection(), 0, 5);
            controller_.set_theme(kThemeKeys[static_cast<std::size_t>(t_idx)],
                                  std::string(kAccentKeys[static_cast<std::size_t>(a_idx)]));
        };
        theme_choice_->Bind(wxEVT_CHOICE, on_theme_change);
        accent_choice_->Bind(wxEVT_CHOICE, on_theme_change);
        restart_btn_->Bind(wxEVT_BUTTON,
                           [this](wxCommandEvent&) { controller_.restart_application(); });

        autostart_chk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            if (!syncing_)
                controller_.set_autostart_enabled(autostart_chk_->GetValue());
        });
        capture_chk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            if (!syncing_)
                controller_.set_prevent_capture(capture_chk_->GetValue());
        });
        notify_chk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            if (!syncing_)
                controller_.set_notifications(notify_chk_->GetValue());
        });
        update_btn_->Bind(wxEVT_BUTTON,
                          [this](wxCommandEvent&) { controller_.run_update_action(this); });
        auto_upd_chk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            if (!syncing_)
                controller_.set_auto_download_update(auto_upd_chk_->GetValue());
        });

        state_sub_ = controller_.add_state_listener([this]() { sync_from_controller(); });
        refresh_theme();
        sync_from_controller();
        relayout_responsive(true);
    }

    ~SettingsPage() override {
        if (state_sub_ != 0)
            controller_.remove_state_listener(state_sub_);
    }

    void refresh_theme() override {
        const auto& pal = theme();
        SetBackgroundColour(pal.bg_window);
        scroll_->SetBackgroundColour(pal.bg_window);
        appearance_card_->refresh_theme();
        general_card_->refresh_theme();
        account_card_->refresh_theme();
        sync_card_->refresh_theme();
        ssh_card_->refresh_theme();
        update_card_->refresh_theme();
        about_card_->refresh_theme();
        restart_lbl_->SetForegroundColour(pal.info);
        Refresh();
    }

  private:
    void register_wrap_label(wxStaticText* lbl, std::string_view text, int inset) {
        if (!lbl)
            return;
        lbl->SetMinSize(wxSize(0, -1));
        wrap_labels_.push_back(ResponsiveLabel{wxWeakRef<wxStaticText>(lbl), wx_str(text), inset});
    }

    void schedule_relayout(bool force) {
        relayout_force_ = relayout_force_ || force;
        if (relayout_queued_)
            return;
        relayout_queued_ = true;
        CallAfter([this]() {
            const bool f = relayout_force_;
            relayout_queued_ = false;
            relayout_force_ = false;
            relayout_responsive(f);
        });
    }

    void relayout_responsive(bool force) {
        if (!scroll_)
            return;
        const int cw = scroll_->GetClientSize().GetWidth();
        if (cw < 200)
            return;
        if (!force && cw == last_layout_w_)
            return;
        last_layout_w_ = cw;

        const int content_w = std::min(kMaxSettingsWidth, std::max(180, cw - kSettingsPad * 2));
        const int side_pad = std::max(kSettingsPad, (cw - content_w) / 2);
        if (left_sp_)
            left_sp_->AssignSpacer(side_pad, 0);
        if (right_sp_)
            right_sp_->AssignSpacer(side_pad, 0);

        apply_responsive_wraps(wrap_labels_, content_w, 4);
        col_->SetMinSize(wxSize(content_w, -1));
        scroll_->FitInside();
        const wxSize vs = scroll_->GetVirtualSize();
        if (vs.GetWidth() != cw) {
            scroll_->SetVirtualSize(cw, vs.GetHeight());
        }
        scroll_->Layout();
    }

    void sync_from_controller() {
        syncing_ = true;
        const auto& p = controller_.prefs();
        int t_sel = 0;
        for (int i = 0; i < 3; ++i) {
            if (p.theme == kThemeKeys[static_cast<std::size_t>(i)])
                t_sel = i;
        }
        theme_choice_->SetSelection(t_sel);

        int a_sel = 0;
        if (p.accent) {
            for (int i = 0; i < 6; ++i) {
                if (*p.accent == kAccentKeys[static_cast<std::size_t>(i)])
                    a_sel = i;
            }
        }
        accent_choice_->SetSelection(a_sel);

        restart_row_->Show(controller_.theme_restart_needed());
        autostart_chk_->SetValue(controller_.is_autostart_enabled());
        capture_chk_->SetValue(p.prevent_capture);
        notify_chk_->SetValue(p.notifications);

        const auto& u = controller_.update_info();
        update_lbl_->SetLabel(wx_str(logic::update_view::text(u)));
        const std::string btn_txt = logic::update_view::button_text(u);
        update_btn_->Show(!btn_txt.empty());
        if (!btn_txt.empty()) {
            update_btn_->SetLabel(wx_str(btn_txt));
        }
        update_btn_->Enable(u.enabled);
        const bool downloading = (u.state == "downloading");
        update_progress_->Show(downloading);
        if (downloading) {
            update_progress_->SetValue(
                static_cast<int>(std::clamp(u.progress_fraction(), 0.0, 1.0) * 100.0));
        }
        auto_upd_chk_->SetValue(u.auto_download);
        auto_upd_chk_->Enable(u.enabled);
        syncing_ = false;
        scroll_->Layout();
    }

    AppController& controller_;
    AppController::ListenerId state_sub_{0};
    wxScrolledWindow* scroll_{nullptr};

    CardPanel* appearance_card_{nullptr};
    wxChoice* theme_choice_{nullptr};
    wxChoice* accent_choice_{nullptr};
    wxBoxSizer* restart_row_{nullptr};
    wxStaticText* restart_lbl_{nullptr};
    wxButton* restart_btn_{nullptr};

    CardPanel* general_card_{nullptr};
    wxCheckBox* autostart_chk_{nullptr};
    wxCheckBox* capture_chk_{nullptr};
    wxCheckBox* notify_chk_{nullptr};

    AccountSettingsCard* account_card_{nullptr};
    VaultSyncSettingsCard* sync_card_{nullptr};
    SshSettingsCard* ssh_card_{nullptr};

    CardPanel* update_card_{nullptr};
    wxStaticText* update_lbl_{nullptr};
    wxButton* update_btn_{nullptr};
    wxGauge* update_progress_{nullptr};
    wxCheckBox* auto_upd_chk_{nullptr};

    CardPanel* about_card_{nullptr};
    wxBoxSizer* col_{nullptr};
    wxSizerItem* left_sp_{nullptr};
    wxSizerItem* right_sp_{nullptr};
    std::vector<ResponsiveLabel> wrap_labels_;
    int last_layout_w_{0};
    bool relayout_queued_{false};
    bool relayout_force_{false};
    bool syncing_{false};
};

} // namespace

AppPagePanel* create_settings_page(wxWindow* parent, AppController& controller) {
    return new SettingsPage(parent, controller);
}

} // namespace moonpassword::ui
