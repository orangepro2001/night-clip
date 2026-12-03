#include "moonpassword/ui/vault_views.hpp"

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/listbox.h>
#include <wx/notebook.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

namespace {

// ---- PasswordGeneratorDialog ----------------------------------------------------

class PasswordGeneratorDialog final : public VaultDialogBase {
  public:
    PasswordGeneratorDialog(wxWindow* parent, AppController& controller, bool initial_passphrase)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kGeneratorTitle),
                          wxSize(480, -1), true),
          controller_(controller) {
        auto* root = root_sizer();

        auto* mode_row = new wxBoxSizer(wxHORIZONTAL);
        wxArrayString modes;
        modes.Add(wx_str(logic::strings::kGenModePassword));
        modes.Add(wx_str(logic::strings::kGenModePassphrase));
        mode_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, modes);
        mode_choice_->SetSelection(initial_passphrase ? 1 : 0);
        mode_row->Add(mode_choice_, 1, wxEXPAND);
        root->Add(mode_row, 0, wxEXPAND | wxBOTTOM, 10);

        preview_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                      wxDefaultSize, wxTE_READONLY);
        preview_box_->SetFont(ThemeManager::instance().mono_font(2, true));
        root->Add(preview_box_, 0, wxEXPAND | wxBOTTOM, 8);

        strength_ = new StrengthBar(this);
        root->Add(strength_, 0, wxEXPAND | wxBOTTOM, 12);

        // Random password options
        pw_panel_ = new wxPanel(this, wxID_ANY);
        auto* pw_col = new wxBoxSizer(wxVERTICAL);
        auto* len_row = new wxBoxSizer(wxHORIZONTAL);
        len_row->Add(make_section_label(pw_panel_, logic::strings::gen_length(20)), 1,
                     wxALIGN_CENTER_VERTICAL);
        len_spin_ = new wxSpinCtrl(pw_panel_, wxID_ANY, "20", wxDefaultPosition, wxSize(80, -1),
                                   wxSP_ARROW_KEYS, 8, 128, 20);
        len_row->Add(len_spin_, 0);
        pw_col->Add(len_row, 0, wxEXPAND | wxBOTTOM, 6);
        lower_chk_ = new wxCheckBox(pw_panel_, wxID_ANY, wx_str(logic::strings::kGenLower));
        upper_chk_ = new wxCheckBox(pw_panel_, wxID_ANY, wx_str(logic::strings::kGenUpper));
        digits_chk_ = new wxCheckBox(pw_panel_, wxID_ANY, wx_str(logic::strings::kGenDigits));
        symbols_chk_ = new wxCheckBox(pw_panel_, wxID_ANY, wx_str(logic::strings::kGenSymbols));
        ambig_chk_ = new wxCheckBox(pw_panel_, wxID_ANY, wx_str(logic::strings::kGenAmbiguous));
        lower_chk_->SetValue(true);
        upper_chk_->SetValue(true);
        digits_chk_->SetValue(true);
        symbols_chk_->SetValue(true);
        pw_col->Add(lower_chk_, 0, wxBOTTOM, 4);
        pw_col->Add(upper_chk_, 0, wxBOTTOM, 4);
        pw_col->Add(digits_chk_, 0, wxBOTTOM, 4);
        pw_col->Add(symbols_chk_, 0, wxBOTTOM, 4);
        pw_col->Add(ambig_chk_, 0);
        pw_panel_->SetSizer(pw_col);
        root->Add(pw_panel_, 0, wxEXPAND | wxBOTTOM, 12);

        // Passphrase options
        pp_panel_ = new wxPanel(this, wxID_ANY);
        auto* pp_col = new wxBoxSizer(wxVERTICAL);
        auto* word_row = new wxBoxSizer(wxHORIZONTAL);
        word_row->Add(make_section_label(pp_panel_, logic::strings::gen_words(6)), 1,
                      wxALIGN_CENTER_VERTICAL);
        words_spin_ = new wxSpinCtrl(pp_panel_, wxID_ANY, "6", wxDefaultPosition, wxSize(80, -1),
                                     wxSP_ARROW_KEYS, 3, 20, 6);
        word_row->Add(words_spin_, 0);
        pp_col->Add(word_row, 0, wxEXPAND | wxBOTTOM, 6);
        auto* sep_row = new wxBoxSizer(wxHORIZONTAL);
        sep_row->Add(make_section_label(pp_panel_, logic::strings::kGenSeparator), 1,
                     wxALIGN_CENTER_VERTICAL);
        sep_box_ = new wxTextCtrl(pp_panel_, wxID_ANY, "-", wxDefaultPosition, wxSize(80, -1));
        sep_row->Add(sep_box_, 0);
        pp_col->Add(sep_row, 0, wxEXPAND | wxBOTTOM, 6);
        cap_chk_ = new wxCheckBox(pp_panel_, wxID_ANY, wx_str(logic::strings::kGenCapitalize));
        num_chk_ = new wxCheckBox(pp_panel_, wxID_ANY, wx_str(logic::strings::kGenAddNumber));
        cap_chk_->SetValue(true);
        pp_col->Add(cap_chk_, 0, wxBOTTOM, 4);
        pp_col->Add(num_chk_, 0);
        pp_panel_->SetSizer(pp_col);
        root->Add(pp_panel_, 0, wxEXPAND | wxBOTTOM, 12);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        auto* regen_btn = make_secondary_button(this, logic::strings::kBtnRegenerate);
        auto* copy_btn = make_secondary_button(this, logic::strings::kBtnCopyField);
        btn_row->Add(regen_btn, 0, wxRIGHT, 6);
        btn_row->Add(copy_btn, 0);
        btn_row->AddStretchSpacer();
        auto* cancel_btn = make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL);
        auto* use_btn = make_primary_button(this, logic::strings::kBtnUsePassword, wxID_OK);
        btn_row->Add(cancel_btn, 0, wxRIGHT, 8);
        btn_row->Add(use_btn, 0);
        root->Add(btn_row, 0, wxEXPAND);

        auto trigger = [this]() { regenerate(); };
        mode_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
            sync_mode();
            regenerate();
        });
        len_spin_->Bind(wxEVT_SPINCTRL, [trigger](wxSpinEvent&) { trigger(); });
        words_spin_->Bind(wxEVT_SPINCTRL, [trigger](wxSpinEvent&) { trigger(); });
        sep_box_->Bind(wxEVT_TEXT, [trigger](wxCommandEvent&) { trigger(); });
        for (wxCheckBox* c :
             {lower_chk_, upper_chk_, digits_chk_, symbols_chk_, ambig_chk_, cap_chk_, num_chk_}) {
            c->Bind(wxEVT_CHECKBOX, [trigger](wxCommandEvent&) { trigger(); });
        }
        regen_btn->Bind(wxEVT_BUTTON, [trigger](wxCommandEvent&) { trigger(); });
        copy_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (!value_.empty()) {
                controller_.copy_sensitive(value_, logic::strings::kLabelPassword);
            }
        });
        use_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            accepted_ = true;
            EndModal(wxID_OK);
        });

        sync_mode();
        regenerate();
    }

    [[nodiscard]] std::optional<std::string> take_value() {
        if (!accepted_ || value_.empty())
            return std::nullopt;
        return std::move(value_);
    }

  protected:
    void wipe_secrets() override {
        if (!accepted_)
            logic::secure_zero_string(value_);
        if (preview_box_)
            preview_box_->ChangeValue(wxEmptyString);
    }

  private:
    void sync_mode() {
        const bool pp = (mode_choice_->GetSelection() == 1);
        pw_panel_->Show(!pp);
        pp_panel_->Show(pp);
        finish_layout(true);
    }

    void regenerate() {
        if (!controller_.is_core_running())
            return;
        core::GeneratorOptions opts;
        opts.passphrase = (mode_choice_->GetSelection() == 1);
        opts.length = len_spin_->GetValue();
        opts.lower = lower_chk_->GetValue();
        opts.upper = upper_chk_->GetValue();
        opts.digits = digits_chk_->GetValue();
        opts.symbols = symbols_chk_->GetValue();
        opts.exclude_ambiguous = ambig_chk_->GetValue();
        opts.words = words_spin_->GetValue();
        opts.separator = utf8_str(sep_box_->GetValue());
        opts.capitalize = cap_chk_->GetValue();
        opts.number = num_chk_->GetValue();

        const int gen = ++gen_id_;
        controller_.run_async(
            [this, opts]() { return controller_.vault_api().generate(opts); },
            [this, gen](std::expected<logic::GeneratedSecret, core::CoreError> res) {
                if (gen != gen_id_ || !res)
                    return;
                value_ = res->value;
                preview_box_->SetValue(wx_str(value_));
                strength_->set_strength(res->strength);
            });
    }

    AppController& controller_;
    wxChoice* mode_choice_{nullptr};
    wxTextCtrl* preview_box_{nullptr};
    StrengthBar* strength_{nullptr};
    wxPanel* pw_panel_{nullptr};
    wxSpinCtrl* len_spin_{nullptr};
    wxCheckBox* lower_chk_{nullptr};
    wxCheckBox* upper_chk_{nullptr};
    wxCheckBox* digits_chk_{nullptr};
    wxCheckBox* symbols_chk_{nullptr};
    wxCheckBox* ambig_chk_{nullptr};
    wxPanel* pp_panel_{nullptr};
    wxSpinCtrl* words_spin_{nullptr};
    wxTextCtrl* sep_box_{nullptr};
    wxCheckBox* cap_chk_{nullptr};
    wxCheckBox* num_chk_{nullptr};
    std::string value_;
    bool accepted_{false};
    int gen_id_{0};
};

