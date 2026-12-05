#include "moonpassword/ui/settings_views.hpp"

#include <algorithm>
#include <array>
#include <variant>

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/sizer.h>
#include <wx/wrapsizer.h>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/ssh_logic.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/ssh_views.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui {

namespace {

constexpr std::array<int, 5> kTtlValues = {0, 1800, 3600, 14400, 28800};

std::string ttl_label(int ttl) {
    if (ttl <= 0)
        return std::string(logic::strings::kSshTtlFollow);
    if (ttl < 3600)
        return logic::strings::ssh_ttl_minutes(ttl / 60);
    return logic::strings::ssh_ttl_hours(ttl / 3600);
}

int ttl_index_for(int ttl) {
    for (std::size_t i = 0; i < kTtlValues.size(); ++i) {
        if (kTtlValues[i] == ttl)
            return static_cast<int>(i);
    }
    return 3; // 4 hours default
}

} // namespace

SshSettingsCard::SshSettingsCard(wxWindow* parent, AppController& controller)
    : CardPanel(parent, wx_str(logic::strings::kSshSettingsTitle),
                wx_str(logic::strings::kSshSettingsDesc)),
      controller_(controller) {
    auto* body = body_sizer();
    auto reg_hint = [this](wxStaticText* lbl, std::string_view txt, int inset) {
        lbl->SetMinSize(wxSize(0, -1));
        wrap_labels_.push_back(ResponsiveLabel{wxWeakRef<wxStaticText>(lbl), wx_str(txt), inset});
    };

    status_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    status_lbl_->SetFont(ThemeManager::instance().ui_font(0, true));
    status_lbl_->SetMinSize(wxSize(0, -1));
    body->Add(status_lbl_, 0, wxEXPAND | wxBOTTOM, 12);

    enable_chk_ = new wxCheckBox(this, wxID_ANY, wx_str(logic::strings::kSshSettingEnable));
    body->Add(enable_chk_, 0, wxBOTTOM, 3);
    auto* enable_hint = make_muted_label(this, logic::strings::kSshSettingEnableHint);
    reg_hint(enable_hint, logic::strings::kSshSettingEnableHint, 38);
    body->Add(enable_hint, 0, wxEXPAND);
    body->Add(make_divider(this), 0, wxEXPAND | wxTOP | wxBOTTOM, 10);

    auto* ttl_row = new wxBoxSizer(wxHORIZONTAL);
    auto* ttl_col = new wxBoxSizer(wxVERTICAL);
    ttl_col->Add(make_section_label(this, logic::strings::kSshSettingTtl), 0, wxBOTTOM, 3);
    auto* ttl_hint = make_muted_label(this, logic::strings::kSshSettingTtlHint);
    reg_hint(ttl_hint, logic::strings::kSshSettingTtlHint, 218);
    ttl_col->Add(ttl_hint, 0, wxEXPAND);
    wxArrayString ttl_items;
    for (int v : kTtlValues)
        ttl_items.Add(wx_str(ttl_label(v)));
    ttl_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, ttl_items);
    ttl_choice_->SetMinSize(wxSize(168, 28));
    ttl_row->Add(ttl_col, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    ttl_row->Add(ttl_choice_, 0, wxALIGN_CENTER_VERTICAL);
    body->Add(ttl_row, 0, wxEXPAND);
    body->Add(make_divider(this), 0, wxEXPAND | wxTOP | wxBOTTOM, 10);

    forward_chk_ = new wxCheckBox(this, wxID_ANY, wx_str(logic::strings::kSshSettingForwarding));
    body->Add(forward_chk_, 0, wxBOTTOM, 3);
    auto* fwd_hint = make_muted_label(this, logic::strings::kSshSettingForwardingHint);
    reg_hint(fwd_hint, logic::strings::kSshSettingForwardingHint, 38);
    body->Add(fwd_hint, 0, wxEXPAND);
    body->Add(make_divider(this), 0, wxEXPAND | wxTOP | wxBOTTOM, 10);

    auto* notify_row = new wxBoxSizer(wxHORIZONTAL);
    notify_row->Add(make_section_label(this, logic::strings::kSshSettingNotify), 1,
                    wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    wxArrayString notify_items;
    notify_items.Add(wx_str(logic::strings::kSshNotifyFirst));
    notify_items.Add(wx_str(logic::strings::kSshNotifyAll));
    notify_items.Add(wx_str(logic::strings::kSshNotifyOff));
    notify_choice_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, notify_items);
    notify_choice_->SetMinSize(wxSize(168, 28));
    notify_row->Add(notify_choice_, 0, wxALIGN_CENTER_VERTICAL);
    body->Add(notify_row, 0, wxEXPAND);
    body->Add(make_divider(this), 0, wxEXPAND | wxTOP | wxBOTTOM, 12);

    auto* actions = new wxWrapSizer(wxHORIZONTAL);
    test_btn_ = make_secondary_button(this, logic::strings::kSshBtnSelfTest);
    import_btn_ = make_secondary_button(this, logic::strings::kSshMenuImport);
    gen_btn_ = make_secondary_button(this, logic::strings::kSshMenuGenerate);
    migrate_btn_ = make_secondary_button(this, logic::strings::kSshMenuMigrate);
    for (wxButton* b : {test_btn_, import_btn_, gen_btn_, migrate_btn_}) {
        actions->Add(b, 0, wxRIGHT | wxBOTTOM, 8);
    }
    body->Add(actions, 0, wxEXPAND | wxBOTTOM, 6);

    env_sizer_ = new wxBoxSizer(wxVERTICAL);
    body->Add(env_sizer_, 0, wxEXPAND | wxBOTTOM, 8);

    body->Add(make_section_label(this, logic::strings::kSshRecentTitle), 0, wxBOTTOM, 4);
    recent_sizer_ = new wxBoxSizer(wxVERTICAL);
    body->Add(recent_sizer_, 0, wxEXPAND);

    enable_chk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        if (!syncing_controls_) {
            apply_setting("ssh.agent.enabled", enable_chk_->GetValue() ? "true" : "false");
        }
    });
    ttl_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        if (syncing_controls_)
            return;
        const int idx = ttl_choice_->GetSelection();
        if (idx >= 0 && idx < static_cast<int>(kTtlValues.size())) {
            apply_setting("ssh.agent.ttl_s",
                          std::to_string(kTtlValues[static_cast<std::size_t>(idx)]));
        }
    });
    forward_chk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        if (!syncing_controls_) {
            apply_setting("ssh.agent.allow_forwarding",
                          forward_chk_->GetValue() ? "true" : "false");
        }
    });
    notify_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        if (syncing_controls_)
            return;
        const int sel = notify_choice_->GetSelection();
        const std::string mode = sel == 1 ? "all" : (sel == 2 ? "off" : "first");
        controller_.set_ssh_notify(mode);
    });
    test_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { run_self_test(); });
    import_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (!controller_.is_vault_unlocked()) {
            controller_.show_status(logic::strings::kLockedOther, StatusKind::Warning);
            return;
        }
        show_ssh_import_dialog(this, controller_);
    });
    gen_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (!controller_.is_vault_unlocked()) {
            controller_.show_status(logic::strings::kLockedOther, StatusKind::Warning);
            return;
        }
        show_ssh_generate_dialog(this, controller_);
    });
    migrate_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (!controller_.is_vault_unlocked()) {
            controller_.show_status(logic::strings::kLockedOther, StatusKind::Warning);
            return;
        }
        show_ssh_migrate_dialog(this, controller_);
    });

    event_sub_ = controller_.add_event_listener([this](const core::CoreEventVariant& ev) {
        if (std::holds_alternative<core::CoreStartedEvent>(ev) ||
            std::holds_alternative<core::SshAgentEvent>(ev) ||
            std::holds_alternative<core::SshKeysEvent>(ev) ||
            std::holds_alternative<core::SshUsedEvent>(ev)) {
            refresh_status();
        }
    });
    state_sub_ = controller_.add_state_listener([this]() { refresh_status(); });
    Bind(wxEVT_SHOW, [this](wxShowEvent& ev) {
        if (ev.IsShown())
            refresh_status();
        ev.Skip();
    });
    Bind(wxEVT_SIZE, [this](wxSizeEvent& ev) {
        ev.Skip();
        wrap_labels();
    });

    refresh_status();
}

