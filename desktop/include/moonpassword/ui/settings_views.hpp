#pragma once

#include <wx/checkbox.h>
#include <wx/choice.h>

#include "moonpassword/ui/app_controller.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

class AccountSettingsCard final : public CardPanel {
  public:
    AccountSettingsCard(wxWindow* parent, AppController& controller);
    ~AccountSettingsCard() override;

    void refresh_status();

  private:
    void on_action();

    AppController& controller_;
    AppController::ListenerId event_sub_{0};
    wxStaticText* state_lbl_{nullptr};
    wxButton* action_btn_{nullptr};
    std::string status_;
    bool busy_{false};
    int refresh_gen_{0};
};

class VaultSyncSettingsCard final : public CardPanel {
  public:
    VaultSyncSettingsCard(wxWindow* parent, AppController& controller);
    ~VaultSyncSettingsCard() override;

    void refresh_status();

  private:
    void refresh_buttons();
    void wrap_state();
    void start_setup(bool join);
    void start_pair(bool requester);
    void run_sync_call(std::string_view method, std::string_view mode = {},
                       std::string_view key = {});
    void disconnect_sync();

    AppController& controller_;
    AppController::ListenerId event_sub_{0};
    AppController::ListenerId state_sub_{0};
    wxStaticText* state_lbl_{nullptr};
    wxButton* create_btn_{nullptr};
    wxButton* join_btn_{nullptr};
    wxButton* approve_btn_{nullptr};
    wxButton* restore_btn_{nullptr};
    wxButton* sync_btn_{nullptr};
    wxButton* key_btn_{nullptr};
    wxButton* disconnect_btn_{nullptr};
    bool busy_{false};
    bool enabled_{false};
    bool signed_in_{false};
    int refresh_gen_{0};
    wxString raw_state_;
    int last_wrap_w_{0};
};

class SshSettingsCard final : public CardPanel {
  public:
    SshSettingsCard(wxWindow* parent, AppController& controller);
    ~SshSettingsCard() override;

    void refresh_status();

  private:
    void rebuild_env_issues();
    void rebuild_recent_list();
    void wrap_labels();
    void apply_setting(std::string_view key, std::string_view value);
    void run_self_test();
    void fix_git_ssh();
    void undo_git_ssh();
    void fix_windows_agent_service();

    AppController& controller_;
    AppController::ListenerId event_sub_{0};
    AppController::ListenerId state_sub_{0};

    wxStaticText* status_lbl_{nullptr};
    wxCheckBox* enable_chk_{nullptr};
    wxChoice* ttl_choice_{nullptr};
    wxCheckBox* forward_chk_{nullptr};
    wxChoice* notify_choice_{nullptr};
    wxButton* test_btn_{nullptr};
    wxButton* migrate_btn_{nullptr};
    wxButton* import_btn_{nullptr};
    wxButton* gen_btn_{nullptr};

    wxBoxSizer* env_sizer_{nullptr};
    wxBoxSizer* recent_sizer_{nullptr};

    std::vector<logic::SshEnvIssue> env_issues_;
    std::vector<core::SshUse> recent_uses_;
    bool syncing_controls_{false};
    std::vector<ResponsiveLabel> wrap_labels_;
    int last_wrap_w_{0};
};

[[nodiscard]] AppPagePanel* create_settings_page(wxWindow* parent, AppController& controller);

} // namespace moonpassword::ui