// ---- HealthDialog ---------------------------------------------------------------

class HealthDialog final : public VaultDialogBase {
  public:
    HealthDialog(wxWindow* parent, AppController& controller)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kHealthTitle),
                          wxSize(620, 600), true, true),
          controller_(controller) {
        auto* root = root_sizer();
        summary_lbl_ = make_title_label(this, logic::strings::kWorking);
        root->Add(summary_lbl_, 0, wxEXPAND | wxBOTTOM, 4);
        root->Add(make_muted_label(this, logic::strings::kHealthNote, 560), 0, wxBOTTOM, 10);

        totp_note_lbl_ = make_muted_label(this, "", 560);
        totp_note_lbl_->Hide();
        root->Add(totp_note_lbl_, 0, wxBOTTOM, 8);

        list_ = new wxListBox(this, wxID_ANY);
        root->Add(list_, 1, wxEXPAND | wxBOTTOM, 10);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        auto* jump_btn = make_primary_button(this, logic::strings::kBtnViewEntry);
        jump_btn->Enable(false);
        btn_row->Add(jump_btn, 0);
        btn_row->AddStretchSpacer();
        btn_row->Add(make_secondary_button(this, logic::strings::kBtnClose, wxID_CANCEL), 0);
        root->Add(btn_row, 0, wxEXPAND);

        list_->Bind(wxEVT_LISTBOX, [this, jump_btn](wxCommandEvent&) {
            const int sel = list_->GetSelection();
            jump_btn->Enable(sel >= 0 && sel < static_cast<int>(row_ids_.size()) &&
                             !row_ids_[static_cast<std::size_t>(sel)].empty());
        });
        auto do_jump = [this]() {
            const int sel = list_->GetSelection();
            if (sel >= 0 && sel < static_cast<int>(row_ids_.size()) &&
                !row_ids_[static_cast<std::size_t>(sel)].empty()) {
                selected_id_ = row_ids_[static_cast<std::size_t>(sel)];
                EndModal(wxID_OK);
            }
        };
        list_->Bind(wxEVT_LISTBOX_DCLICK, [do_jump](wxCommandEvent&) { do_jump(); });
        jump_btn->Bind(wxEVT_BUTTON, [do_jump](wxCommandEvent&) { do_jump(); });

        finish_layout(false);
        load();
    }

    [[nodiscard]] const std::optional<std::string>& selected_entry_id() const noexcept {
        return selected_id_;
    }

  private:
    void load() {
        controller_.run_async(
            [this]() { return controller_.vault_api().health(); },
            [this](std::expected<logic::HealthReport, core::CoreError> res) {
                if (!res) {
                    summary_lbl_->SetLabel(wx_str(logic::error_for_vault(res.error().code)));
                    return;
                }
                const auto& r = *res;
                summary_lbl_->SetLabel(wx_str(logic::health_summary_text(r)));
                if (r.without_totp > 0) {
                    totp_note_lbl_->SetLabel(
                        wx_str(logic::strings::health_without_totp(r.without_totp)));
                    totp_note_lbl_->Show();
                }
                list_->Clear();
                row_ids_.clear();
                const auto groups = logic::build_health_groups(r);
                for (const auto& g : groups) {
                    list_->Append(wx_str("── " + g.title + " (" + std::to_string(g.items.size()) +
                                         ") — " + g.hint));
                    row_ids_.emplace_back();
                    for (const auto& item : g.items) {
                        std::string line = "    " + item.title;
                        if (!item.info.empty())
                            line += "  ·  " + item.info;
                        list_->Append(wx_str(line));
                        row_ids_.push_back(item.id);
                    }
                }
                Layout();
            });
    }

    AppController& controller_;
    wxStaticText* summary_lbl_{nullptr};
    wxStaticText* totp_note_lbl_{nullptr};
    wxListBox* list_{nullptr};
    std::vector<std::string> row_ids_;
    std::optional<std::string> selected_id_;
};

