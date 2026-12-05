#include "moonpassword/ui/settings_views.hpp"

#include <cctype>
#include <variant>

#include <wx/sizer.h>
#include <wx/timer.h>
#include <wx/wrapsizer.h>

#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui {

namespace {

std::string sync_error_text(std::string_view code) {
    if (code == "SYNC_SIGN_IN")
        return "请重新登录 Moon SSO。";
    if (code == "SYNC_ACCOUNT")
        return "此密码库已连接到另一 Moon SSO 账号。";
    if (code == "SYNC_EXISTS")
        return "该账号已有云端库，请使用 6 位码连接。";
    if (code == "SYNC_KEY")
        return "同步密钥无法解密云端密码库。";
    if (code == "SYNC_MISSING")
        return "没有找到此账号的云端密码库。";
    if (code == "SYNC_CONFLICT")
        return "其他设备刚更新了密码库，将自动重试。";
    if (code == "SYNC_DATA")
        return "云端密码库格式错误或超出大小限制。";
    if (code == "VAULT_LOCKED")
        return "解锁密码库后同步。";
    if (code == "PAIR_MISSING")
        return "没有等待中的配对。请先在新设备发起连接。";
    if (code == "PAIR_BUSY")
        return "近期已有配对请求，请等它的有效期结束后再试。";
    if (code == "PAIR_INVALID" || code == "PAIR_STATE")
        return "配对已失效，请重新发起。";
    if (code == "PAIR_CONFIRM")
        return "核对当前两台设备的 6 位码后再批准。";
    return "同步暂时失败，连接后将自动重试。";
}

class PairDialog final : public VaultDialogBase {
  public:
    PairDialog(wxWindow* parent, AppController& controller, bool requester)
        : VaultDialogBase(parent, &controller,
                          wx_str(requester ? "用 6 位码连接" : "核对并批准新设备"), wxSize(480, -1),
                          true),
          controller_(controller), requester_(requester), timer_(this) {
        auto* root = root_sizer();
        note_lbl_ = make_muted_label(this, "正在连接…", 430);
        root->Add(note_lbl_, 0, wxEXPAND | wxBOTTOM, 10);

        code_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
        code_lbl_->SetFont(ThemeManager::instance().mono_font(12, true));
        code_lbl_->SetForegroundColour(theme().accent);
        root->Add(code_lbl_, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 14);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_row->AddStretchSpacer();
        auto* cancel_btn = make_secondary_button(this, "取消配对", wxID_CANCEL);
        approve_btn_ = make_primary_button(this, "两台设备上的码一致，批准");
        approve_btn_->Show(!requester_);
        approve_btn_->Enable(false);
        btn_row->Add(cancel_btn, 0, wxRIGHT, 8);
        btn_row->Add(approve_btn_, 0);
        root->Add(btn_row, 0, wxEXPAND);

        Bind(wxEVT_TIMER, [this](wxTimerEvent&) { step("sync.pair_status"); });
        approve_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { step("sync.pair_approve"); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& ev) {
            closed_ = true;
            timer_.Stop();
            ev.Skip();
        });

        finish_layout(true);
        step(requester_ ? "sync.pair_start" : "sync.pair_prepare");
    }

    ~PairDialog() override {
        closed_ = true;
        timer_.Stop();
        if (!complete_ && controller_.is_core_running()) {
            controller_.run_async([this]() { return controller_.account_api().sync_pair_cancel(); },
                                  [](std::expected<void, core::CoreError>) {});
        }
    }

  private:
    void step(std::string_view method_sv) {
        const std::string method(method_sv);
        if (closed_ || complete_ || in_flight_)
            return;
        in_flight_ = true;
        approve_btn_->Enable(false);
        const std::string code_arg = compare_code_;
        controller_.run_async(
            [this, method, code_arg]() {
                if (method == "sync.pair_start")
                    return controller_.account_api().sync_pair_start();
                if (method == "sync.pair_prepare") {
                    return controller_.account_api().sync_pair_prepare();
                }
                if (method == "sync.pair_approve") {
                    return controller_.account_api().sync_pair_approve(code_arg);
                }
                return controller_.account_api().sync_pair_status();
            },
            [this, method](std::expected<logic::PairStatus, core::CoreError> res) {
                in_flight_ = false;
                if (closed_)
                    return;
                if (!res) {
                    code_lbl_->SetLabel(wxEmptyString);
                    note_lbl_->SetLabel(wx_str(sync_error_text(res.error().code)));
                    if (method != "sync.pair_status" || res.error().code != "SYNC_NETWORK") {
                        timer_.Stop();
                    }
                    finish_layout(true);
                    return;
                }
                const auto& ps = *res;
                compare_code_ = ps.code;
                code_lbl_->SetLabel(wx_str(ps.code));
                if (ps.state == "connected" || ps.state == "sent") {
                    complete_ = true;
                    timer_.Stop();
                    controller_.show_status(ps.state == "connected" ? "已连接云端密码库。"
                                                                    : "已批准新设备。",
                                            StatusKind::Success);
                    EndModal(wxID_OK);
                    return;
                }
                if (ps.state == "expired" || ps.state == "cancelled" || ps.state == "idle") {
                    timer_.Stop();
                    note_lbl_->SetLabel("配对已取消或过期。关闭后可重新发起。");
                    finish_layout(true);
                    return;
                }
                if (ps.state == "compare") {
                    note_lbl_->SetLabel(wx_str(requester_
                                                   ? "请在旧设备上核对这 6 位码并批准。"
                                                   : ("核对新设备「" + ps.device +
                                                      "」上显示的 6 位码。只有完全一致才批准。")));
                } else {
                    note_lbl_->SetLabel(
                        wx_str(requester_ ? "请在旧设备打开同步设置，点击「核对并批准新设备」。"
                                          : ("正在等待新设备「" + ps.device + "」显示 6 位码。")));
                }
                approve_btn_->Enable(!requester_ && ps.state == "compare");
                if (!timer_.IsRunning())
                    timer_.Start(2000);
                finish_layout(true);
            });
    }

