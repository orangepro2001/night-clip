#include "moonpassword/ui/vault_views.hpp"

#include <chrono>
#include <vector>

#include <wx/choice.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/icons.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

class VaultLockPanel::Impl {
  public:
    wxScrolledWindow* scroll{nullptr};
    CardPanel* card{nullptr};
    wxStaticText* title_lbl{nullptr};
    wxStaticText* intro_lbl{nullptr};
    wxStaticText* reason_lbl{nullptr};
    wxStaticText* slow_lbl{nullptr};

    CredsPanel* creds{nullptr};

    // Create-only controls
    wxPanel* create_extra{nullptr};
    wxTextCtrl* confirm_box{nullptr};
    StrengthBar* strength_bar{nullptr};
    wxChoice* kdf_choice{nullptr};
    wxPanel* warn_box{nullptr};
    wxStaticText* warn_title{nullptr};
    wxStaticText* warn_text{nullptr};

    wxStaticText* error_lbl{nullptr};
    wxButton* submit_btn{nullptr};
    bool busy{false};
};

VaultLockPanel::VaultLockPanel(wxWindow* parent, AppController& controller,
                               std::function<void()> on_vault_created,
                               std::function<void()> on_vault_unlocked)
    : wxPanel(parent, wxID_ANY), controller_(controller),
      on_vault_created_(std::move(on_vault_created)),
      on_vault_unlocked_(std::move(on_vault_unlocked)), countdown_timer_(this),
      strength_timer_(this), impl_(new Impl()) {
    impl_->scroll =
        new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
    impl_->scroll->SetScrollRate(0, 16);
    auto* outer_root = new wxBoxSizer(wxVERTICAL);
    outer_root->Add(impl_->scroll, 1, wxEXPAND);
    SetSizer(outer_root);

    auto* center_row = new wxBoxSizer(wxHORIZONTAL);
    center_row->AddStretchSpacer(1);
    auto* center_col = new wxBoxSizer(wxVERTICAL);

    impl_->card = new CardPanel(impl_->scroll);
    impl_->card->SetMinSize(wxSize(460, -1));
    impl_->card->SetMaxSize(wxSize(500, -1));
    auto* body = impl_->card->body_sizer();

    auto* logo_row = new wxBoxSizer(wxHORIZONTAL);
    logo_row->Add(new wxStaticBitmap(impl_->card, wxID_ANY, icons::render_brand_bitmap(40)), 0,
                  wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    auto* hdr_col = new wxBoxSizer(wxVERTICAL);
    impl_->title_lbl = make_title_label(impl_->card, logic::strings::kLockedTitle);
    impl_->intro_lbl = make_muted_label(impl_->card, logic::strings::kLockedHint, 380);
    hdr_col->Add(impl_->title_lbl, 0, wxBOTTOM, 2);
    hdr_col->Add(impl_->intro_lbl, 0);
    logo_row->Add(hdr_col, 1, wxALIGN_CENTER_VERTICAL);
    body->Add(logo_row, 0, wxEXPAND | wxBOTTOM, 14);

    impl_->reason_lbl = new wxStaticText(impl_->card, wxID_ANY, wxEmptyString);
    impl_->reason_lbl->SetForegroundColour(theme().info);
    impl_->reason_lbl->Hide();
    body->Add(impl_->reason_lbl, 0, wxEXPAND | wxBOTTOM, 8);

    impl_->slow_lbl = make_muted_label(impl_->card, logic::strings::kUnlockSlowDevice, 420);
    impl_->slow_lbl->Hide();
    body->Add(impl_->slow_lbl, 0, wxEXPAND | wxBOTTOM, 8);

    impl_->creds = new CredsPanel(impl_->card, logic::strings::kLabelMasterPassword, true);
    body->Add(impl_->creds, 0, wxEXPAND | wxBOTTOM, 10);

    // ---- Create-mode extra widgets ----------------------------------------------
    impl_->create_extra = new wxPanel(impl_->card, wxID_ANY);
    auto* ce_col = new wxBoxSizer(wxVERTICAL);

    ce_col->Add(make_section_label(impl_->create_extra, logic::strings::kLabelConfirmPassword), 0,
                wxBOTTOM, 4);
    impl_->confirm_box =
        new wxTextCtrl(impl_->create_extra, wxID_ANY, wxEmptyString, wxDefaultPosition,
                       wxDefaultSize, wxTE_PASSWORD | wxTE_PROCESS_ENTER);
    ce_col->Add(impl_->confirm_box, 0, wxEXPAND | wxBOTTOM, 8);

    impl_->strength_bar = new StrengthBar(impl_->create_extra);
    ce_col->Add(impl_->strength_bar, 0, wxEXPAND | wxBOTTOM, 10);

    ce_col->Add(make_section_label(impl_->create_extra, logic::strings::kLabelKdf), 0, wxBOTTOM, 4);
    wxArrayString kdfs;
    for (auto k : logic::forms::kdf_choices()) {
        kdfs.Add(wx_str(logic::forms::kdf_label(k)));
    }
    impl_->kdf_choice =
        new wxChoice(impl_->create_extra, wxID_ANY, wxDefaultPosition, wxDefaultSize, kdfs);
    impl_->kdf_choice->SetSelection(1); // standard
    ce_col->Add(impl_->kdf_choice, 0, wxEXPAND | wxBOTTOM, 10);

    ce_col->Add(make_muted_label(impl_->create_extra, logic::strings::kKeyFileRequiredNote, 420), 0,
                wxBOTTOM, 10);

    impl_->warn_box = new wxPanel(impl_->create_extra, wxID_ANY);
    auto* warn_col = new wxBoxSizer(wxVERTICAL);
    impl_->warn_title = make_section_label(impl_->warn_box, logic::strings::kCreateWarningTitle);
    impl_->warn_text = make_muted_label(impl_->warn_box, logic::strings::kCreateWarningText, 400);
    warn_col->Add(impl_->warn_title, 0, wxBOTTOM, 4);
    warn_col->Add(impl_->warn_text, 0, wxEXPAND);
    auto* warn_pad = new wxBoxSizer(wxVERTICAL);
    warn_pad->Add(warn_col, 1, wxEXPAND | wxALL, 12);
    impl_->warn_box->SetSizer(warn_pad);
    ce_col->Add(impl_->warn_box, 0, wxEXPAND);

    impl_->create_extra->SetSizer(ce_col);
    impl_->create_extra->Hide();
    body->Add(impl_->create_extra, 0, wxEXPAND | wxBOTTOM, 10);

    impl_->error_lbl = new wxStaticText(impl_->card, wxID_ANY, wxEmptyString);
    impl_->error_lbl->SetForegroundColour(theme().danger);
    impl_->error_lbl->Wrap(420);
    impl_->error_lbl->Hide();
    body->Add(impl_->error_lbl, 0, wxEXPAND | wxBOTTOM, 10);

    impl_->submit_btn = make_primary_button(impl_->card, logic::strings::kBtnUnlock);
    impl_->submit_btn->SetMinSize(wxSize(-1, 34));
    body->Add(impl_->submit_btn, 0, wxEXPAND);

    center_col->AddStretchSpacer(2);
    center_col->AddSpacer(24);
    center_col->Add(impl_->card, 0, wxALIGN_CENTER_HORIZONTAL);
    center_col->AddSpacer(24);
    center_col->AddStretchSpacer(3);
    center_row->Add(center_col, 0, wxEXPAND);
    center_row->AddStretchSpacer(1);
    impl_->scroll->SetSizer(center_row);

    // ---- Events -----------------------------------------------------------------
    impl_->submit_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (mode_ == logic::VaultScreen::Create) {
            do_create();
        } else {
            do_unlock();
        }
    });
    auto on_enter = [this]() {
        if (mode_ == logic::VaultScreen::Create) {
            do_create();
        } else {
            do_unlock();
        }
    };
    impl_->creds->set_on_enter(on_enter);
    impl_->confirm_box->Bind(wxEVT_TEXT_ENTER, [on_enter](wxCommandEvent&) { on_enter(); });
    impl_->creds->set_on_change([this]() {
        if (impl_->error_lbl->IsShown()) {
            impl_->error_lbl->Hide();
            impl_->card->Layout();
        }
        if (mode_ == logic::VaultScreen::Create) {
            strength_timer_.StartOnce(160);
        }
    });

    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { update_countdown(); }, countdown_timer_.GetId());
    Bind(
        wxEVT_TIMER,
        [this](wxTimerEvent&) {
            const std::string pw = impl_->creds->password_utf8();
            if (pw.empty() || !controller_.is_core_running()) {
                impl_->strength_bar->clear();
                return;
            }
            controller_.run_async(
                [this, pw]() { return controller_.vault_api().strength(pw); },
                [this](std::expected<logic::PasswordStrength, core::CoreError> res) {
                    if (res)
                        impl_->strength_bar->set_strength(*res);
                });
        },
        strength_timer_.GetId());

    refresh_theme();
    set_mode(logic::VaultScreen::Locked);
}

