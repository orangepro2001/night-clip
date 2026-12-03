#include "moonpassword/ui/ssh_views.hpp"

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include <wx/checkbox.h>
#include <wx/checklst.h>
#include <wx/choice.h>
#include <wx/filedlg.h>
#include <wx/listbox.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/ssh_logic.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

namespace {

// ---- SshHostsDialog -------------------------------------------------------------

class SshHostsDialog final : public VaultDialogBase {
  public:
    SshHostsDialog(wxWindow* parent, AppController& controller, logic::SshKeyInfo key)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kSshHostsPromptTitle),
                          wxSize(580, 620), true, true),
          controller_(controller), key_(std::move(key)) {
        auto* root = root_sizer();
        root->Add(make_title_label(this, key_.title), 0, wxBOTTOM, 4);
        root->Add(make_muted_label(this, logic::strings::kSshHostsHint, 530), 0, wxBOTTOM, 10);

        suggest_row_ = new wxBoxSizer(wxHORIZONTAL);
        suggest_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        suggest_btn_ = make_secondary_button(this, logic::strings::kSshHostsUseSuggested);
        suggest_row_->Add(suggest_lbl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        suggest_row_->Add(suggest_btn_, 0, wxALIGN_CENTER_VERTICAL);
        root->Add(suggest_row_, 0, wxEXPAND | wxBOTTOM, 8);
        suggest_lbl_->Hide();
        suggest_btn_->Hide();

        auto* cfg_hdr = new wxBoxSizer(wxHORIZONTAL);
        cfg_hdr->Add(make_section_label(this, logic::strings::kSshHostsConfigHeading), 1,
                     wxALIGN_CENTER_VERTICAL);
        auto* pick_cfg_btn = make_secondary_button(this, logic::strings::kSshHostsConfigChoose);
        cfg_hdr->Add(pick_cfg_btn, 0);
        root->Add(cfg_hdr, 0, wxEXPAND | wxBOTTOM, 4);

        cfg_status_ = make_muted_label(this, logic::strings::kSshHostsConfigLoading, 530);
        root->Add(cfg_status_, 0, wxEXPAND | wxBOTTOM, 4);

        cfg_filter_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString);
        cfg_filter_->SetHint(wx_str(logic::strings::kSshHostsConfigFilter));
        root->Add(cfg_filter_, 0, wxEXPAND | wxBOTTOM, 4);

        cfg_list_ = new wxCheckListBox(this, wxID_ANY, wxDefaultPosition, wxSize(-1, 140));
        root->Add(cfg_list_, 0, wxEXPAND | wxBOTTOM, 10);

        root->Add(make_section_label(this, logic::strings::kSshHostsPromptLabel), 0, wxBOTTOM, 4);
        root->Add(make_muted_label(this, logic::strings::kSshHostsManualHint, 530), 0, wxBOTTOM, 4);

        std::string manual_init;
        for (const auto& h : key_.hosts) {
            if (h.starts_with(logic::ssh_hosts::kExactPrefix)) {
                selected_exact_.insert(h);
            } else {
                if (!manual_init.empty())
                    manual_init += '\n';
                manual_init += h;
            }
        }
        manual_box_ = new wxTextCtrl(this, wxID_ANY, wx_str(manual_init), wxDefaultPosition,
                                     wxSize(-1, 100), wxTE_MULTILINE);
        manual_box_->SetFont(ThemeManager::instance().mono_font());
        root->Add(manual_box_, 1, wxEXPAND | wxBOTTOM, 8);

        err_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        err_lbl_->SetForegroundColour(theme().danger);
        err_lbl_->Hide();
        root->Add(err_lbl_, 0, wxEXPAND | wxBOTTOM, 8);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        auto* cancel_btn = make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL);
        save_btn_ = make_primary_button(this, logic::strings::kBtnSave, wxID_OK);
        btn_row->Add(cancel_btn, 0, wxRIGHT, 8);
        btn_row->Add(save_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        suggest_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            std::string existing = utf8_str(manual_box_->GetValue());
            for (const auto& s : suggested_) {
                if (!existing.empty() && existing.back() != '\n')
                    existing.push_back('\n');
                existing += s;
            }
            manual_box_->SetValue(wx_str(existing));
        });
        pick_cfg_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            wxFileDialog fd(this, wx_str(logic::strings::kSshHostsConfigChoose), wxEmptyString,
                            wxEmptyString, "*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
            if (fd.ShowModal() == wxID_OK) {
                load_targets(utf8_str(fd.GetPath()));
            }
        });
        cfg_filter_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { rebuild_target_list(); });
        cfg_list_->Bind(wxEVT_CHECKLISTBOX, [this](wxCommandEvent& ev) {
            const int idx = ev.GetInt();
            if (idx < 0 || idx >= static_cast<int>(filtered_indices_.size()))
                return;
            const auto& t = targets_[filtered_indices_[static_cast<std::size_t>(idx)]];
            const std::string bind = t.binding();
            if (bind.empty()) {
                cfg_list_->Check(static_cast<unsigned int>(idx), false);
                return;
            }
            if (cfg_list_->IsChecked(static_cast<unsigned int>(idx))) {
                selected_exact_.insert(bind);
            } else {
                selected_exact_.erase(bind);
            }
        });
        save_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_save(); });

        finish_layout(false);
        load_suggestions();
        load_targets({});
    }

    [[nodiscard]] bool saved() const noexcept { return saved_; }

  private:
    void load_suggestions() {
        controller_.run_async(
            [this]() { return controller_.ssh_api().recent(30); },
            [this](std::expected<std::vector<core::SshUse>, core::CoreError> res) {
                if (!res)
                    return;
                suggested_ = logic::ssh_hosts::suggestions(*res, key_.fingerprint);
                if (!suggested_.empty()) {
                    suggest_lbl_->SetLabel(wx_str(logic::strings::ssh_hosts_suggest(suggested_)));
                    suggest_lbl_->Show();
                    suggest_btn_->Show();
                    Layout();
                }
            });
    }

    void load_targets(const std::string& path) {
        cfg_status_->SetLabel(wx_str(logic::strings::kSshHostsConfigLoading));
        controller_.run_async(
            [this, path]() { return controller_.ssh_api().config_targets(path); },
            [this](std::expected<logic::SshConfigTargets, core::CoreError> res) {
                if (!res) {
                    cfg_status_->SetLabel(wx_str(logic::strings::kSshHostsConfigEmpty));
                    return;
                }
                targets_ = std::move(res->targets);
                if (targets_.empty()) {
                    cfg_status_->SetLabel(wx_str(logic::strings::kSshHostsConfigEmpty));
                } else {
                    cfg_status_->SetLabel(wx_str(logic::strings::kSshHostsConfigHint));
                }
                rebuild_target_list();
            });
    }

    void rebuild_target_list() {
        const std::string q = logic::normalize_search_text(utf8_str(cfg_filter_->GetValue()));
        cfg_list_->Clear();
        filtered_indices_.clear();
        for (std::size_t i = 0; i < targets_.size(); ++i) {
            const auto& t = targets_[i];
            std::string row_txt = t.alias;
            if (!t.host_name.empty()) {
                row_txt +=
                    " (" + t.host_name + (t.port > 0 ? ":" + std::to_string(t.port) : "") + ")";
            }
            const std::string bind = t.binding();
            if (bind.empty()) {
                row_txt += " — " + std::string(logic::strings::kSshHostsConfigUnknown);
            }
            if (!q.empty()) {
                const std::string hay = logic::normalize_search_text(row_txt);
                if (hay.find(q) == std::string::npos)
                    continue;
            }
            const int pos = cfg_list_->Append(wx_str(row_txt));
            filtered_indices_.push_back(i);
            if (!bind.empty() && selected_exact_.contains(bind)) {
                cfg_list_->Check(static_cast<unsigned int>(pos), true);
            }
        }
    }

    void on_save() {
        std::vector<std::string> manual =
            logic::ssh_hosts::parse(utf8_str(manual_box_->GetValue()));
        std::vector<std::string> combined = manual;
        for (const auto& s : selected_exact_) {
            if (std::find(combined.begin(), combined.end(), s) == combined.end()) {
                combined.push_back(s);
            }
        }
        if (combined.size() > static_cast<std::size_t>(logic::ssh_hosts::kMaxHosts) ||
            logic::ssh_hosts::first_invalid(combined)) {
            err_lbl_->SetLabel(wx_str(logic::strings::kSshHostsInvalidAny));
            err_lbl_->Show();
            Layout();
            return;
        }
        save_btn_->Enable(false);
        controller_.run_async(
            [this, combined]() { return controller_.ssh_api().set_hosts(key_.entry_id, combined); },
            [this](std::expected<std::vector<std::string>, core::CoreError> res) {
                save_btn_->Enable(true);
                if (!res) {
                    err_lbl_->SetLabel(wx_str(logic::error_for_ssh(res.error().code)));
                    err_lbl_->Show();
                    Layout();
                    return;
                }
                saved_ = true;
                controller_.show_status(logic::strings::kSshHostsSaved, StatusKind::Success);
                EndModal(wxID_OK);
            });
    }

    AppController& controller_;
    logic::SshKeyInfo key_;
    std::vector<std::string> suggested_;
    std::vector<logic::SshConfigTarget> targets_;
    std::vector<std::size_t> filtered_indices_;
    std::set<std::string> selected_exact_;

    wxBoxSizer* suggest_row_{nullptr};
    wxStaticText* suggest_lbl_{nullptr};
    wxButton* suggest_btn_{nullptr};
    wxStaticText* cfg_status_{nullptr};
    wxTextCtrl* cfg_filter_{nullptr};
    wxCheckListBox* cfg_list_{nullptr};
    wxTextCtrl* manual_box_{nullptr};
    wxStaticText* err_lbl_{nullptr};
    wxButton* save_btn_{nullptr};
    bool saved_{false};
};

