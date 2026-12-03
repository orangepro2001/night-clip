#include "moonpassword/ui/settings_views.hpp"

#include <variant>

#include <wx/sizer.h>

#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui {

AccountSettingsCard::AccountSettingsCard(wxWindow* parent, AppController& controller)
    : CardPanel(parent, "Moon SSO 账号", "在系统浏览器中授权 MoonPassword。密码库仍用主密码解锁。"),
      controller_(controller) {
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    state_lbl_ = new wxStaticText(this, wxID_ANY, "正在读取账号状态…");
    action_btn_ = make_primary_button(this, "使用 Moon SSO 登录");
    action_btn_->Enable(false);

    row->Add(state_lbl_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    row->Add(action_btn_, 0, wxALIGN_CENTER_VERTICAL);
    body_sizer()->Add(row, 0, wxEXPAND);

    action_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_action(); });
    event_sub_ = controller_.add_event_listener([this](const core::CoreEventVariant& ev) {
        if (std::holds_alternative<core::CoreStartedEvent>(ev) ||
            std::holds_alternative<core::AccountChangedEvent>(ev)) {
            refresh_status();
        }
    });
    Bind(wxEVT_SHOW, [this](wxShowEvent& ev) {
        if (ev.IsShown())
            refresh_status();
        ev.Skip();
    });
    refresh_status();
}

AccountSettingsCard::~AccountSettingsCard() {
    if (event_sub_ != 0)
        controller_.remove_event_listener(event_sub_);
}

void AccountSettingsCard::refresh_status() {
    if (!controller_.is_core_running()) {
        status_ = "unavailable";
        state_lbl_->SetLabel("无法读取账号状态。");
        action_btn_->Enable(false);
        return;
    }
    const int gen = ++refresh_gen_;
    controller_.run_async(
        [this]() { return controller_.account_api().account_status(); },
        [this, gen](std::expected<logic::AccountStatus, core::CoreError> res) {
            if (gen != refresh_gen_)
                return;
            if (!res) {
                status_ = "unavailable";
                state_lbl_->SetLabel("无法读取账号状态。");
            } else {
                const auto& st = *res;
                status_ = st.state;
                std::string text = "未登录";
                if (st.state == "signed_in") {
                    if (!st.name.empty() && !st.username.empty() && st.name != st.username) {
                        text = "已登录 " + st.name + "（" + st.username + "）";
                    } else {
                        text = "已登录 " + (!st.name.empty() ? st.name : st.username);
                    }
                } else if (st.state == "authorizing") {
                    text = "请在浏览器内完成授权。";
                } else if (st.state == "unavailable") {
                    text = "此版本尚未配置 Moon SSO。";
                } else if (st.error == "session_storage") {
                    text = "无法读取本机登录会话，可清除它后重试。";
                    status_ = "clear_session";
                } else if (st.error == "authorization_failed") {
                    text = "授权未完成，可以重新登录。";
                }
                state_lbl_->SetLabel(wx_str(text));

                if (status_ == "signed_in") {
                    action_btn_->SetLabel("退出登录");
                } else if (status_ == "authorizing") {
                    action_btn_->SetLabel("取消授权");
                } else if (status_ == "clear_session") {
                    action_btn_->SetLabel("清除登录会话");
                } else {
                    action_btn_->SetLabel("使用 Moon SSO 登录");
                }
            }
            const bool can = !busy_ && (status_ == "signed_out" || status_ == "authorizing" ||
                                        status_ == "signed_in" || status_ == "clear_session");
            action_btn_->Enable(can);
            Layout();
        });
}

void AccountSettingsCard::on_action() {
    if (busy_ || !controller_.is_core_running())
        return;
    busy_ = true;
    action_btn_->Enable(false);

    if (status_ == "signed_in" || status_ == "clear_session") {
        controller_.run_async([this]() { return controller_.account_api().account_logout(); },
                              [this](std::expected<void, core::CoreError> res) {
                                  busy_ = false;
                                  if (!res)
                                      controller_.show_status("Moon SSO 操作失败，请重试。",
                                                              StatusKind::Error);
                                  refresh_status();
                              });
    } else if (status_ == "authorizing") {
        controller_.run_async([this]() { return controller_.account_api().account_cancel(); },
                              [this](std::expected<void, core::CoreError> res) {
                                  busy_ = false;
                                  if (!res)
                                      controller_.show_status("Moon SSO 操作失败，请重试。",
                                                              StatusKind::Error);
                                  refresh_status();
                              });
    } else if (status_ == "signed_out") {
        controller_.run_async(
            [this]() { return controller_.account_api().account_login(); },
            [this](std::expected<std::string, core::CoreError> res) {
                busy_ = false;
                if (!res) {
                    controller_.show_status("Moon SSO 操作失败，请重试。", StatusKind::Error);
                    refresh_status();
                    return;
                }
                if (auto err = controller_.open_sso_url(*res)) {
                    controller_.show_status(*err, StatusKind::Error);
                    controller_.run_async(
                        [this]() { return controller_.account_api().account_cancel(); },
                        [this](std::expected<void, core::CoreError>) { refresh_status(); });
                } else {
                    refresh_status();
                }
            });
    } else {
        busy_ = false;
    }
}

} // namespace moonpassword::ui