VaultLockPanel::~VaultLockPanel() {
    clear_secrets();
    delete impl_;
    impl_ = nullptr;
}

void VaultLockPanel::set_mode(logic::VaultScreen screen) {
    mode_ = screen;
    const bool is_create = (screen == logic::VaultScreen::Create);
    impl_->create_extra->Show(is_create);
    impl_->title_lbl->SetLabel(
        wx_str(is_create ? logic::strings::kCreateTitle : logic::strings::kLockedTitle));
    impl_->intro_lbl->SetLabel(
        wx_str(is_create ? logic::strings::kCreateIntro : logic::strings::kLockedHint));
    impl_->intro_lbl->Wrap(380);
    impl_->submit_btn->SetLabel(
        wx_str(is_create ? logic::strings::kBtnCreateVault : logic::strings::kBtnUnlock));

    impl_->error_lbl->Hide();
    refresh_state();
    impl_->creds->focus_password();
}

void VaultLockPanel::refresh_state() {
    if (mode_ == logic::VaultScreen::Locked) {
        const std::string note = logic::vault_screens::locked_note(controller_.lock_reason());
        impl_->reason_lbl->SetLabel(wx_str(note));
        impl_->reason_lbl->Show(!note.empty());
        impl_->slow_lbl->Show(controller_.unlock_slow_hint());

        const int retry_s = controller_.vault_status().retry_after_s;
        if (retry_s > 0 && !rate_limit_.is_blocked()) {
            rate_limit_.start(retry_s);
        }
        update_countdown();
    } else {
        impl_->reason_lbl->Hide();
        impl_->slow_lbl->Hide();
    }
    impl_->card->Layout();
    impl_->scroll->Layout();
}