void SshSettingsCard::wrap_labels() {
    const int cw = GetClientSize().GetWidth();
    if (cw < 160 || cw == last_wrap_w_)
        return;
    last_wrap_w_ = cw;
    apply_responsive_wraps(wrap_labels_, cw, 0);
    Layout();
}

SshSettingsCard::~SshSettingsCard() {
    if (event_sub_ != 0)
        controller_.remove_event_listener(event_sub_);
    if (state_sub_ != 0)
        controller_.remove_state_listener(state_sub_);
}

void SshSettingsCard::refresh_status() {
    const auto& st = controller_.ssh_status();
    syncing_controls_ = true;
    enable_chk_->SetValue(st.enabled);
    ttl_choice_->SetSelection(ttl_index_for(st.ttl_s));
    forward_chk_->SetValue(st.allow_forwarding);
    const std::string& nm = controller_.prefs().ssh_notify;
    notify_choice_->SetSelection(nm == "all" ? 1 : (nm == "off" ? 2 : 0));
    syncing_controls_ = false;

    const bool core_ok = controller_.is_core_running();
    enable_chk_->Enable(core_ok && st.supported);
    ttl_choice_->Enable(core_ok && st.supported);
    forward_chk_->Enable(core_ok && st.supported);
    test_btn_->Enable(core_ok && st.supported && st.listening());

    const bool unlocked = controller_.is_vault_unlocked();
    import_btn_->Enable(core_ok && unlocked);
    gen_btn_->Enable(core_ok && unlocked);
    migrate_btn_->Enable(core_ok && unlocked);

    std::string state_txt;
    wxColour state_color = theme().text_muted;
    if (!st.supported) {
        state_txt = std::string(logic::strings::kSshStatusUnsupported);
    } else if (st.listening()) {
        state_txt = std::string(logic::strings::kSshStatusListening) + " · " +
                    logic::strings::ssh_status_keys(st.keys_loaded, st.in_grace(), st.expires_at);
        state_color = theme().success;
    } else if (st.state == "conflict") {
        state_txt = std::string(logic::strings::kSshStatusConflict);
        state_color = theme().warning;
    } else if (st.state == "error") {
        state_txt = std::string(logic::strings::kSshStatusError);
        if (!st.error.empty())
            state_txt += ": " + st.error;
        state_color = theme().danger;
    } else {
        state_txt = std::string(logic::strings::kSshStatusStopped);
    }
    status_lbl_->SetLabel(wx_str(state_txt));
    status_lbl_->SetForegroundColour(state_color);

    controller_.run_async(
        [this, st, core_ok]() {
            struct ProbeOut {
                std::vector<logic::SshEnvIssue> issues;
                std::vector<core::SshUse> recent;
            } out;
            if (controller_.platform().ssh_probe) {
                auto facts = controller_.platform().ssh_probe->probe();
                out.issues = logic::ssh_env::check(facts, st);
            }
            if (core_ok) {
                if (auto r = controller_.ssh_api().recent(8)) {
                    out.recent = std::move(*r);
                }
            }
            return out;
        },
        [this](auto res) {
            env_issues_ = std::move(res.issues);
            recent_uses_ = std::move(res.recent);
            rebuild_env_issues();
            rebuild_recent_list();
            if (GetParent())
                GetParent()->Layout();
        });
}

