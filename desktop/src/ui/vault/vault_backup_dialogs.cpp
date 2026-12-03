#include "moonpassword/ui/vault_views.hpp"

#include <ctime>
#include <vector>

#include <wx/checkbox.h>
#include <wx/checklst.h>
#include <wx/choice.h>
#include <wx/filedlg.h>
#include <wx/listbox.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

namespace {

// ---- RestorePreviewDialog -------------------------------------------------------

class RestorePreviewDialog final : public VaultDialogBase {
  public:
    RestorePreviewDialog(wxWindow* parent, AppController& controller, std::string backup_name,
                         std::optional<logic::VaultCreds> creds, logic::RestorePreview preview)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kRestorePreviewTitle),
                          wxSize(620, 620), true, true),
          controller_(controller), backup_name_(std::move(backup_name)), creds_(std::move(creds)),
          preview_(std::move(preview)) {
        auto* root = root_sizer();
        root->Add(make_section_label(this, logic::strings::kRestoreChooseMode), 0, wxBOTTOM, 4);

        wxArrayString modes;
        modes.Add(wx_str(logic::restore_mode_label(logic::RestoreMode::Entries)));
        modes.Add(wx_str(logic::restore_mode_label(logic::RestoreMode::Merge)));
        modes.Add(wx_str(logic::restore_mode_label(logic::RestoreMode::Replace)));
        mode_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, modes);
        mode_choice_->SetSelection(0);
        root->Add(mode_choice_, 0, wxEXPAND | wxBOTTOM, 6);

        mode_hint_ =
            make_muted_label(this, logic::restore_mode_describe(logic::RestoreMode::Entries), 560);
        root->Add(mode_hint_, 0, wxEXPAND | wxBOTTOM, 8);

        root->Add(
            make_muted_label(this,
                             logic::strings::diff_summary(
                                 static_cast<int>(preview_.only_in_backup.size()),
                                 static_cast<int>(preview_.changed.size()),
                                 static_cast<int>(preview_.only_in_current.size()), preview_.same),
                             560),
            0, wxBOTTOM, 8);

        diff_list_ = new wxCheckListBox(this, wxID_ANY);
        for (const auto& item : preview_.only_in_backup) {
            const int p = diff_list_->Append(
                wx_str("[" + std::string(logic::strings::kDiffOnlyInBackup) + "] " + item.title));
            diff_list_->Check(static_cast<unsigned int>(p), true);
            row_ids_.push_back(item.id);
        }
        for (const auto& item : preview_.changed) {
            const int p = diff_list_->Append(
                wx_str("[" + std::string(logic::strings::kDiffChanged) + "] " + item.title));
            diff_list_->Check(static_cast<unsigned int>(p), false);
            row_ids_.push_back(item.id);
        }
        for (const auto& item : preview_.only_in_current) {
            diff_list_->Append(
                wx_str("[" + std::string(logic::strings::kDiffOnlyInCurrent) + "] " + item.title));
            row_ids_.emplace_back();
        }
        root->Add(diff_list_, 1, wxEXPAND | wxBOTTOM, 12);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        btn_row->Add(make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL), 0,
                     wxRIGHT, 8);
        restore_btn_ = make_primary_button(this, logic::strings::kBtnRestore, wxID_OK);
        btn_row->Add(restore_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        mode_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
            const int sel = mode_choice_->GetSelection();
            const auto m =
                sel == 1 ? logic::RestoreMode::Merge
                         : (sel == 2 ? logic::RestoreMode::Replace : logic::RestoreMode::Entries);
            mode_hint_->SetLabel(wx_str(logic::restore_mode_describe(m)));
            diff_list_->Enable(m == logic::RestoreMode::Entries);
            Layout();
        });
        restore_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_restore(); });
        finish_layout(false);
    }

    [[nodiscard]] bool restored() const noexcept { return restored_; }

  protected:
    void wipe_secrets() override {
        if (creds_)
            creds_->wipe();
    }

  private:
    void on_restore() {
        const int sel = mode_choice_->GetSelection();
        const auto m = sel == 1
                           ? logic::RestoreMode::Merge
                           : (sel == 2 ? logic::RestoreMode::Replace : logic::RestoreMode::Entries);
        std::vector<std::string> ids;
        if (m == logic::RestoreMode::Entries) {
            for (std::size_t i = 0; i < row_ids_.size(); ++i) {
                if (!row_ids_[i].empty() && diff_list_->IsChecked(static_cast<unsigned int>(i))) {
                    ids.push_back(row_ids_[i]);
                }
            }
            if (ids.empty()) {
                controller_.show_status(logic::strings::kRestoreNothingSelected,
                                        StatusKind::Warning);
                return;
            }
        } else if (m == logic::RestoreMode::Replace) {
            auto typed = prompt_text_dialog(
                this, &controller_, logic::strings::kBtnRestore,
                logic::strings::kRestoreReplaceConfirm, "", logic::strings::kBtnRestore,
                [](std::string_view v) -> std::optional<std::string> {
                    if (!logic::restore_replace_confirmed(v))
                        return std::nullopt;
                    return std::string(v);
                },
                logic::strings::kExportCsvNotConfirmed);
            if (!typed)
                return;
        }

        restore_btn_->Enable(false);
        const std::string mode_wire(logic::restore_mode_wire(m));
        controller_.run_async(
            [this, mode_wire, ids = std::move(ids)]() {
                return controller_.vault_api().restore(backup_name_, mode_wire, ids, creds_);
            },
            [this](std::expected<logic::MergeStats, core::CoreError> res) {
                restore_btn_->Enable(true);
                if (!res) {
                    alert_dialog(this, logic::strings::kErrorTitle,
                                 logic::error_for_vault(res.error().code), true);
                    return;
                }
                restored_ = true;
                controller_.show_status(std::string(logic::strings::kRestoreDone) + " · " +
                                            logic::merge_stats_text(*res),
                                        StatusKind::Success);
                EndModal(wxID_OK);
            });
    }

    AppController& controller_;
    std::string backup_name_;
    std::optional<logic::VaultCreds> creds_;
    logic::RestorePreview preview_;
    wxChoice* mode_choice_{nullptr};
    wxStaticText* mode_hint_{nullptr};
    wxCheckListBox* diff_list_{nullptr};
    wxButton* restore_btn_{nullptr};
    std::vector<std::string> row_ids_;
    bool restored_{false};
};