    AppController& controller_;
    bool requester_{false};
    wxTimer timer_;
    wxStaticText* note_lbl_{nullptr};
    wxStaticText* code_lbl_{nullptr};
    wxButton* approve_btn_{nullptr};
    std::string compare_code_;
    bool closed_{false};
    bool complete_{false};
    bool in_flight_{false};
};

} // namespace

VaultSyncSettingsCard::VaultSyncSettingsCard(wxWindow* parent, AppController& controller)
    : CardPanel(parent, "密码库自动同步",
                "解锁时自动同步加密库。添加设备时，用同一 Moon SSO 账号登录并核对 6 位码。"),
      controller_(controller) {
    state_lbl_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
    state_lbl_->SetMinSize(wxSize(0, -1));
    body_sizer()->Add(state_lbl_, 0, wxEXPAND | wxBOTTOM, 12);

    auto* actions = new wxWrapSizer(wxHORIZONTAL);
    create_btn_ = make_primary_button(this, "创建云端密码库");
    join_btn_ = make_secondary_button(this, "用 6 位码连接");
    approve_btn_ = make_secondary_button(this, "核对并批准新设备");
    restore_btn_ = make_secondary_button(this, "使用应急恢复密钥");
    sync_btn_ = make_primary_button(this, "立即同步");
    key_btn_ = make_secondary_button(this, "复制应急恢复密钥");
    disconnect_btn_ = make_danger_button(this, "断开此设备");

    for (wxButton* b : {create_btn_, join_btn_, approve_btn_, sync_btn_, restore_btn_, key_btn_,
                        disconnect_btn_}) {
        actions->Add(b, 0, wxRIGHT | wxBOTTOM, 8);
    }
    body_sizer()->Add(actions, 0, wxEXPAND);

    create_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { start_setup(false); });
    join_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { start_pair(true); });
    approve_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { start_pair(false); });
    restore_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { start_setup(true); });
    sync_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { run_sync_call("sync.now"); });
    key_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { run_sync_call("sync.recovery_key"); });
    disconnect_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { disconnect_sync(); });

    event_sub_ = controller_.add_event_listener([this](const core::CoreEventVariant& ev) {
        if (std::holds_alternative<core::CoreStartedEvent>(ev) ||
            std::holds_alternative<core::AccountChangedEvent>(ev) ||
            std::holds_alternative<core::SyncChangedEvent>(ev)) {
            refresh_status();
        }
    });
    state_sub_ = controller_.add_state_listener([this]() { refresh_buttons(); });
    Bind(wxEVT_SHOW, [this](wxShowEvent& ev) {
        if (ev.IsShown())
            refresh_status();
        ev.Skip();
    });
    Bind(wxEVT_SIZE, [this](wxSizeEvent& ev) {
        ev.Skip();
        wrap_state();
    });

    refresh_buttons();
    refresh_status();
}

void VaultSyncSettingsCard::wrap_state() {
    if (raw_state_.IsEmpty() || !state_lbl_)
        return;
    const int cw = GetClientSize().GetWidth();
    if (cw < 120 || cw == last_wrap_w_)
        return;
    last_wrap_w_ = cw;
    state_lbl_->SetLabel(wrap_text_to_width(state_lbl_, raw_state_, std::max(100, cw - 38)));
    state_lbl_->SetMinSize(wxSize(0, -1));
    Layout();
}

VaultSyncSettingsCard::~VaultSyncSettingsCard() {
    if (event_sub_ != 0)
        controller_.remove_event_listener(event_sub_);
    if (state_sub_ != 0)
        controller_.remove_state_listener(state_sub_);
}