void SshSettingsCard::rebuild_env_issues() {
    env_sizer_->Clear(true);
    for (const auto& issue : env_issues_) {
        auto* row = new wxBoxSizer(wxVERTICAL);
        auto* title = new wxStaticText(this, wxID_ANY, wx_str(issue.title));
        title->SetFont(ThemeManager::instance().ui_font(0, true));
        title->SetForegroundColour(issue.is_warning ? theme().warning : theme().info);
        row->Add(title, 0, wxBOTTOM, 2);
        row->Add(make_muted_label(this, issue.text, 560), 0, wxBOTTOM, 6);

        if (issue.fix == logic::ssh_env::kFixGitSsh) {
            auto* fix_btn = make_secondary_button(this, logic::strings::kSshBtnFixGit);
            fix_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { fix_git_ssh(); });
            row->Add(fix_btn, 0, wxBOTTOM, 6);
        } else if (issue.id == "service_conflict") {
            auto* fix_btn = make_secondary_button(this, logic::strings::kSshServiceFixButton);
            fix_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { fix_windows_agent_service(); });
            row->Add(fix_btn, 0, wxBOTTOM, 6);
        }
        env_sizer_->Add(row, 0, wxEXPAND | wxBOTTOM, 8);
    }

    if (controller_.prefs().git_ssh_command_set) {
        auto* undo_btn = make_secondary_button(this, logic::strings::kSshBtnUndoGit);
        undo_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { undo_git_ssh(); });
        env_sizer_->Add(undo_btn, 0, wxBOTTOM, 6);
    }
}