void VaultLockPanel::refresh_theme() {
    const auto& pal = theme();
    SetBackgroundColour(pal.bg_window);
    impl_->scroll->SetBackgroundColour(pal.bg_window);
    impl_->card->refresh_theme();
    impl_->creds->refresh_theme();
    impl_->strength_bar->refresh_theme();
    impl_->create_extra->SetBackgroundColour(pal.bg_card);
    impl_->warn_box->SetBackgroundColour(pal.warning_bg);
    impl_->warn_title->SetForegroundColour(pal.warning);
    impl_->warn_text->SetForegroundColour(pal.text_secondary);
    impl_->reason_lbl->SetForegroundColour(pal.info);
    impl_->error_lbl->SetForegroundColour(pal.danger);
    Refresh();
}

void VaultLockPanel::clear_secrets() {
    impl_->creds->clear_secrets();
    impl_->confirm_box->ChangeValue(wxEmptyString);
    impl_->strength_bar->clear();
}

void VaultLockPanel::update_countdown() {
    const int left = rate_limit_.seconds_left();
    if (left > 0) {
        impl_->error_lbl->SetLabel(wx_str(logic::strings::unlock_wait(left)));
        impl_->error_lbl->Show();
        impl_->submit_btn->Enable(false);
        if (!countdown_timer_.IsRunning())
            countdown_timer_.Start(500);
    } else {
        countdown_timer_.Stop();
        if (!impl_->busy && mode_ == logic::VaultScreen::Locked) {
            impl_->submit_btn->Enable(controller_.is_core_running());
        }
    }
    impl_->card->Layout();
}