// ---- SshImportDialog ------------------------------------------------------------

class SshImportDialog final : public VaultDialogBase {
  public:
    struct Item {
        core::SshSource src;
        std::string display_name;
        std::string title;
        std::string passphrase;
        logic::SshInspect inspect;
    };

    SshImportDialog(wxWindow* parent, AppController& controller, std::string group_id)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kSshImportTitle),
                          wxSize(600, 620), true, true),
          controller_(controller), group_id_(std::move(group_id)) {
        auto* root = root_sizer();
        root->Add(make_muted_label(this, logic::strings::kSshImportIntro, 540), 0, wxBOTTOM, 10);

        auto* top_row = new wxBoxSizer(wxHORIZONTAL);
        auto* pick_btn = make_secondary_button(this, logic::strings::kSshImportChooseFiles);
        top_row->Add(pick_btn, 0, wxRIGHT, 8);
        root->Add(top_row, 0, wxBOTTOM, 8);

        root->Add(make_section_label(this, logic::strings::kSshImportPasteLabel), 0, wxBOTTOM, 4);
        paste_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                    wxSize(-1, 88), wxTE_MULTILINE);
        paste_box_->SetHint(wx_str(logic::strings::kSshImportPastePlaceholder));
        paste_box_->SetFont(ThemeManager::instance().mono_font());
        root->Add(paste_box_, 0, wxEXPAND | wxBOTTOM, 4);

        auto* paste_add_btn = make_secondary_button(this, logic::strings::kSshImportPasteAdd);
        root->Add(paste_add_btn, 0, wxBOTTOM, 10);

        list_ = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxSize(-1, 130));
        root->Add(list_, 1, wxEXPAND | wxBOTTOM, 8);

        detail_lbl_ = make_muted_label(this, logic::strings::kSshImportEmpty, 540);
        root->Add(detail_lbl_, 0, wxEXPAND | wxBOTTOM, 8);

        auto* title_row = new wxBoxSizer(wxHORIZONTAL);
        title_row->Add(make_section_label(this, logic::strings::kLabelTitle), 0,
                       wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        title_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString);
        title_row->Add(title_box_, 1, wxEXPAND);
        root->Add(title_row, 0, wxEXPAND | wxBOTTOM, 8);

        auto* pass_row = new wxBoxSizer(wxHORIZONTAL);
        pass_lbl_ = make_section_label(this, logic::strings::kSshImportPassphrase);
        pass_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                   wxTE_PASSWORD | wxTE_PROCESS_ENTER);
        unlock_btn_ = make_secondary_button(this, logic::strings::kSshImportUnlock);
        pass_row->Add(pass_lbl_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        pass_row->Add(pass_box_, 1, wxEXPAND | wxRIGHT, 8);
        pass_row->Add(unlock_btn_, 0);
        pass_row->Show(false);
        pass_sizer_ = pass_row;
        root->Add(pass_row, 0, wxEXPAND | wxBOTTOM, 8);

        agent_check_ =
            new wxCheckBox(this, wxID_ANY, wx_str(logic::strings::kSshImportAgentToggle));
        agent_check_->SetValue(true);
        root->Add(agent_check_, 0, wxBOTTOM, 12);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        auto* cancel_btn = make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL);
        import_btn_ = make_primary_button(this, logic::strings::ssh_import_button(0), wxID_OK);
        import_btn_->Enable(false);
        btn_row->Add(cancel_btn, 0, wxRIGHT, 8);
        btn_row->Add(import_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        pick_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { pick_files(); });
        paste_add_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { add_pasted(); });
        list_->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { sync_selection(); });
        title_box_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
            const int sel = list_->GetSelection();
            if (sel >= 0 && sel < static_cast<int>(items_.size())) {
                items_[static_cast<std::size_t>(sel)].title = utf8_str(title_box_->GetValue());
            }
        });
        auto do_unlock = [this]() { unlock_selected(); };
        unlock_btn_->Bind(wxEVT_BUTTON, [do_unlock](wxCommandEvent&) { do_unlock(); });
        pass_box_->Bind(wxEVT_TEXT_ENTER, [do_unlock](wxCommandEvent&) { do_unlock(); });
        import_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { do_import(); });

        finish_layout(false);
    }

    [[nodiscard]] bool imported() const noexcept { return imported_ > 0; }

  protected:
    void wipe_secrets() override {
        if (paste_box_)
            paste_box_->ChangeValue(wxEmptyString);
        if (pass_box_)
            pass_box_->ChangeValue(wxEmptyString);
        for (auto& item : items_) {
            logic::secure_zero_string(item.passphrase);
            logic::secure_zero_string(item.src.data_b64);
        }
    }

  private:
    void pick_files() {
        wxFileDialog fd(this, wx_str(logic::strings::kSshImportChooseFiles), wxEmptyString,
                        wxEmptyString, "*", wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);
        if (fd.ShowModal() != wxID_OK)
            return;
        wxArrayString paths;
        fd.GetPaths(paths);
        for (const auto& p : paths) {
            std::string path_u8 = utf8_str(p);
            Item it;
            it.src = core::SshSource::from_file(path_u8);
            it.display_name = std::filesystem::path(path_u8).filename().string();
            it.title = std::filesystem::path(path_u8).stem().string();
            inspect_and_add(std::move(it));
        }
    }

    void add_pasted() {
        const std::string text = utf8_str(paste_box_->GetValue());
        if (text.empty())
            return;
        paste_box_->ChangeValue(wxEmptyString);
        Item it;
        it.src = core::SshSource::from_pasted(text);
        it.display_name = std::string(logic::strings::kSshImportPasted);
        it.title = std::string(logic::strings::kSshImportPasted);
        inspect_and_add(std::move(it));
    }

    void inspect_and_add(Item it) {
        auto src = it.src;
        auto pass = it.passphrase;
        controller_.run_async(
            [this, src = std::move(src), pass = std::move(pass)]() {
                return controller_.ssh_api().inspect(src, pass);
            },
            [this,
             it = std::move(it)](std::expected<logic::SshInspect, core::CoreError> res) mutable {
                if (!res) {
                    controller_.show_status(
                        logic::error_for_ssh(res.error().code, res.error().message),
                        StatusKind::Error);
                    return;
                }
                it.inspect = std::move(*res);
                if (!it.inspect.comment.empty() && it.title == logic::strings::kSshImportPasted) {
                    it.title = it.inspect.comment;
                }
                items_.push_back(std::move(it));
                rebuild_list(static_cast<int>(items_.size()) - 1);
            });
    }

    void unlock_selected() {
        const int sel = list_->GetSelection();
        if (sel < 0 || sel >= static_cast<int>(items_.size()))
            return;
        const std::string pass = utf8_str(pass_box_->GetValue());
        pass_box_->ChangeValue(wxEmptyString);
        const auto idx = static_cast<std::size_t>(sel);
        items_[idx].passphrase = pass;
        controller_.run_async([this, src = items_[idx].src,
                               pass]() { return controller_.ssh_api().inspect(src, pass); },
                              [this, idx](std::expected<logic::SshInspect, core::CoreError> res) {
                                  if (!res) {
                                      controller_.show_status(
                                          logic::error_for_ssh(res.error().code),
                                          StatusKind::Error);
                                      return;
                                  }
                                  items_[idx].inspect = std::move(*res);
                                  rebuild_list(static_cast<int>(idx));
                              });
    }

    static bool is_ready(const Item& it) {
        return !it.inspect.needs_passphrase && !it.inspect.wrong_passphrase &&
               it.inspect.in_vault.empty() && !it.inspect.fingerprint.empty();
    }

    void rebuild_list(int select_idx) {
        list_->Clear();
        int ready_count = 0;
        for (const auto& it : items_) {
            std::string state;
            if (!it.inspect.in_vault.empty()) {
                state = std::string(logic::strings::kSshImportInVault);
            } else if (it.inspect.wrong_passphrase) {
                state = std::string(logic::strings::kSshImportWrongPass);
            } else if (it.inspect.needs_passphrase) {
                state = std::string(logic::strings::kSshImportNeedsPass);
            } else {
                state = std::string(logic::strings::kSshImportReady);
                ++ready_count;
            }
            list_->Append(wx_str(it.display_name + "  [" + state + "]"));
        }
        if (select_idx >= 0 && select_idx < static_cast<int>(items_.size())) {
            list_->SetSelection(select_idx);
        }
        import_btn_->SetLabel(wx_str(logic::strings::ssh_import_button(ready_count)));
        import_btn_->Enable(ready_count > 0);
        sync_selection();
    }

    void sync_selection() {
        const int sel = list_->GetSelection();
        if (sel < 0 || sel >= static_cast<int>(items_.size())) {
            detail_lbl_->SetLabel(wx_str(logic::strings::kSshImportEmpty));
            pass_sizer_->Show(false);
            Layout();
            return;
        }
        const auto& it = items_[static_cast<std::size_t>(sel)];
        title_box_->ChangeValue(wx_str(it.title));
        std::string info = logic::strings::ssh_format_name(it.inspect.format);
        if (!it.inspect.type_text().empty())
            info += " · " + it.inspect.type_text();
        if (!it.inspect.fingerprint.empty()) {
            info += " · " + logic::ssh_text::short_fingerprint(it.inspect.fingerprint);
        }
        detail_lbl_->SetLabel(wx_str(info));
        pass_sizer_->Show(it.inspect.needs_passphrase || it.inspect.wrong_passphrase);
        Layout();
    }

    void do_import() {
        std::vector<Item> to_import;
        for (const auto& it : items_) {
            if (is_ready(it))
                to_import.push_back(it);
        }
        if (to_import.empty())
            return;
        import_btn_->Enable(false);
        const bool agent = agent_check_->GetValue();
        controller_.run_async(
            [this, to_import = std::move(to_import), agent]() {
                int ok = 0;
                std::string err;
                for (const auto& it : to_import) {
                    const std::string t = it.title.empty() ? it.display_name : it.title;
                    auto r = controller_.ssh_api().import_key(it.src, it.passphrase, t, group_id_,
                                                              agent);
                    if (r) {
                        ++ok;
                    } else if (err.empty()) {
                        err = logic::error_for_ssh(r.error().code, r.error().message,
                                                   r.error().code == "SSH_WRONG_PASSPHRASE");
                    }
                }
                return std::pair{ok, err};
            },
            [this](const std::pair<int, std::string>& res) {
                imported_ = res.first;
                if (res.first > 0) {
                    controller_.show_status(logic::strings::ssh_imported_toast(res.first),
                                            StatusKind::Success);
                    controller_.refresh_vault_status(true);
                    controller_.refresh_ssh_status();
                }
                if (!res.second.empty()) {
                    alert_dialog(this, logic::strings::kErrorTitle, res.second, true);
                }
                if (res.first > 0 && res.second.empty()) {
                    EndModal(wxID_OK);
                } else {
                    import_btn_->Enable(true);
                }
            });
    }

    AppController& controller_;
    std::string group_id_;
    std::vector<Item> items_;
    wxTextCtrl* paste_box_{nullptr};
    wxListBox* list_{nullptr};
    wxStaticText* detail_lbl_{nullptr};
    wxTextCtrl* title_box_{nullptr};
    wxBoxSizer* pass_sizer_{nullptr};
    wxStaticText* pass_lbl_{nullptr};
    wxTextCtrl* pass_box_{nullptr};
    wxButton* unlock_btn_{nullptr};
    wxCheckBox* agent_check_{nullptr};
    wxButton* import_btn_{nullptr};
    int imported_{0};
};