void SshSettingsCard::rebuild_recent_list() {
    recent_sizer_->Clear(true);
    if (recent_uses_.empty()) {
        recent_sizer_->Add(make_muted_label(this, logic::strings::kSshRecentEmpty, 560), 0);
        return;
    }
    for (const auto& u : recent_uses_) {
        std::string line = logic::format_local_hhmm(u.at) + " · " + u.program_name();
        if (!u.title.empty())
            line += " · " + u.title;
        if (!u.host.empty())
            line += " → " + u.host;
        if (!u.signed_ok())
            line += " [" + u.reason + "]";
        auto* lbl = new wxStaticText(this, wxID_ANY, wx_str(line));
        lbl->SetForegroundColour(u.signed_ok() ? theme().text_secondary : theme().warning);
        recent_sizer_->Add(lbl, 0, wxBOTTOM, 3);
    }
}

void SshSettingsCard::apply_setting(std::string_view key, std::string_view value) {
    if (!controller_.is_core_running())
        return;
    const std::string k(key), v(value);
    controller_.run_async([this, k, v]() { return controller_.core_api().settings_set(k, v); },
                          [this](std::expected<void, core::CoreError> res) {
                              if (!res) {
                                  controller_.show_status(logic::error_for_code(res.error().code),
                                                          StatusKind::Error);
                              }
                              controller_.refresh_ssh_status();
                          });
}

void SshSettingsCard::run_self_test() {
    controller_.run_async(
        [this]() { return controller_.ssh_api().self_test(); },
        [this](std::expected<logic::SshSelfTest, core::CoreError> res) {
            if (!res) {
                controller_.show_status(logic::error_for_ssh(res.error().code), StatusKind::Error);
                return;
            }
            if (res->ok) {
                controller_.show_status(logic::strings::ssh_self_test_ok(res->listed),
                                        StatusKind::Success);
            } else {
                controller_.show_status(logic::strings::ssh_self_test_failed(res->error),
                                        StatusKind::Error);
            }
        });
}

void SshSettingsCard::fix_git_ssh() {
    if (!controller_.platform().ssh_probe)
        return;
    const std::string cmd(logic::ssh_env::kWindowsSshCommand);
    if (!confirm_dialog(this, &controller_, logic::strings::kSshFixGitTitle,
                        logic::strings::ssh_fix_git_text(cmd), logic::strings::kBtnConfirm,
                        false)) {
        return;
    }
    auto [rc_prev, prev_out] = controller_.platform().ssh_probe->run_git(
        {"config", "--global", "--get", "core.sshCommand"});
    auto [rc_set, set_err] =
        controller_.platform().ssh_probe->run_git({"config", "--global", "core.sshCommand", cmd});
    if (rc_set != 0) {
        controller_.show_status(logic::strings::ssh_git_failed(set_err), StatusKind::Error);
        return;
    }
    controller_.set_git_ssh_command_set(rc_prev == 0 ? prev_out : std::string{});
    controller_.show_status(logic::strings::kSshGitFixed, StatusKind::Success);
    refresh_status();
}

void SshSettingsCard::undo_git_ssh() {
    if (!controller_.platform().ssh_probe || !controller_.prefs().git_ssh_command_set)
        return;
    const std::string prev = *controller_.prefs().git_ssh_command_set;
    std::pair<int, std::string> res;
    if (prev.empty()) {
        res = controller_.platform().ssh_probe->run_git(
            {"config", "--global", "--unset", "core.sshCommand"});
    } else {
        res = controller_.platform().ssh_probe->run_git(
            {"config", "--global", "core.sshCommand", prev});
    }
    if (res.first != 0) {
        controller_.show_status(logic::strings::ssh_git_failed(res.second), StatusKind::Error);
        return;
    }
    controller_.set_git_ssh_command_set(std::nullopt);
    controller_.show_status(logic::strings::kSshGitUndone, StatusKind::Success);
    refresh_status();
}

void SshSettingsCard::fix_windows_agent_service() {
    if (!controller_.platform().ssh_probe)
        return;
    if (!confirm_dialog(this, &controller_, logic::strings::kSshServiceFixTitle,
                        logic::strings::kSshServiceFixText, logic::strings::kBtnConfirm, false)) {
        return;
    }
    if (!controller_.platform().ssh_probe->disable_windows_ssh_agent_service()) {
        controller_.show_status(logic::strings::kApplyFailed, StatusKind::Error);
        return;
    }
    controller_.show_status(logic::strings::kSshServiceFixed, StatusKind::Success);
    refresh_status();
}

} // namespace moonpassword::ui