// ---- BackupsDialog --------------------------------------------------------------

class BackupsDialog final : public VaultDialogBase {
  public:
    BackupsDialog(wxWindow* parent, AppController& controller, std::function<void()> on_changed)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kBackupsTitle),
                          wxSize(620, 520), true, true),
          controller_(controller), on_changed_(std::move(on_changed)) {
        auto* root = root_sizer();
        root->Add(make_muted_label(this, logic::strings::kBackupsIntro, 570), 0, wxBOTTOM, 6);
        root->Add(make_muted_label(this, logic::strings::kBackupsRestoreNote, 570), 0, wxBOTTOM,
                  10);

        list_ = new wxListBox(this, wxID_ANY);
        root->Add(list_, 1, wxEXPAND | wxBOTTOM, 10);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        now_btn_ = make_primary_button(this, logic::strings::kBtnBackupNow);
        verify_btn_ = make_secondary_button(this, logic::strings::kBtnBackupVerify);
        preview_btn_ = make_secondary_button(this, logic::strings::kBtnBackupPreview);
        btn_row->Add(now_btn_, 0, wxRIGHT, 6);
        btn_row->Add(verify_btn_, 0, wxRIGHT, 6);
        btn_row->Add(preview_btn_, 0);
        btn_row->AddStretchSpacer();
        btn_row->Add(make_secondary_button(this, logic::strings::kBtnClose, wxID_CANCEL), 0);
        root->Add(btn_row, 0, wxEXPAND);

        now_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { create_backup_now(); });
        verify_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { verify_selected(); });
        preview_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { preview_selected(); });
        list_->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { sync_buttons(); });

        finish_layout(false);
        load_backups();
    }

  private:
    const logic::BackupInfo* selected_backup() const {
        const int sel = list_->GetSelection();
        if (sel < 0 || sel >= static_cast<int>(backups_.size()))
            return nullptr;
        return &backups_[static_cast<std::size_t>(sel)];
    }

    void sync_buttons() {
        const bool has = (selected_backup() != nullptr);
        verify_btn_->Enable(has);
        preview_btn_->Enable(has);
    }

    void load_backups() {
        controller_.run_async(
            [this]() { return controller_.vault_api().backup_list(); },
            [this](std::expected<std::vector<logic::BackupInfo>, core::CoreError> res) {
                list_->Clear();
                backups_.clear();
                if (!res) {
                    list_->Append(wx_str(logic::error_for_vault(res.error().code)));
                    sync_buttons();
                    return;
                }
                backups_ = std::move(*res);
                if (backups_.empty()) {
                    list_->Append(wx_str(logic::strings::kBackupsNone));
                } else {
                    for (const auto& b : backups_) {
                        const std::string line = logic::format_local_datetime(b.time) + "  ·  " +
                                                 logic::backup_reason_label(b.reason) + "  ·  " +
                                                 logic::format_bytes(b.size);
                        list_->Append(wx_str(line));
                    }
                    list_->SetSelection(0);
                }
                sync_buttons();
            });
    }

    void create_backup_now() {
        now_btn_->Enable(false);
        controller_.run_async([this]() { return controller_.vault_api().backup_now(); },
                              [this](std::expected<logic::BackupInfo, core::CoreError> res) {
                                  now_btn_->Enable(true);
                                  if (!res) {
                                      alert_dialog(this, logic::strings::kErrorTitle,
                                                   logic::error_for_vault(res.error().code), true);
                                      return;
                                  }
                                  controller_.show_status(logic::strings::kBackupCreated,
                                                          StatusKind::Success);
                                  load_backups();
                                  if (on_changed_)
                                      on_changed_();
                              });
    }

    void verify_selected() {
        const auto* b = selected_backup();
        if (!b)
            return;
        auto creds = show_ask_creds_dialog(this, controller_, logic::strings::kBackupVerifyTitle,
                                           logic::strings::kBackupVerifyPrompt, true, false);
        if (!creds)
            return;
        const std::string name = b->name;
        controller_.run_async(
            [this, name, creds = std::move(*creds)]() mutable {
                auto r = controller_.vault_api().backup_verify(name, creds);
                creds.wipe();
                return r;
            },
            [this](std::expected<logic::BackupCheck, core::CoreError> res) {
                if (!res) {
                    alert_dialog(this, logic::strings::kErrorTitle,
                                 logic::error_for_vault(res.error().code), true);
                    return;
                }
                alert_dialog(
                    this, logic::strings::kBackupVerifyTitle,
                    logic::strings::backup_verified(res->entries, res->groups, res->in_trash,
                                                    logic::format_local_datetime(res->modified_at)),
                    false);
            });
    }

    void preview_selected() {
        const auto* b = selected_backup();
        if (!b)
            return;
        auto opt_creds = show_ask_creds_dialog(this, controller_, logic::strings::kBtnBackupPreview,
                                               logic::strings::kBackupPreviewPrompt, false, true);
        if (!opt_creds)
            return;

        std::optional<logic::VaultCreds> sent_creds;
        if (!opt_creds->password.empty() || !opt_creds->key_file.empty()) {
            sent_creds = std::move(*opt_creds);
        }
        const std::string name = b->name;
        auto work_creds = sent_creds;
        controller_.run_async(
            [this, name, work_creds = std::move(work_creds)]() {
                return controller_.vault_api().restore_preview(name, work_creds);
            },
            [this, name, sent_creds = std::move(sent_creds)](
                std::expected<logic::RestorePreview, core::CoreError> res) mutable {
                if (!res) {
                    if (sent_creds)
                        sent_creds->wipe();
                    alert_dialog(this, logic::strings::kErrorTitle,
                                 logic::error_for_vault(res.error().code), true);
                    return;
                }
                RestorePreviewDialog prev_dlg(this, controller_, name, std::move(sent_creds),
                                              std::move(*res));
                if (prev_dlg.ShowModal() == wxID_OK && prev_dlg.restored()) {
                    controller_.refresh_vault_status(true);
                    load_backups();
                    if (on_changed_)
                        on_changed_();
                }
            });
    }

    AppController& controller_;
    std::function<void()> on_changed_;
    wxListBox* list_{nullptr};
    wxButton* now_btn_{nullptr};
    wxButton* verify_btn_{nullptr};
    wxButton* preview_btn_{nullptr};
    std::vector<logic::BackupInfo> backups_;
};