// ---- SshGenerateDialog ----------------------------------------------------------

class SshGenerateDialog final : public VaultDialogBase {
  public:
    SshGenerateDialog(wxWindow* parent, AppController& controller, std::string group_id)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kSshGenerateTitle),
                          wxSize(500, -1), true),
          controller_(controller), group_id_(std::move(group_id)) {
        auto* root = root_sizer();
        root->Add(make_muted_label(this, logic::strings::kSshGenerateIntro, 450), 0, wxBOTTOM, 12);

        root->Add(make_section_label(this, logic::strings::kSshGenerateType), 0, wxBOTTOM, 4);
        wxArrayString types;
        types.Add(wx_str("Ed25519 — " + std::string(logic::strings::kSshTypeEd25519Hint)));
        types.Add(wx_str("ECDSA (P-256) — " + std::string(logic::strings::kSshTypeEcdsaHint)));
        types.Add(wx_str("RSA (4096) — " + std::string(logic::strings::kSshTypeRsaHint)));
        type_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, types);
        type_choice_->SetSelection(0);
        root->Add(type_choice_, 0, wxEXPAND | wxBOTTOM, 10);

        root->Add(make_section_label(this, logic::strings::kSshGenerateTitleLabel), 0, wxBOTTOM, 4);
        title_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString);
        title_box_->SetHint(wx_str(logic::strings::kSshGenerateTitlePlaceholder));
        root->Add(title_box_, 0, wxEXPAND | wxBOTTOM, 10);

        root->Add(make_section_label(this, logic::strings::kSshGenerateComment), 0, wxBOTTOM, 4);
        comment_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString);
        root->Add(comment_box_, 0, wxEXPAND | wxBOTTOM, 10);

        agent_check_ =
            new wxCheckBox(this, wxID_ANY, wx_str(logic::strings::kSshImportAgentToggle));
        agent_check_->SetValue(true);
        root->Add(agent_check_, 0, wxBOTTOM, 12);

        pub_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(-1, 84),
                                  wxTE_MULTILINE | wxTE_READONLY);
        pub_box_->SetFont(ThemeManager::instance().mono_font());
        pub_box_->Hide();
        root->Add(pub_box_, 0, wxEXPAND | wxBOTTOM, 10);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        copy_pub_btn_ = make_secondary_button(this, logic::strings::kSshBtnCopyPublic);
        copy_pub_btn_->Hide();
        btn_row->Add(copy_pub_btn_, 0, wxRIGHT, 8);
        btn_row->AddStretchSpacer();
        close_btn_ = make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL);
        gen_btn_ = make_primary_button(this, logic::strings::kSshGenerateButton, wxID_OK);
        btn_row->Add(close_btn_, 0, wxRIGHT, 8);
        btn_row->Add(gen_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        gen_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_generate(); });
        copy_pub_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (!pub_key_.empty()) {
                controller_.copy_plain(pub_key_, logic::strings::kSshCopiedPublic);
            }
        });

        finish_layout(true);
    }

    [[nodiscard]] bool created() const noexcept { return created_; }

  private:
    void on_generate() {
        const std::string title = utf8_str(title_box_->GetValue());
        if (title.empty()) {
            alert_dialog(this, logic::strings::kErrorTitle, logic::strings::kValTitleRequired,
                         true);
            return;
        }
        const int sel = type_choice_->GetSelection();
        std::string kind = "ed25519";
        int bits = 0;
        if (sel == 1) {
            kind = "ecdsa";
            bits = 256;
        } else if (sel == 2) {
            kind = "rsa";
            bits = 4096;
        }
        const std::string comment = utf8_str(comment_box_->GetValue());
        const bool agent = agent_check_->GetValue();
        gen_btn_->Enable(false);
        controller_.run_async(
            [this, kind, bits, title, comment, agent]() {
                return controller_.ssh_api().generate(kind, bits, title, comment, group_id_, agent);
            },
            [this](std::expected<logic::SshStored, core::CoreError> res) {
                if (!res) {
                    gen_btn_->Enable(true);
                    alert_dialog(this, logic::strings::kErrorTitle,
                                 logic::error_for_ssh(res.error().code, res.error().message), true);
                    return;
                }
                created_ = true;
                pub_key_ = res->public_key;
                pub_box_->SetValue(wx_str(pub_key_));
                pub_box_->Show();
                copy_pub_btn_->Show();
                gen_btn_->Hide();
                close_btn_->SetLabel(wx_str(logic::strings::kBtnDone));
                controller_.show_status(logic::strings::kSshGenerateDone, StatusKind::Success);
                controller_.refresh_vault_status(true);
                controller_.refresh_ssh_status();
                finish_layout(true);
            });
    }

    AppController& controller_;
    std::string group_id_;
    wxChoice* type_choice_{nullptr};
    wxTextCtrl* title_box_{nullptr};
    wxTextCtrl* comment_box_{nullptr};
    wxCheckBox* agent_check_{nullptr};
    wxTextCtrl* pub_box_{nullptr};
    wxButton* copy_pub_btn_{nullptr};
    wxButton* close_btn_{nullptr};
    wxButton* gen_btn_{nullptr};
    std::string pub_key_;
    bool created_{false};
};