void VaultSyncSettingsCard::refresh_status() {
    if (!controller_.is_core_running()) {
        raw_state_ = "无法读取同步状态。";
        last_wrap_w_ = 0;
        state_lbl_->SetLabel(raw_state_);
        wrap_state();
        refresh_buttons();
        return;
    }
    const int gen = ++refresh_gen_;
    controller_.run_async(
        [this]() {
            struct Res {
                std::expected<logic::AccountStatus, core::CoreError> account;
                std::expected<logic::SyncStatus, core::CoreError> sync;
            };
            return Res{controller_.account_api().account_status(),
                       controller_.account_api().sync_status()};
        },
        [this, gen](auto res) {
            if (gen != refresh_gen_)
                return;
            if (!res.account || !res.sync) {
                raw_state_ = "无法读取同步状态。";
                last_wrap_w_ = 0;
                state_lbl_->SetLabel(raw_state_);
                wrap_state();
                refresh_buttons();
                return;
            }
            signed_in_ = (res.account->state == "signed_in");
            enabled_ = res.sync->enabled;
            std::string txt;
            if (!signed_in_) {
                txt = "请先登录 Moon SSO。";
            } else if (!controller_.is_vault_unlocked()) {
                txt = "解锁密码库后同步。";
            } else if (!res.sync->error.empty()) {
                txt = sync_error_text(res.sync->error);
            } else if (!enabled_) {
                txt = "还未连接云端密码库。";
            } else if (res.sync->last_sync == 0) {
                txt = "已连接，等待首次同步。";
            } else {
                txt = "上次同步 " + logic::format_local_datetime(res.sync->last_sync);
            }
            raw_state_ = wx_str(txt);
            last_wrap_w_ = 0;
            state_lbl_->SetLabel(raw_state_);
            wrap_state();
            refresh_buttons();
        });
}

void VaultSyncSettingsCard::refresh_buttons() {
    const bool unlocked = controller_.is_vault_unlocked();
    create_btn_->Show(!enabled_);
    join_btn_->Show(!enabled_);
    restore_btn_->Show(!enabled_);
    approve_btn_->Show(enabled_);
    sync_btn_->Show(enabled_);
    key_btn_->Show(enabled_);
    disconnect_btn_->Show(enabled_);

    const bool ready = !busy_ && signed_in_ && unlocked;
    create_btn_->Enable(ready);
    join_btn_->Enable(ready);
    restore_btn_->Enable(ready);
    approve_btn_->Enable(ready);
    sync_btn_->Enable(ready);
    key_btn_->Enable(!busy_ && unlocked);
    disconnect_btn_->Enable(!busy_);
    Layout();
}

void VaultSyncSettingsCard::start_setup(bool join) {
    std::string key;
    if (join) {
        auto entered = prompt_text_dialog(
            this, &controller_, "使用应急恢复密钥",
            "无法使用旧设备时，粘贴备份的应急恢复密钥。云端库会与本机库合并。", "", "连接并合并",
            [](std::string_view v) -> std::optional<std::string> {
                std::string s(v);
                while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
                    s.erase(s.begin());
                }
                while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
                    s.pop_back();
                }
                if (s.empty())
                    return std::nullopt;
                return s;
            },
            "请输入应急恢复密钥。");
        if (!entered)
            return;
        key = std::move(*entered);
    }
    run_sync_call("sync.enable", join ? "join" : "create", key);
}

void VaultSyncSettingsCard::start_pair(bool requester) {
    if (busy_)
        return;
    busy_ = true;
    refresh_buttons();
    PairDialog dlg(this, controller_, requester);
    dlg.ShowModal();
    busy_ = false;
    refresh_status();
}

void VaultSyncSettingsCard::disconnect_sync() {
    if (confirm_dialog(this, &controller_, "断开此设备",
                       "停止这台设备的自动同步。云端和本机密码库都会保留。", "断开", false)) {
        run_sync_call("sync.disconnect");
    }
}

void VaultSyncSettingsCard::run_sync_call(std::string_view method, std::string_view mode,
                                          std::string_view key) {
    if (busy_ || !controller_.is_core_running())
        return;
    busy_ = true;
    refresh_buttons();
    const std::string m(method);
    const std::string md(mode);
    std::string k(key);
    controller_.run_async(
        [this, m, md, k]() -> std::expected<std::string, core::CoreError> {
            if (m == "sync.now") {
                auto r = controller_.account_api().sync_now();
                if (!r)
                    return std::unexpected(r.error());
                return std::string{};
            }
            if (m == "sync.disconnect") {
                auto r = controller_.account_api().sync_disconnect();
                if (!r)
                    return std::unexpected(r.error());
                return std::string{};
            }
            if (m == "sync.recovery_key") {
                return controller_.account_api().sync_recovery_key();
            }
            return controller_.account_api().sync_enable(md, k);
        },
        [this, m](std::expected<std::string, core::CoreError> res) {
            busy_ = false;
            if (!res) {
                controller_.show_status(sync_error_text(res.error().code), StatusKind::Error);
            } else if (m == "sync.recovery_key" && controller_.is_vault_unlocked()) {
                controller_.copy_sensitive(*res, "应急恢复密钥", 30);
            } else if (m == "sync.enable") {
                controller_.show_status("已连接。可备份应急恢复密钥。", StatusKind::Success);
            }
            refresh_status();
        });
}

} // namespace moonpassword::ui