// ---- ImportDialog ---------------------------------------------------------------

class ImportDialog final : public VaultDialogBase {
  public:
    ImportDialog(wxWindow* parent, AppController& controller, std::function<void()> on_changed)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kImportTitle),
                          wxSize(480, -1), true),
          controller_(controller), on_changed_(std::move(on_changed)) {
        auto* root = root_sizer();

        wxArrayString kinds;
        kinds.Add(wx_str(logic::strings::kImportKdbx));
        kinds.Add(wx_str(logic::strings::kImportCsv));
        kind_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, kinds);
        kind_choice_->SetSelection(0);
        root->Add(kind_choice_, 0, wxEXPAND | wxBOTTOM, 10);

        auto* file_row = new wxBoxSizer(wxHORIZONTAL);
        auto* pick_btn = make_secondary_button(this, logic::strings::kImportChooseFile);
        file_lbl_ = make_muted_label(this, logic::strings::kImportNoFile);
        file_row->Add(pick_btn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        file_row->Add(file_lbl_, 1, wxALIGN_CENTER_VERTICAL);
        root->Add(file_row, 0, wxEXPAND | wxBOTTOM, 10);

        creds_ = new CredsPanel(this, logic::strings::kImportKdbxPassword, true);
        root->Add(creds_, 0, wxEXPAND | wxBOTTOM, 10);

        csv_note_ = make_muted_label(this, logic::strings::kImportCsvNote, 430);
        csv_note_->Hide();
        root->Add(csv_note_, 0, wxEXPAND | wxBOTTOM, 10);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        btn_row->Add(make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL), 0,
                     wxRIGHT, 8);
        import_btn_ = make_primary_button(this, logic::strings::kBtnImportNow, wxID_OK);
        import_btn_->Enable(false);
        btn_row->Add(import_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        kind_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
            const bool is_csv = (kind_choice_->GetSelection() == 1);
            creds_->Show(!is_csv);
            csv_note_->Show(is_csv);
            finish_layout(true);
        });
        pick_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            const bool is_csv = (kind_choice_->GetSelection() == 1);
            wxFileDialog fd(
                this, wx_str(logic::strings::kImportChooseFile), wxEmptyString, wxEmptyString,
                is_csv ? "CSV (*.csv)|*.csv|All (*.*)|*.*" : "KDBX (*.kdbx)|*.kdbx|All (*.*)|*.*",
                wxFD_OPEN | wxFD_FILE_MUST_EXIST);
            if (fd.ShowModal() != wxID_OK)
                return;
            file_path_ = utf8_str(fd.GetPath());
            file_lbl_->SetLabel(wx_str(file_path_));
            import_btn_->Enable(true);
            finish_layout(true);
        });
        import_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_import(); });
        finish_layout(true);
    }

  protected:
    void wipe_secrets() override {
        if (creds_)
            creds_->clear_secrets();
    }

  private:
    void on_import() {
        if (file_path_.empty())
            return;
        const bool is_csv = (kind_choice_->GetSelection() == 1);
        import_btn_->Enable(false);

        if (is_csv) {
            controller_.run_async(
                [this]() { return controller_.vault_api().import_csv(file_path_); },
                [this](std::expected<std::pair<int, int>, core::CoreError> res) {
                    import_btn_->Enable(true);
                    if (!res) {
                        alert_dialog(this, logic::strings::kErrorTitle,
                                     logic::error_for_vault(res.error().code), true);
                        return;
                    }
                    controller_.show_status(logic::strings::imported_csv(res->first, res->second),
                                            StatusKind::Success);
                    controller_.refresh_vault_status(true);
                    if (on_changed_)
                        on_changed_();
                    EndModal(wxID_OK);
                });
            return;
        }

        std::string kf_err;
        auto creds = creds_->read_creds(&kf_err);
        if (!kf_err.empty()) {
            import_btn_->Enable(true);
            alert_dialog(this, logic::strings::kErrorTitle, kf_err, true);
            return;
        }
        controller_.run_async(
            [this, creds = std::move(creds)]() mutable {
                auto r = controller_.vault_api().import_file(file_path_, creds);
                creds.wipe();
                return r;
            },
            [this](std::expected<logic::MergeStats, core::CoreError> res) {
                import_btn_->Enable(true);
                if (!res) {
                    alert_dialog(this, logic::strings::kErrorTitle,
                                 logic::error_for_vault(res.error().code), true);
                    return;
                }
                controller_.show_status(std::string(logic::strings::kImportedKdbx) + " · " +
                                            logic::merge_stats_text(*res),
                                        StatusKind::Success);
                controller_.refresh_vault_status(true);
                if (on_changed_)
                    on_changed_();
                EndModal(wxID_OK);
            });
    }

    AppController& controller_;
    std::function<void()> on_changed_;
    wxChoice* kind_choice_{nullptr};
    wxStaticText* file_lbl_{nullptr};
    CredsPanel* creds_{nullptr};
    wxStaticText* csv_note_{nullptr};
    wxButton* import_btn_{nullptr};
    std::string file_path_;
};