// ---- SshExportDialog ------------------------------------------------------------

class SshExportDialog final : public VaultDialogBase {
  public:
    SshExportDialog(wxWindow* parent, AppController& controller, logic::SshKeyInfo key)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kSshExportTitle),
                          wxSize(480, -1), true),
          controller_(controller), key_(std::move(key)) {
        auto* root = root_sizer();
        auto* warn = new wxStaticText(this, wxID_ANY, wx_str(logic::strings::kSshExportWarning));
        warn->SetForegroundColour(theme().warning);
        warn->Wrap(430);
        root->Add(warn, 0, wxEXPAND | wxBOTTOM, 12);

        root->Add(make_section_label(this, logic::strings::kSshExportFormat), 0, wxBOTTOM, 4);
        wxArrayString fmts;
        fmts.Add(wx_str(logic::strings::kSshFormatOpenSsh));
        fmts.Add(wx_str(logic::strings::kSshFormatPkcs8));
        fmts.Add(wx_str(logic::strings::kSshFormatPem));
        fmt_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, fmts);
        fmt_choice_->SetSelection(0);
        root->Add(fmt_choice_, 0, wxEXPAND | wxBOTTOM, 10);

        root->Add(make_section_label(this, logic::strings::kSshExportPassphrase), 0, wxBOTTOM, 4);
        pass_box_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                   wxTE_PASSWORD);
        root->Add(pass_box_, 0, wxEXPAND | wxBOTTOM, 10);

        creds_ = new CredsPanel(this, logic::strings::kSshExportMaster, true);
        root->Add(creds_, 0, wxEXPAND | wxBOTTOM, 12);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        auto* cancel_btn = make_secondary_button(this, logic::strings::kBtnCancel, wxID_CANCEL);
        export_btn_ = make_danger_button(this, logic::strings::kSshExportButton, wxID_OK);
        btn_row->Add(cancel_btn, 0, wxRIGHT, 8);
        btn_row->Add(export_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        export_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_export(); });
        finish_layout(true);
    }

    [[nodiscard]] bool exported() const noexcept { return exported_; }

  protected:
    void wipe_secrets() override {
        if (pass_box_)
            pass_box_->ChangeValue(wxEmptyString);
        if (creds_)
            creds_->clear_secrets();
    }

  private:
    void on_export() {
        std::string kf_err;
        auto master = creds_->read_creds(&kf_err);
        if (!kf_err.empty()) {
            alert_dialog(this, logic::strings::kErrorTitle, kf_err, true);
            return;
        }
        if (master.password.empty()) {
            master.wipe();
            alert_dialog(this, logic::strings::kErrorTitle,
                         logic::strings::kValidationMasterRequired, true);
            return;
        }

        const int sel = fmt_choice_->GetSelection();
        std::string fmt = "openssh";
        if (sel == 1)
            fmt = "pkcs8";
        if (sel == 2)
            fmt = "pem";

        std::string suggested = key_.key_attachment.empty() ? key_.title : key_.key_attachment;
        if (suggested.empty())
            suggested = "id_ed25519";
        wxFileDialog fd(this, wx_str(logic::strings::kSshExportTitle), wxEmptyString,
                        wx_str(suggested), "*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (fd.ShowModal() != wxID_OK) {
            master.wipe();
            return;
        }
        const std::string out_path = utf8_str(fd.GetPath());
        std::string file_pass = utf8_str(pass_box_->GetValue());
        export_btn_->Enable(false);

        controller_.run_async(
            [this, fmt, file_pass = std::move(file_pass), out_path,
             master = std::move(master)]() mutable {
                auto r = controller_.ssh_api().export_key(key_.entry_id, fmt, file_pass, out_path,
                                                          master);
                logic::secure_zero_string(file_pass);
                master.wipe();
                return r;
            },
            [this, out_path](std::expected<std::int64_t, core::CoreError> res) {
                export_btn_->Enable(true);
                if (!res) {
                    alert_dialog(this, logic::strings::kErrorTitle,
                                 logic::error_for_ssh(res.error().code, res.error().message), true);
                    return;
                }
                exported_ = true;
                controller_.show_status(logic::strings::ssh_exported(out_path),
                                        StatusKind::Success);
                EndModal(wxID_OK);
            });
    }

    AppController& controller_;
    logic::SshKeyInfo key_;
    wxChoice* fmt_choice_{nullptr};
    wxTextCtrl* pass_box_{nullptr};
    CredsPanel* creds_{nullptr};
    wxButton* export_btn_{nullptr};
    bool exported_{false};
};