// ---- ChangeMasterDialog ---------------------------------------------------------

class ChangeMasterDialog final : public VaultDialogBase {
  public:
    ChangeMasterDialog(wxWindow* parent, AppController& controller)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kChangeMasterTitle),
                          wxSize(480, -1), true),
          controller_(controller) {
        auto* root = root_sizer();
        root->Add(make_muted_label(this, logic::strings::kChangeNote, 430), 0, wxBOTTOM, 10);

        cur_creds_ = new CredsPanel(this, logic::strings::kChangeCurrent, true);
        next_creds_ = new CredsPanel(this, logic::strings::kChangeNew, true);
        root->Add(cur_creds_, 0, wxEXPAND | wxBOTTOM, 10);
        root->Add(next_creds_, 0, wxEXPAND | wxBOTTOM, 8);

        root->Add(make_section_label(this, logic::strings::kLabelConfirmPassword), 0, wxBOTTOM, 4);
        confirm_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                      wxDefaultSize, wxTE_PASSWORD);
        root->Add(confirm_box_, 0, wxEXPAND | wxBOTTOM, 10);

        root->Add(make_section_label(this, logic::strings::kLabelKdf), 0, wxBOTTOM, 4);
        wxArrayString kdfs;
        for (auto k : logic::forms::kdf_choices())
            kdfs.Add(wx_str(logic::forms::kdf_label(k)));
        kdf_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, kdfs);
        const std::string cur_kdf = controller_.vault_status().kdf;
        kdf_choice_->SetSelection(cur_kdf == "low" ? 0 : (cur_kdf == "high" ? 2 : 1));
        root->Add(kdf_choice_, 0, wxEXPAND | wxBOTTOM, 10);

        purge_chk_ = new wxCheckBox(this, wxID_ANY, wx_str(logic::strings::kChangePurgeBackups));
        root->Add(purge_chk_, 0, wxBOTTOM, 10);

        err_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        err_lbl_->SetForegroundColour(theme().danger);
        err_lbl_->Wrap(430);
        err_lbl_->Hide();
        root->Add(err_lbl_, 0, wxEXPAND | wxBOTTOM, 8);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        btn_row->Add(make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL), 0,
                     wxRIGHT, 8);
        save_btn_ = make_primary_button(this, logic::strings::kBtnChange, wxID_OK);
        btn_row->Add(save_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        save_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_submit(); });
        finish_layout(true);
    }

  protected:
    void wipe_secrets() override {
        if (cur_creds_)
            cur_creds_->clear_secrets();
        if (next_creds_)
            next_creds_->clear_secrets();
        if (confirm_box_)
            confirm_box_->ChangeValue(wxEmptyString);
    }

  private:
    void on_submit() {
        std::string err1, err2;
        auto cur = cur_creds_->read_creds(&err1);
        auto next = next_creds_->read_creds(&err2);
        std::string confirm = utf8_str(confirm_box_->GetValue());
        std::optional<std::string> val_err;
        if (!err1.empty()) {
            val_err = err1;
        } else if (!err2.empty()) {
            val_err = err2;
        } else {
            val_err = logic::forms::check_change_master(cur.password, next.password, confirm);
        }
        logic::secure_zero_string(confirm);
        if (val_err) {
            cur.wipe();
            next.wipe();
            err_lbl_->SetLabel(wx_str(*val_err));
            err_lbl_->Show();
            finish_layout(true);
            return;
        }
        const auto choices = logic::forms::kdf_choices();
        const int sel = kdf_choice_->GetSelection();
        const std::string kdf = (sel >= 0 && sel < static_cast<int>(choices.size()))
                                    ? std::string(choices[static_cast<std::size_t>(sel)])
                                    : "standard";
        const bool purge = purge_chk_->GetValue();
        save_btn_->Enable(false);

        controller_.run_async(
            [this, cur = std::move(cur), next = std::move(next), kdf, purge]() mutable {
                auto r = controller_.vault_api().change_master(cur, next, kdf, purge);
                cur.wipe();
                next.wipe();
                return r;
            },
            [this](std::expected<int, core::CoreError> res) {
                save_btn_->Enable(true);
                if (!res) {
                    err_lbl_->SetLabel(wx_str(
                        logic::error_for_vault(res.error().code, res.error().retry_after_s)));
                    err_lbl_->Show();
                    finish_layout(true);
                    return;
                }
                controller_.clear_unlock_slow_hint();
                controller_.show_status(logic::strings::kChangeDone, StatusKind::Success);
                controller_.refresh_vault_status(false);
                EndModal(wxID_OK);
            });
    }

    AppController& controller_;
    CredsPanel* cur_creds_{nullptr};
    CredsPanel* next_creds_{nullptr};
    wxTextCtrl* confirm_box_{nullptr};
    wxChoice* kdf_choice_{nullptr};
    wxCheckBox* purge_chk_{nullptr};
    wxStaticText* err_lbl_{nullptr};
    wxButton* save_btn_{nullptr};
};