// ---- ExportDialog ---------------------------------------------------------------

class ExportDialog final : public VaultDialogBase {
  public:
    ExportDialog(wxWindow* parent, AppController& controller)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kExportTitle),
                          wxSize(500, -1), true),
          controller_(controller) {
        auto* root = root_sizer();

        wxArrayString kinds;
        kinds.Add(wx_str(logic::strings::kExportKdbx));
        kinds.Add(wx_str(logic::strings::kExportCsv));
        kind_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, kinds);
        kind_choice_->SetSelection(0);
        root->Add(kind_choice_, 0, wxEXPAND | wxBOTTOM, 10);

        master_creds_ = new CredsPanel(this, logic::strings::kExportMasterPrompt, true);
        root->Add(master_creds_, 0, wxEXPAND | wxBOTTOM, 10);

        kdbx_panel_ = new wxPanel(this, wxID_ANY);
        auto* kcol = new wxBoxSizer(wxVERTICAL);
        kcol->Add(make_muted_label(kdbx_panel_, logic::strings::kExportFilePasswordNote, 440), 0,
                  wxBOTTOM, 6);
        file_creds_ = new CredsPanel(kdbx_panel_, logic::strings::kExportFilePassword, true);
        kcol->Add(file_creds_, 0, wxEXPAND | wxBOTTOM, 8);
        kcol->Add(make_section_label(kdbx_panel_, logic::strings::kLabelConfirmPassword), 0,
                  wxBOTTOM, 4);
        confirm_box_ = new wxTextCtrl(kdbx_panel_, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                      wxDefaultSize, wxTE_PASSWORD);
        kcol->Add(confirm_box_, 0, wxEXPAND);
        kdbx_panel_->SetSizer(kcol);
        root->Add(kdbx_panel_, 0, wxEXPAND | wxBOTTOM, 10);

        csv_warn_ = make_muted_label(this, logic::strings::kExportCsvWarning, 440);
        csv_warn_->SetForegroundColour(theme().danger);
        csv_warn_->Hide();
        root->Add(csv_warn_, 0, wxEXPAND | wxBOTTOM, 10);

        err_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        err_lbl_->SetForegroundColour(theme().danger);
        err_lbl_->Hide();
        root->Add(err_lbl_, 0, wxEXPAND | wxBOTTOM, 8);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        btn_row->Add(make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL), 0,
                     wxRIGHT, 8);
        export_btn_ = make_primary_button(this, logic::strings::kBtnExportNow, wxID_OK);
        btn_row->Add(export_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        kind_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
            const bool is_csv = (kind_choice_->GetSelection() == 1);
            kdbx_panel_->Show(!is_csv);
            csv_warn_->Show(is_csv);
            finish_layout(true);
        });
        export_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_export(); });
        finish_layout(true);
    }

  protected:
    void wipe_secrets() override {
        if (master_creds_)
            master_creds_->clear_secrets();
        if (file_creds_)
            file_creds_->clear_secrets();
        if (confirm_box_)
            confirm_box_->ChangeValue(wxEmptyString);
    }

  private:
    void on_export() {
        err_lbl_->Hide();
        std::string err_m;
        auto master = master_creds_->read_creds(&err_m);
        if (!err_m.empty()) {
            err_lbl_->SetLabel(wx_str(err_m));
            err_lbl_->Show();
            finish_layout(true);
            return;
        }

        const bool is_csv = (kind_choice_->GetSelection() == 1);
        const auto now_s = static_cast<std::int64_t>(std::time(nullptr));

        if (is_csv) {
            if (auto e = logic::forms::check_export_csv(master.password)) {
                master.wipe();
                err_lbl_->SetLabel(wx_str(*e));
                err_lbl_->Show();
                finish_layout(true);
                return;
            }
            auto typed = prompt_text_dialog(
                this, &controller_, logic::strings::kExportCsvWarningTitle,
                logic::strings::kExportCsvConfirmPrompt, "", logic::strings::kBtnExportNow,
                [](std::string_view v) -> std::optional<std::string> {
                    if (!logic::forms::csv_confirmed(v))
                        return std::nullopt;
                    return std::string(v);
                },
                logic::strings::kExportCsvNotConfirmed);
            if (!typed) {
                master.wipe();
                return;
            }

            const std::string suggested = logic::forms::default_export_name("csv", now_s);
            wxFileDialog fd(this, wx_str(logic::strings::kExportTitle), wxEmptyString,
                            wx_str(suggested), "CSV (*.csv)|*.csv",
                            wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
            if (fd.ShowModal() != wxID_OK) {
                master.wipe();
                return;
            }
            const std::string out_path = utf8_str(fd.GetPath());
            export_btn_->Enable(false);
            controller_.run_async(
                [this, out_path, master = std::move(master)]() mutable {
                    auto r = controller_.vault_api().export_csv(out_path, master);
                    master.wipe();
                    return r;
                },
                [this, out_path](std::expected<void, core::CoreError> res) {
                    export_btn_->Enable(true);
                    if (!res) {
                        alert_dialog(this, logic::strings::kErrorTitle,
                                     logic::error_for_vault(res.error().code), true);
                        return;
                    }
                    controller_.show_status(logic::strings::export_done_at(out_path),
                                            StatusKind::Success);
                    EndModal(wxID_OK);
                });
            return;
        }

        std::string err_f;
        auto fcreds = file_creds_->read_creds(&err_f);
        std::string confirm = utf8_str(confirm_box_->GetValue());
        std::optional<std::string> val_err;
        if (!err_f.empty()) {
            val_err = err_f;
        } else {
            val_err = logic::forms::check_export_kdbx(master.password, fcreds.password, confirm);
        }
        logic::secure_zero_string(confirm);
        if (val_err) {
            master.wipe();
            fcreds.wipe();
            err_lbl_->SetLabel(wx_str(*val_err));
            err_lbl_->Show();
            finish_layout(true);
            return;
        }

        const std::string suggested = logic::forms::default_export_name("kdbx", now_s);
        wxFileDialog fd(this, wx_str(logic::strings::kExportTitle), wxEmptyString,
                        wx_str(suggested), "KDBX (*.kdbx)|*.kdbx",
                        wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (fd.ShowModal() != wxID_OK) {
            master.wipe();
            fcreds.wipe();
            return;
        }
        const std::string out_path = utf8_str(fd.GetPath());
        export_btn_->Enable(false);
        controller_.run_async(
            [this, out_path, master = std::move(master), fcreds = std::move(fcreds)]() mutable {
                auto r = controller_.vault_api().export_file(out_path, master, fcreds);
                master.wipe();
                fcreds.wipe();
                return r;
            },
            [this, out_path](std::expected<void, core::CoreError> res) {
                export_btn_->Enable(true);
                if (!res) {
                    alert_dialog(this, logic::strings::kErrorTitle,
                                 logic::error_for_vault(res.error().code), true);
                    return;
                }
                controller_.show_status(logic::strings::export_done_at(out_path),
                                        StatusKind::Success);
                EndModal(wxID_OK);
            });
    }

    AppController& controller_;
    wxChoice* kind_choice_{nullptr};
    CredsPanel* master_creds_{nullptr};
    wxPanel* kdbx_panel_{nullptr};
    CredsPanel* file_creds_{nullptr};
    wxTextCtrl* confirm_box_{nullptr};
    wxStaticText* csv_warn_{nullptr};
    wxStaticText* err_lbl_{nullptr};
    wxButton* export_btn_{nullptr};
};

} // namespace

void show_backups_dialog(wxWindow* parent, AppController& controller,
                         std::function<void()> on_changed) {
    BackupsDialog dlg(parent, controller, std::move(on_changed));
    dlg.ShowModal();
}

void show_import_dialog(wxWindow* parent, AppController& controller,
                        std::function<void()> on_changed) {
    ImportDialog dlg(parent, controller, std::move(on_changed));
    dlg.ShowModal();
}

void show_export_dialog(wxWindow* parent, AppController& controller) {
    ExportDialog dlg(parent, controller);
    dlg.ShowModal();
}

} // namespace moonpassword::ui