// ---- SshMigrateDialog -----------------------------------------------------------

class SshMigrateDialog final : public VaultDialogBase {
  public:
    SshMigrateDialog(wxWindow* parent, AppController& controller)
        : VaultDialogBase(parent, &controller, wx_str(logic::strings::kSshMigrateTitle),
                          wxSize(640, 620), true, true),
          controller_(controller) {
        auto* root = root_sizer();
        root->Add(make_muted_label(this, logic::strings::kSshMigrateIntro, 590), 0, wxBOTTOM, 10);

        status_lbl_ = make_section_label(this, logic::strings::kSshMigrateScanning);
        root->Add(status_lbl_, 0, wxEXPAND | wxBOTTOM, 8);

        keys_list_ = new wxCheckListBox(this, wxID_ANY, wxDefaultPosition, wxSize(-1, 200));
        root->Add(keys_list_, 1, wxEXPAND | wxBOTTOM, 8);

        recycle_hint_ = make_muted_label(this, logic::strings::kSshMigrateRecycleHint, 590);
        recycle_hint_->Hide();
        root->Add(recycle_hint_, 0, wxBOTTOM, 4);

        recycle_list_ = new wxCheckListBox(this, wxID_ANY, wxDefaultPosition, wxSize(-1, 130));
        recycle_list_->Hide();
        root->Add(recycle_list_, 0, wxEXPAND | wxBOTTOM, 8);

        config_lbl_ = make_muted_label(this, "", 590);
        root->Add(config_lbl_, 0, wxEXPAND | wxBOTTOM, 10);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        close_btn_ = make_secondary_button(this, logic::strings::kBtnClose, wxID_CANCEL);
        import_btn_ = make_primary_button(this, logic::strings::kSshMigrateImport);
        recycle_btn_ = make_danger_button(this, logic::strings::kSshMigrateRecycle);
        recycle_btn_->Hide();
        btn_row->Add(close_btn_, 0, wxRIGHT, 8);
        btn_row->Add(recycle_btn_, 0, wxRIGHT, 8);
        btn_row->Add(import_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        import_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { run_import(); });
        recycle_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { run_recycle(); });