// ---- VaultSettingsDialog --------------------------------------------------------

class VaultSettingsDialog final : public VaultDialogBase {
  public:
    VaultSettingsDialog(wxWindow* parent, AppController& controller)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kVaultSettingsTitle),
                          wxSize(460, -1), false),
          controller_(controller) {
        auto* root = root_sizer();
        const auto& st = controller_.vault_status();

        root->Add(make_section_label(this, logic::strings::kVaultAutolockLabel), 0, wxBOTTOM, 4);
        autolock_box_ = new wxTextCtrl(this, wxID_ANY, wxString::Format("%d", st.autolock_s));
        root->Add(autolock_box_, 0, wxEXPAND | wxBOTTOM, 10);

        root->Add(make_section_label(this, logic::strings::kVaultClipClearLabel), 0, wxBOTTOM, 4);
        clip_box_ = new wxTextCtrl(this, wxID_ANY, wxString::Format("%d", st.clip_clear_s));
        root->Add(clip_box_, 0, wxEXPAND | wxBOTTOM, 10);

        capture_chk_ = new wxCheckBox(this, wxID_ANY, wx_str(logic::strings::kVaultPreventCapture));
        capture_chk_->SetValue(controller_.prefs().prevent_capture);
        root->Add(capture_chk_, 0, wxBOTTOM, 2);
        root->Add(make_muted_label(this, logic::strings::kVaultPreventCaptureNote, 410), 0,
                  wxBOTTOM, 10);

        if (!st.kdf.empty()) {
            root->Add(make_muted_label(this, logic::strings::vault_kdf_info(st.kdf), 410), 0,
                      wxBOTTOM, 10);
        }

        err_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        err_lbl_->SetForegroundColour(theme().danger);
        err_lbl_->Hide();
        root->Add(err_lbl_, 0, wxEXPAND | wxBOTTOM, 8);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        btn_row->Add(make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL), 0,
                     wxRIGHT, 8);
        save_btn_ = make_primary_button(this, logic::strings::kBtnSave, wxID_OK);
        btn_row->Add(save_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        save_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_save(); });
        finish_layout(true);
    }

  private:
    void on_save() {
        auto [auto_v, auto_err] = logic::forms::parse_autolock(utf8_str(autolock_box_->GetValue()));
        auto [clip_v, clip_err] = logic::forms::parse_clip_clear(utf8_str(clip_box_->GetValue()));
        if (auto_err || clip_err) {
            err_lbl_->SetLabel(wx_str(auto_err ? *auto_err : *clip_err));
            err_lbl_->Show();
            finish_layout(true);
            return;
        }
        controller_.set_prevent_capture(capture_chk_->GetValue());
        save_btn_->Enable(false);
        const int a_val = *auto_v;
        const int c_val = *clip_v;
        controller_.run_async(
            [this, a_val, c_val]() -> std::expected<void, core::CoreError> {
                if (auto r = controller_.core_api().settings_set("vault.autolock_s",
                                                                 std::to_string(a_val));
                    !r) {
                    return r;
                }
                return controller_.core_api().settings_set("vault.clipboard_clear_s",
                                                           std::to_string(c_val));
            },
            [this](std::expected<void, core::CoreError> res) {
                save_btn_->Enable(true);
                if (!res) {
                    err_lbl_->SetLabel(wx_str(logic::error_for_code(res.error().code)));
                    err_lbl_->Show();
                    finish_layout(true);
                    return;
                }
                controller_.show_status(logic::strings::kVaultSettingsSaved, StatusKind::Success);
                controller_.refresh_vault_status(false);
                EndModal(wxID_OK);
            });
    }

    AppController& controller_;
    wxTextCtrl* autolock_box_{nullptr};
    wxTextCtrl* clip_box_{nullptr};
    wxCheckBox* capture_chk_{nullptr};
    wxStaticText* err_lbl_{nullptr};
    wxButton* save_btn_{nullptr};
};

