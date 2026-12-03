#include "moonpassword/ui/vault_views.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <string>
#include <vector>

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/timer.h>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

namespace {

std::vector<logic::CategorySpec> fallback_categories() {
    std::vector<logic::CategorySpec> out;
    auto mk = [](const char* kind, const char* lbl, std::vector<logic::TemplateField> fields) {
        logic::CategorySpec c;
        c.kind = kind;
        c.label = lbl;
        c.icon = kind;
        c.fields = std::move(fields);
        return c;
    };
    out.push_back(mk("login", "登录",
                     {
                         {"username", "用户名", "text", false, ""},
                         {"password", "密码", "password", true, ""},
                         {"url", "网址", "url", false, ""},
                         {"totp", "一次性密码", "totp", true, ""},
                     }));
    out.push_back(mk("secret", "密码", {{"password", "密码", "password", true, ""}}));
    out.push_back(mk("note", "安全笔记", {}));
    return out;
}

class EntryEditorDialog final : public VaultDialogBase {
  public:
    EntryEditorDialog(wxWindow* parent, AppController& controller, std::string entry_id,
                      std::string_view initial_kind, std::string default_group_id)
        : VaultDialogBase(parent, &controller,
                          wx_str(entry_id.empty() ? logic::strings::kEditorNewTitle
                                                  : logic::strings::kEditorEditTitle),
                          wxSize(620, 680), true, true),
          controller_(controller), entry_id_(std::move(entry_id)), is_new_(entry_id_.empty()),
          strength_timer_(this) {
        categories_ =
            controller_.categories().empty() ? fallback_categories() : controller_.categories();

        draft_.id = entry_id_;
        draft_.group_id = std::move(default_group_id);
        draft_.kind = initial_kind.empty() ? "login" : std::string(initial_kind);

        auto* root = root_sizer();
        scroll_ = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
        scroll_->SetScrollRate(0, 16);
        form_col_ = new wxBoxSizer(wxVERTICAL);

        // Title + Kind + Group
        form_col_->Add(make_section_label(scroll_, logic::strings::kLabelTitle), 0, wxBOTTOM, 4);
        title_box_ = new wxTextCtrl(scroll_, wxID_ANY, wxEmptyString);
        form_col_->Add(title_box_, 0, wxEXPAND | wxBOTTOM, 10);

        auto* meta_row = new wxBoxSizer(wxHORIZONTAL);
        auto* kind_col = new wxBoxSizer(wxVERTICAL);
        kind_col->Add(make_section_label(scroll_, logic::strings::kLabelKind), 0, wxBOTTOM, 4);
        wxArrayString kind_labels;
        for (const auto& c : categories_)
            kind_labels.Add(wx_str(c.label));
        kind_choice_ =
            new wxChoice(scroll_, wxID_ANY, wxDefaultPosition, wxDefaultSize, kind_labels);
        kind_col->Add(kind_choice_, 0, wxEXPAND);

        auto* grp_col = new wxBoxSizer(wxVERTICAL);
        grp_col->Add(make_section_label(scroll_, logic::strings::kLabelGroup), 0, wxBOTTOM, 4);
        group_choice_ = new wxChoice(scroll_, wxID_ANY);
        grp_col->Add(group_choice_, 0, wxEXPAND);

        meta_row->Add(kind_col, 1, wxRIGHT, 10);
        meta_row->Add(grp_col, 1);
        form_col_->Add(meta_row, 0, wxEXPAND | wxBOTTOM, 12);

        // Dynamic Category Fields container
        cat_fields_sizer_ = new wxBoxSizer(wxVERTICAL);
        form_col_->Add(cat_fields_sizer_, 0, wxEXPAND | wxBOTTOM, 8);

        // Custom Fields section
        auto* cf_hdr = new wxBoxSizer(wxHORIZONTAL);
        cf_hdr->Add(make_section_label(scroll_, logic::strings::kLabelCustomFields), 1,
                    wxALIGN_CENTER_VERTICAL);
        auto* add_cf_btn = make_secondary_button(scroll_, logic::strings::kBtnAddField);
        cf_hdr->Add(add_cf_btn, 0);
        form_col_->Add(cf_hdr, 0, wxEXPAND | wxBOTTOM, 6);

        custom_fields_sizer_ = new wxBoxSizer(wxVERTICAL);
        form_col_->Add(custom_fields_sizer_, 0, wxEXPAND | wxBOTTOM, 10);

        // Notes
        form_col_->Add(make_section_label(scroll_, logic::strings::kLabelNotes), 0, wxBOTTOM, 4);
        notes_box_ = new wxTextCtrl(scroll_, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                    wxSize(-1, 96), wxTE_MULTILINE);
        form_col_->Add(notes_box_, 0, wxEXPAND | wxBOTTOM, 10);

        // Tags & Expiry row
        auto* bot_row = new wxBoxSizer(wxHORIZONTAL);
        auto* tag_col = new wxBoxSizer(wxVERTICAL);
        tag_col->Add(make_section_label(scroll_, logic::strings::kLabelTags), 0, wxBOTTOM, 4);
        tags_box_ = new wxTextCtrl(scroll_, wxID_ANY, wxEmptyString);
        tag_col->Add(tags_box_, 0, wxEXPAND);

        auto* exp_col = new wxBoxSizer(wxVERTICAL);
        exp_col->Add(make_section_label(scroll_, logic::strings::kLabelExpiry), 0, wxBOTTOM, 4);
        expiry_box_ = new wxTextCtrl(scroll_, wxID_ANY, wxEmptyString);
        expiry_box_->SetHint("YYYY-MM-DD");
        exp_col->Add(expiry_box_, 0, wxEXPAND);

        bot_row->Add(tag_col, 2, wxRIGHT, 10);
        bot_row->Add(exp_col, 1);
        form_col_->Add(bot_row, 0, wxEXPAND | wxBOTTOM, 10);

        val_lbl_ = new wxStaticText(scroll_, wxID_ANY, wxEmptyString);
        val_lbl_->SetForegroundColour(theme().danger);
        val_lbl_->Wrap(560);
        val_lbl_->Hide();
        form_col_->Add(val_lbl_, 0, wxEXPAND | wxBOTTOM, 8);

        scroll_->SetSizer(form_col_);
        root->Add(scroll_, 1, wxEXPAND | wxBOTTOM, 12);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        cancel_btn_ = make_secondary_button(this, logic::strings::kBtnCancel);
        save_btn_ = make_primary_button(this, logic::strings::kBtnSave, wxID_OK);
        btn_row->Add(cancel_btn_, 0, wxRIGHT, 8);
        btn_row->Add(save_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        // Bindings
        kind_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
            const int sel = kind_choice_->GetSelection();
            if (sel >= 0 && sel < static_cast<int>(categories_.size())) {
                sync_controls_into_draft();
                draft_.kind = categories_[static_cast<std::size_t>(sel)].kind;
                preserve_unknown_kind_ = false;
                rebuild_dynamic_fields();
            }
        });
        add_cf_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            sync_controls_into_draft();
            custom_rows_.push_back(CustomRowData{});
            rebuild_custom_fields();
        });
        save_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_save(); });
        cancel_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_cancel(); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& ev) {
            wipe_secrets();
            ev.Skip();
        });
        Bind(wxEVT_TIMER, [this](wxTimerEvent&) { update_strength(); }, strength_timer_.GetId());

        finish_layout(false);
        load_initial_data();
    }

    [[nodiscard]] const std::optional<std::string>& saved_id() const noexcept { return saved_id_; }

  protected:
    void wipe_secrets() override {
        draft_.wipe();
        baseline_.wipe();
        for (auto& w : template_widgets_) {
            if (w.masked_ctrl)
                w.masked_ctrl->ChangeValue(wxEmptyString);
            if (w.plain_ctrl)
                w.plain_ctrl->ChangeValue(wxEmptyString);
        }
        for (auto& c : custom_widgets_) {
            if (c.val_ctrl)
                c.val_ctrl->ChangeValue(wxEmptyString);
        }
    }

  private:
    struct TemplateWidget {
        logic::TemplateField spec;
        wxTextCtrl* masked_ctrl{nullptr};
        wxTextCtrl* plain_ctrl{nullptr};
        wxButton* toggle_btn{nullptr};
        StrengthBar* strength_bar{nullptr};
        bool revealed{false};

        [[nodiscard]] std::string current_value() const {
            if (spec.is_protected && masked_ctrl && plain_ctrl) {
                return utf8_str(revealed ? plain_ctrl->GetValue() : masked_ctrl->GetValue());
            }
            return plain_ctrl ? utf8_str(plain_ctrl->GetValue()) : std::string{};
        }
    };

    struct CustomRowData {
        std::string name;
        std::string value;
        bool is_protected{false};
    };

    struct CustomWidgetRow {
        wxTextCtrl* name_ctrl{nullptr};
        wxTextCtrl* val_ctrl{nullptr};
        wxCheckBox* prot_chk{nullptr};
    };

    const logic::CategorySpec* current_category_spec() const {
        for (const auto& c : categories_) {
            if (c.kind == draft_.kind)
                return &c;
        }
        return categories_.empty() ? nullptr : &categories_.front();
    }

    static bool is_standard_key(std::string_view key) {
        return key == "username" || key == "password" || key == "url" || key == "totp";
    }

    void load_initial_data() {
        save_btn_->Enable(false);
        controller_.run_async(
            [this]() {
                struct LoadOut {
                    std::expected<std::vector<logic::GroupInfo>, core::CoreError> groups;
                    std::optional<std::expected<core::EntryDraft, core::CoreError>> entry;
                } out;
                out.groups = controller_.vault_api().groups();
                if (!is_new_) {
                    out.entry = core::load_entry_draft(controller_.vault_api(), entry_id_);
                }
                return out;
            },
            [this](auto res) {
                save_btn_->Enable(true);
                if (res.groups) {
                    groups_ = logic::group_choices(*res.groups);
                }
                if (res.entry) {
                    if (!*res.entry) {
                        alert_dialog(this, logic::strings::kErrorTitle,
                                     logic::error_for_vault(res.entry->error().code), true);
                        EndModal(wxID_CANCEL);
                        return;
                    }
                    draft_ = **res.entry;
                }

                // Check if kind is unknown so we preserve it if untouched
                preserve_unknown_kind_ = true;
                int kind_idx = 0;
                for (std::size_t i = 0; i < categories_.size(); ++i) {
                    if (categories_[i].kind == draft_.kind) {
                        kind_idx = static_cast<int>(i);
                        preserve_unknown_kind_ = false;
                        break;
                    }
                }
                kind_choice_->SetSelection(kind_idx);

                group_choice_->Clear();
                group_choice_->Append(wx_str(logic::strings::kGroupRoot));
                int grp_sel = 0;
                for (std::size_t i = 0; i < groups_.size(); ++i) {
                    std::string indent(static_cast<std::size_t>(groups_[i].depth) * 2, ' ');
                    group_choice_->Append(wx_str(indent + groups_[i].name));
                    if (groups_[i].id == draft_.group_id)
                        grp_sel = static_cast<int>(i) + 1;
                }
                group_choice_->SetSelection(grp_sel);

                title_box_->ChangeValue(wx_str(draft_.title));
                notes_box_->ChangeValue(wx_str(draft_.notes));
                tags_box_->ChangeValue(wx_str(draft_.tags_text));
                if (draft_.expires_at > 0) {
                    expiry_box_->ChangeValue(wx_str(logic::format_local_date(draft_.expires_at)));
                }

                rebuild_dynamic_fields();
                baseline_ = draft_;
                title_box_->SetFocus();
            });
    }

    std::string read_field_value(std::string_view key) const {
        if (key == "username")
            return draft_.username;
        if (key == "password")
            return draft_.password;
        if (key == "url")
            return draft_.url;
        if (key == "totp")
            return draft_.totp;
        for (const auto& f : draft_.fields) {
            if (f.name == key)
                return f.value;
        }
        return {};
    }

    void rebuild_dynamic_fields() {
        cat_fields_sizer_->Clear(true);
        template_widgets_.clear();
        active_password_ctrl_ = nullptr;
        active_strength_bar_ = nullptr;

        const auto* spec = current_category_spec();
        std::set<std::string> template_keys;
        std::string last_section;

        if (spec) {
            for (const auto& tf : spec->fields) {
                template_keys.insert(tf.key);
                if (!tf.section.empty() && tf.section != last_section) {
                    last_section = tf.section;
                    cat_fields_sizer_->Add(make_muted_label(scroll_, tf.section), 0,
                                           wxTOP | wxBOTTOM, 6);
                }

                cat_fields_sizer_->Add(make_section_label(scroll_, tf.label), 0, wxBOTTOM, 4);

                TemplateWidget tw;
                tw.spec = tf;
                const std::string init_val = read_field_value(tf.key);

                if (tf.is_protected) {
                    auto* row = new wxBoxSizer(wxHORIZONTAL);
                    tw.masked_ctrl =
                        new wxTextCtrl(scroll_, wxID_ANY, wx_str(init_val), wxDefaultPosition,
                                       wxDefaultSize, wxTE_PASSWORD);
                    tw.plain_ctrl = new wxTextCtrl(scroll_, wxID_ANY, wx_str(init_val));
                    tw.plain_ctrl->Hide();
                    tw.toggle_btn =
                        make_secondary_button(scroll_, logic::strings::kBtnShowPassword);
                    row->Add(tw.masked_ctrl, 1, wxEXPAND | wxRIGHT, 6);
                    row->Add(tw.plain_ctrl, 1, wxEXPAND | wxRIGHT, 6);
                    row->Add(tw.toggle_btn, 0);

                    const bool is_main_pw = (tf.key == "password" && tf.type == "password");
                    wxButton* gen_btn = nullptr;
                    if (is_main_pw) {
                        gen_btn = make_secondary_button(scroll_, logic::strings::kBtnGenerate);
                        row->Add(gen_btn, 0, wxLEFT, 6);
                    }
                    cat_fields_sizer_->Add(row, 0, wxEXPAND | wxBOTTOM, 6);

                    if (is_main_pw) {
                        tw.strength_bar = new StrengthBar(scroll_);
                        cat_fields_sizer_->Add(tw.strength_bar, 0, wxEXPAND | wxBOTTOM, 8);
                        active_password_ctrl_ = tw.masked_ctrl;
                        active_strength_bar_ = tw.strength_bar;
                    }

                    const std::size_t idx = template_widgets_.size();
                    auto sync_txt = [this, idx](wxTextCtrl* from, wxTextCtrl* to) {
                        if (to->GetValue() != from->GetValue())
                            to->ChangeValue(from->GetValue());
                        if (template_widgets_[idx].strength_bar) {
                            active_password_text_ = utf8_str(from->GetValue());
                            strength_timer_.StartOnce(160);
                        }
                    };
                    tw.masked_ctrl->Bind(wxEVT_TEXT, [tw, sync_txt](wxCommandEvent&) {
                        sync_txt(tw.masked_ctrl, tw.plain_ctrl);
                    });
                    tw.plain_ctrl->Bind(wxEVT_TEXT, [tw, sync_txt](wxCommandEvent&) {
                        sync_txt(tw.plain_ctrl, tw.masked_ctrl);
                    });
                    tw.toggle_btn->Bind(wxEVT_BUTTON, [this, idx](wxCommandEvent&) {
                        auto& w = template_widgets_[idx];
                        w.revealed = !w.revealed;
                        if (w.revealed) {
                            w.plain_ctrl->ChangeValue(w.masked_ctrl->GetValue());
                            w.masked_ctrl->Hide();
                            w.plain_ctrl->Show();
                            w.toggle_btn->SetLabel(wx_str(logic::strings::kBtnHidePassword));
                        } else {
                            w.masked_ctrl->ChangeValue(w.plain_ctrl->GetValue());
                            w.plain_ctrl->Hide();
                            w.masked_ctrl->Show();
                            w.toggle_btn->SetLabel(wx_str(logic::strings::kBtnShowPassword));
                        }
                        scroll_->Layout();
                    });
                    if (gen_btn) {
                        gen_btn->Bind(wxEVT_BUTTON, [this, idx](wxCommandEvent&) {
                            if (auto gen =
                                    show_password_generator_dialog(this, controller_, false)) {
                                auto& w = template_widgets_[idx];
                                w.masked_ctrl->ChangeValue(wx_str(*gen));
                                w.plain_ctrl->ChangeValue(wx_str(*gen));
                                active_password_text_ = *gen;
                                strength_timer_.StartOnce(20);
                            }
                        });
                    }
                    if (is_main_pw && !init_val.empty()) {
                        active_password_text_ = init_val;
                        strength_timer_.StartOnce(20);
                    }
                } else {
                    long style = (tf.type == "multiline") ? wxTE_MULTILINE : 0;
                    wxSize sz = (tf.type == "multiline") ? wxSize(-1, 76) : wxDefaultSize;
                    tw.plain_ctrl = new wxTextCtrl(scroll_, wxID_ANY, wx_str(init_val),
                                                   wxDefaultPosition, sz, style);
                    if (tf.type == "date")
                        tw.plain_ctrl->SetHint("YYYY-MM-DD");
                    if (tf.type == "month_year")
                        tw.plain_ctrl->SetHint("MM/YYYY");
                    cat_fields_sizer_->Add(tw.plain_ctrl, 0, wxEXPAND | wxBOTTOM, 8);
                }
                template_widgets_.push_back(tw);
            }
        }

        // Preserve any fields not covered by the active category template as custom fields
        custom_rows_.clear();
        for (const auto& f : draft_.fields) {
            if (!template_keys.contains(f.name) && !is_standard_key(f.name)) {
                custom_rows_.push_back({f.name, f.value, f.is_protected});
            }
        }
        rebuild_custom_fields();
        scroll_->FitInside();
        scroll_->Layout();
        Layout();
    }

    void rebuild_custom_fields() {
        custom_fields_sizer_->Clear(true);
        custom_widgets_.clear();
        for (std::size_t i = 0; i < custom_rows_.size(); ++i) {
            const auto& r = custom_rows_[i];
            auto* row = new wxBoxSizer(wxHORIZONTAL);
            auto* name_c = new wxTextCtrl(scroll_, wxID_ANY, wx_str(r.name), wxDefaultPosition,
                                          wxSize(130, -1));
            name_c->SetHint(wx_str(logic::strings::kFieldName));
            auto* val_c = new wxTextCtrl(scroll_, wxID_ANY, wx_str(r.value), wxDefaultPosition,
                                         wxDefaultSize, r.is_protected ? wxTE_PASSWORD : 0);
            val_c->SetHint(wx_str(logic::strings::kFieldValue));
            auto* prot_c =
                new wxCheckBox(scroll_, wxID_ANY, wx_str(logic::strings::kFieldProtected));
            prot_c->SetValue(r.is_protected);
            auto* rm_btn = make_secondary_button(scroll_, logic::strings::kBtnRemove);

            row->Add(name_c, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
            row->Add(val_c, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
            row->Add(prot_c, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
            row->Add(rm_btn, 0, wxALIGN_CENTER_VERTICAL);
            custom_fields_sizer_->Add(row, 0, wxEXPAND | wxBOTTOM, 6);

            custom_widgets_.push_back({name_c, val_c, prot_c});

            rm_btn->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) {
                sync_controls_into_draft();
                if (i < custom_rows_.size()) {
                    custom_rows_.erase(custom_rows_.begin() + static_cast<std::ptrdiff_t>(i));
                }
                rebuild_custom_fields();
            });
        }
        scroll_->FitInside();
        scroll_->Layout();
    }

    void sync_controls_into_draft() {
        draft_.title = utf8_str(title_box_->GetValue());
        draft_.notes = utf8_str(notes_box_->GetValue());
        draft_.tags_text = utf8_str(tags_box_->GetValue());

        const int grp_sel = group_choice_->GetSelection();
        if (grp_sel > 0 && grp_sel - 1 < static_cast<int>(groups_.size())) {
            draft_.group_id = groups_[static_cast<std::size_t>(grp_sel - 1)].id;
        } else {
            draft_.group_id.clear();
        }

        const std::string exp_s = utf8_str(expiry_box_->GetValue());
        draft_.expires_at = logic::parse_local_date_end_unix(exp_s);

        draft_.username.clear();
        draft_.password.clear();
        draft_.url.clear();
        draft_.totp.clear();
        draft_.fields.clear();

        for (const auto& tw : template_widgets_) {
            const std::string val = tw.current_value();
            if (tw.spec.key == "username") {
                draft_.username = val;
            } else if (tw.spec.key == "password") {
                draft_.password = val;
            } else if (tw.spec.key == "url") {
                draft_.url = val;
            } else if (tw.spec.key == "totp") {
                draft_.totp = val;
            } else if (!val.empty()) {
                draft_.fields.push_back({tw.spec.key, val, tw.spec.is_protected});
            }
        }

        custom_rows_.clear();
        for (const auto& cw : custom_widgets_) {
            const std::string nm = utf8_str(cw.name_ctrl->GetValue());
            const std::string vl = utf8_str(cw.val_ctrl->GetValue());
            const bool pr = cw.prot_chk->GetValue();
            custom_rows_.push_back({nm, vl, pr});
            if (!nm.empty() || !vl.empty()) {
                draft_.fields.push_back({nm, vl, pr});
            }
        }
    }

    void update_strength() {
        if (!active_strength_bar_ || active_password_text_.empty() ||
            !controller_.is_core_running()) {
            if (active_strength_bar_)
                active_strength_bar_->clear();
            return;
        }
        const std::string pw = active_password_text_;
        controller_.run_async([this, pw]() { return controller_.vault_api().strength(pw); },
                              [this](std::expected<logic::PasswordStrength, core::CoreError> res) {
                                  if (res && active_strength_bar_) {
                                      active_strength_bar_->set_strength(*res);
                                  }
                              });
    }

    void on_save() {
        sync_controls_into_draft();
        const std::string exp_raw = utf8_str(expiry_box_->GetValue());
        std::vector<std::string> warnings;
        if (!exp_raw.empty() && draft_.expires_at == 0) {
            warnings.push_back(std::string(logic::strings::kValDateFormat));
        }

        auto issues = logic::validate_entry_draft(draft_);
        if (logic::has_validation_errors(issues)) {
            std::string msg;
            for (const auto& iss : issues) {
                if (iss.is_error) {
                    if (!msg.empty())
                        msg += '\n';
                    msg += iss.message;
                }
            }
            val_lbl_->SetLabel(wx_str(msg));
            val_lbl_->Show();
            scroll_->Layout();
            return;
        }

        save_btn_->Enable(false);
        core::EntryDraft to_save = draft_;
        controller_.run_async(
            [this, to_save = std::move(
                       to_save)]() mutable -> std::expected<std::string, core::CoreError> {
                if (is_new_) {
                    return controller_.vault_api().add(to_save);
                }
                auto r = controller_.vault_api().update(entry_id_, to_save);
                if (!r)
                    return std::unexpected(r.error());
                return entry_id_;
            },
            [this](std::expected<std::string, core::CoreError> res) {
                save_btn_->Enable(true);
                if (!res) {
                    val_lbl_->SetLabel(wx_str(logic::error_for_vault(res.error().code)));
                    val_lbl_->Show();
                    scroll_->Layout();
                    return;
                }
                saved_id_ = *res;
                controller_.show_status(logic::strings::kEntrySaved, StatusKind::Success);
                controller_.refresh_vault_status(true);
                EndModal(wxID_OK);
            });
    }

    void on_cancel() {
        sync_controls_into_draft();
        if (!draft_.same_content_as(baseline_)) {
            if (!confirm_dialog(this, &controller_, logic::strings::kDiscardChangesTitle,
                                logic::strings::kDiscardChangesText, logic::strings::kBtnDiscard,
                                true)) {
                return;
            }
        }
        EndModal(wxID_CANCEL);
    }

    AppController& controller_;
    std::string entry_id_;
    bool is_new_{true};
    bool preserve_unknown_kind_{false};
    std::vector<logic::CategorySpec> categories_;
    std::vector<logic::GroupNode> groups_;
    core::EntryDraft draft_;
    core::EntryDraft baseline_;
    std::optional<std::string> saved_id_;

    wxScrolledWindow* scroll_{nullptr};
    wxBoxSizer* form_col_{nullptr};
    wxTextCtrl* title_box_{nullptr};
    wxChoice* kind_choice_{nullptr};
    wxChoice* group_choice_{nullptr};
    wxBoxSizer* cat_fields_sizer_{nullptr};
    wxBoxSizer* custom_fields_sizer_{nullptr};
    wxTextCtrl* notes_box_{nullptr};
    wxTextCtrl* tags_box_{nullptr};
    wxTextCtrl* expiry_box_{nullptr};
    wxStaticText* val_lbl_{nullptr};
    wxButton* cancel_btn_{nullptr};
    wxButton* save_btn_{nullptr};

    std::vector<TemplateWidget> template_widgets_;
    std::vector<CustomRowData> custom_rows_;
    std::vector<CustomWidgetRow> custom_widgets_;
    wxTextCtrl* active_password_ctrl_{nullptr};
    StrengthBar* active_strength_bar_{nullptr};
    std::string active_password_text_;
    wxTimer strength_timer_;
};

} // namespace

std::optional<std::string> show_entry_editor_dialog(wxWindow* parent, AppController& controller,
                                                    std::string_view entry_id,
                                                    std::string_view initial_kind,
                                                    std::string_view default_group_id) {
    EntryEditorDialog dlg(parent, controller, std::string(entry_id), initial_kind,
                          std::string(default_group_id));
    if (dlg.ShowModal() == wxID_OK) {
        return dlg.saved_id();
    }
    return std::nullopt;
}

} // namespace moonpassword::ui