        finish_layout(false);
        scan_ssh();
    }

    [[nodiscard]] bool changed() const noexcept { return changed_; }

  private:
    void scan_ssh() {
        import_btn_->Enable(false);
        controller_.run_async(
            [this]() { return controller_.ssh_api().scan(); },
            [this](std::expected<logic::SshScan, core::CoreError> res) {
                if (!res) {
                    status_lbl_->SetLabel(wx_str(logic::error_for_ssh(res.error().code)));
                    return;
                }
                scan_ = std::move(*res);
                status_lbl_->SetLabel(wx_str(logic::strings::ssh_migrate_found(
                    static_cast<int>(scan_.items.size()), scan_.dir)));
                keys_list_->Clear();
                for (std::size_t i = 0; i < scan_.items.size(); ++i) {
                    const auto& it = scan_.items[i];
                    std::string row = it.file_name();
                    if (!it.type_text().empty())
                        row += " (" + it.type_text() + ")";
                    if (it.in_vault_already()) {
                        row += " [" + std::string(logic::strings::kSshImportInVault) + "]";
                    } else if (!it.problem.empty()) {
                        row += " [" + it.problem + "]";
                    }
                    const int pos = keys_list_->Append(wx_str(row));
                    keys_list_->Check(static_cast<unsigned int>(pos),
                                      logic::ssh_migration::select_by_default(it));
                }
                std::string cfg_txt =
                    logic::strings::ssh_config_title(static_cast<int>(scan_.config_hosts.size()));
                if (scan_.config_partial) {
                    cfg_txt += " · " + std::string(logic::strings::kSshConfigPartial);
                }
                config_lbl_->SetLabel(wx_str(cfg_txt));
                import_btn_->Enable(!scan_.items.empty());
                Layout();
            });
    }

    void run_import() {
        std::vector<std::size_t> selected;
        for (std::size_t i = 0; i < scan_.items.size(); ++i) {
            if (keys_list_->IsChecked(static_cast<unsigned int>(i)) &&
                logic::ssh_migration::can_import(scan_.items[i])) {
                selected.push_back(i);
            }
        }
        import_btn_->Enable(false);

        controller_.run_async(
            [this, selected]() {
                struct Out {
                    int imported{0};
                    int skipped{0};
                    std::vector<std::pair<std::string, std::string>> imported_fps;
                    std::set<std::string> agent_fps;
                } out;
                for (std::size_t idx : selected) {
                    const auto& it = scan_.items[idx];
                    const std::string title = it.comment.empty() ? it.file_name() : it.comment;
                    auto r = controller_.ssh_api().import_key(core::SshSource::from_file(it.path),
                                                              "", title, "", true, it.file_name());
                    if (r) {
                        ++out.imported;
                        out.imported_fps.emplace_back(it.path, r->fingerprint);
                    } else {
                        ++out.skipped;
                    }
                }
                if (auto st = controller_.ssh_api().self_test()) {
                    for (const auto& fp : st->fingerprints)
                        out.agent_fps.insert(fp);
                }
                return out;
            },
            [this](const auto& res) {
                if (res.imported > 0) {
                    changed_ = true;
                    controller_.refresh_vault_status(true);
                    controller_.refresh_ssh_status();
                }
                status_lbl_->SetLabel(
                    wx_str(logic::strings::ssh_migrate_done(res.imported, res.skipped)));

                recycle_paths_.clear();
                recycle_list_->Clear();
                for (const auto& [path, fp] : res.imported_fps) {
                    auto it = std::find_if(scan_.items.begin(), scan_.items.end(),
                                           [&](const auto& x) { return x.path == path; });
                    if (it == scan_.items.end())
                        continue;
                    auto dec =
                        logic::ssh_migration::can_recycle(*it, fp, it->pub_state, res.agent_fps);
                    if (dec.allowed) {
                        recycle_paths_.push_back(it->path);
                        const int pos = recycle_list_->Append(wx_str(it->file_name()));
                        recycle_list_->Check(static_cast<unsigned int>(pos), true);
                    }
                }
                if (!recycle_paths_.empty()) {
                    recycle_hint_->Show();
                    recycle_list_->Show();
                    recycle_btn_->Show();
                    import_btn_->Hide();
                } else {
                    status_lbl_->SetLabel(
                        wx_str(logic::strings::ssh_migrate_done(res.imported, res.skipped) + " · " +
                               std::string(logic::strings::kSshMigrateNothingToRecycle)));
                }
                Layout();
            });
    }

    void run_recycle() {
        int count = 0;
        for (std::size_t i = 0; i < recycle_paths_.size(); ++i) {
            if (recycle_list_->IsChecked(static_cast<unsigned int>(i))) {
                if (controller_.platform().recycle_bin->move_to_trash(
                        std::filesystem::path(recycle_paths_[i]))) {
                    ++count;
                }
            }
        }
        controller_.show_status(logic::strings::ssh_migrate_recycled(count), StatusKind::Success);
        EndModal(wxID_OK);
    }

    AppController& controller_;
    logic::SshScan scan_;
    std::vector<std::string> recycle_paths_;
    wxStaticText* status_lbl_{nullptr};
    wxCheckListBox* keys_list_{nullptr};
    wxStaticText* recycle_hint_{nullptr};
    wxCheckListBox* recycle_list_{nullptr};
    wxStaticText* config_lbl_{nullptr};
    wxButton* close_btn_{nullptr};
    wxButton* import_btn_{nullptr};
    wxButton* recycle_btn_{nullptr};
    bool changed_{false};
};

} // namespace

bool show_ssh_hosts_dialog(wxWindow* parent, AppController& controller,
                           const logic::SshKeyInfo& key) {
    SshHostsDialog dlg(parent, controller, key);
    return dlg.ShowModal() == wxID_OK && dlg.saved();
}

bool show_ssh_import_dialog(wxWindow* parent, AppController& controller,
                            std::string_view default_group_id) {
    SshImportDialog dlg(parent, controller, std::string(default_group_id));
    return dlg.ShowModal() == wxID_OK && dlg.imported();
}

bool show_ssh_generate_dialog(wxWindow* parent, AppController& controller,
                              std::string_view default_group_id) {
    SshGenerateDialog dlg(parent, controller, std::string(default_group_id));
    dlg.ShowModal();
    return dlg.created();
}

bool show_ssh_export_dialog(wxWindow* parent, AppController& controller,
                            const logic::SshKeyInfo& key) {
    SshExportDialog dlg(parent, controller, key);
    return dlg.ShowModal() == wxID_OK && dlg.exported();
}

bool show_ssh_migrate_dialog(wxWindow* parent, AppController& controller) {
    SshMigrateDialog dlg(parent, controller);
    dlg.ShowModal();
    return dlg.changed();
}

} // namespace moonpassword::ui