// ---- AskCredsDialog -------------------------------------------------------------

class AskCredsDialog final : public VaultDialogBase {
  public:
    AskCredsDialog(wxWindow* parent, AppController& controller, std::string_view title,
                   std::string_view prompt, bool require_pw, bool allow_empty)
        : VaultDialogBase(parent, &controller, wx_str(title), wxSize(440, -1), true),
          require_pw_(require_pw), allow_empty_(allow_empty) {
        auto* root = root_sizer();
        root->Add(make_muted_label(this, prompt, 390), 0, wxBOTTOM, 10);
        creds_ = new CredsPanel(this, logic::strings::kLabelMasterPassword, true);
        root->Add(creds_, 0, wxEXPAND | wxBOTTOM, 10);

        err_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        err_lbl_->SetForegroundColour(theme().danger);
        err_lbl_->Hide();
        root->Add(err_lbl_, 0, wxEXPAND | wxBOTTOM, 8);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        btn_row->Add(make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL), 0,
                     wxRIGHT, 8);
        auto* ok_btn = make_primary_button(this, logic::strings::kBtnOk, wxID_OK);
        btn_row->Add(ok_btn, 0);
        root->Add(btn_row, 0, wxEXPAND);

        auto try_ok = [this]() {
            std::string kf_err;
            auto c = creds_->read_creds(&kf_err);
            if (!kf_err.empty()) {
                err_lbl_->SetLabel(wx_str(kf_err));
                err_lbl_->Show();
                finish_layout(true);
                return;
            }
            if (require_pw_ && !allow_empty_ && c.password.empty() && c.key_file.empty()) {
                err_lbl_->SetLabel(wx_str(logic::strings::kCreateEmptyPassword));
                err_lbl_->Show();
                finish_layout(true);
                return;
            }
            result_ = std::move(c);
            EndModal(wxID_OK);
        };
        ok_btn->Bind(wxEVT_BUTTON, [try_ok](wxCommandEvent&) { try_ok(); });
        creds_->set_on_enter(try_ok);
        finish_layout(true);
        creds_->focus_password();
    }

    [[nodiscard]] std::optional<logic::VaultCreds> take_result() { return std::move(result_); }

  protected:
    void wipe_secrets() override {
        if (creds_)
            creds_->clear_secrets();
    }

  private:
    bool require_pw_{true};
    bool allow_empty_{false};
    CredsPanel* creds_{nullptr};
    wxStaticText* err_lbl_{nullptr};
    std::optional<logic::VaultCreds> result_;
};

} // namespace