void VaultLockPanel::do_create() {
    if (impl_->busy || !controller_.is_core_running())
        return;
    std::string kf_err;
    auto creds = impl_->creds->read_creds(&kf_err);
    if (!kf_err.empty()) {
        impl_->error_lbl->SetLabel(wx_str(kf_err));
        impl_->error_lbl->Show();
        impl_->card->Layout();
        return;
    }
    std::string confirm = utf8_str(impl_->confirm_box->GetValue());
    auto [err, _weak] = logic::forms::check_create(creds.password, confirm, {});
    logic::secure_zero_string(confirm);
    if (err) {
        creds.wipe();
        impl_->error_lbl->SetLabel(wx_str(*err));
        impl_->error_lbl->Show();
        impl_->card->Layout();
        return;
    }

    const int kdf_sel = impl_->kdf_choice->GetSelection();
    const auto choices = logic::forms::kdf_choices();
    const std::string kdf = (kdf_sel >= 0 && kdf_sel < static_cast<int>(choices.size()))
                                ? std::string(choices[static_cast<std::size_t>(kdf_sel)])
                                : "standard";

    impl_->busy = true;
    impl_->submit_btn->Enable(false);
    impl_->submit_btn->SetLabel(wx_str(logic::strings::kCreating));
    controller_.run_async(
        [this, creds = std::move(creds), kdf]() mutable {
            auto r = controller_.vault_api().create(creds, kdf);
            creds.wipe();
            return r;
        },
        [this](std::expected<int, core::CoreError> res) {
            impl_->busy = false;
            impl_->submit_btn->Enable(true);
            impl_->submit_btn->SetLabel(wx_str(logic::strings::kBtnCreateVault));
            if (!res) {
                impl_->error_lbl->SetLabel(
                    wx_str(logic::error_for_vault(res.error().code, res.error().retry_after_s)));
                impl_->error_lbl->Show();
                impl_->card->Layout();
                return;
            }
            clear_secrets();
            if (on_vault_created_)
                on_vault_created_();
        });
}

void VaultLockPanel::do_unlock() {
    if (impl_->busy || !controller_.is_core_running() || rate_limit_.is_blocked())
        return;
    std::string kf_err;
    auto creds = impl_->creds->read_creds(&kf_err);
    if (!kf_err.empty()) {
        impl_->error_lbl->SetLabel(wx_str(kf_err));
        impl_->error_lbl->Show();
        impl_->card->Layout();
        return;
    }
    if (creds.password.empty() && creds.key_file.empty()) {
        impl_->error_lbl->SetLabel(wx_str(logic::strings::kCreateEmptyPassword));
        impl_->error_lbl->Show();
        impl_->card->Layout();
        return;
    }

    impl_->busy = true;
    impl_->submit_btn->Enable(false);
    impl_->submit_btn->SetLabel(wx_str(logic::strings::kUnlocking));
    const auto t0 = std::chrono::steady_clock::now();

    controller_.run_async(
        [this, creds = std::move(creds)]() mutable {
            auto r = controller_.vault_api().unlock(creds);
            creds.wipe();
            return r;
        },
        [this, t0](std::expected<int, core::CoreError> res) {
            impl_->busy = false;
            impl_->submit_btn->SetLabel(wx_str(logic::strings::kBtnUnlock));
            if (!res) {
                if (res.error().retry_after_s > 0) {
                    rate_limit_.start(res.error().retry_after_s);
                }
                impl_->error_lbl->SetLabel(
                    wx_str(logic::error_for_vault(res.error().code, res.error().retry_after_s)));
                impl_->error_lbl->Show();
                update_countdown();
                return;
            }
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - t0);
            controller_.mark_unlock_elapsed(elapsed);
            clear_secrets();
            rate_limit_.clear();
            countdown_timer_.Stop();
            if (on_vault_unlocked_)
                on_vault_unlocked_();
        });
}

} // namespace moonpassword::ui