std::optional<std::string> show_password_generator_dialog(wxWindow* parent,
                                                          AppController& controller,
                                                          bool initial_passphrase) {
    PasswordGeneratorDialog dlg(parent, controller, initial_passphrase);
    if (dlg.ShowModal() == wxID_OK) {
        return dlg.take_value();
    }
    return std::nullopt;
}

std::optional<std::string> show_health_dialog(wxWindow* parent, AppController& controller) {
    HealthDialog dlg(parent, controller);
    if (dlg.ShowModal() == wxID_OK) {
        return dlg.selected_entry_id();
    }
    return std::nullopt;
}

void show_change_master_dialog(wxWindow* parent, AppController& controller) {
    ChangeMasterDialog dlg(parent, controller);
    dlg.ShowModal();
}

void show_vault_settings_dialog(wxWindow* parent, AppController& controller) {
    VaultSettingsDialog dlg(parent, controller);
    dlg.ShowModal();
}

std::optional<logic::VaultCreds>
show_ask_creds_dialog(wxWindow* parent, AppController& controller, std::string_view title,
                      std::string_view prompt, bool require_password, bool allow_empty_password) {
    AskCredsDialog dlg(parent, controller, title, prompt, require_password, allow_empty_password);
    if (dlg.ShowModal() == wxID_OK) {
        return dlg.take_result();
    }
    return std::nullopt;
}

bool show_created_prompt_dialog(wxWindow* parent, AppController& controller) {
    return confirm_dialog(parent, &controller, logic::strings::kCreateDoneTitle,
                          logic::strings::kCreateBackupPrompt, logic::strings::kBtnBackupExportNow,
                          false);
}

} // namespace moonpassword::ui
