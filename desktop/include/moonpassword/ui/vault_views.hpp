#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <wx/panel.h>
#include <wx/window.h>

#include "moonpassword/core/vault_api.hpp"
#include "moonpassword/logic/models.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/app_controller.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

// ---- Small Vault Dialogs (implemented in vault_dialogs.cpp & vault_backup_dialogs.cpp) ----

[[nodiscard]] std::optional<std::string>
show_password_generator_dialog(wxWindow* parent, AppController& controller,
                               bool initial_passphrase = false);

/// Returns entry ID selected by the user if they clicked an item to jump to it.
[[nodiscard]] std::optional<std::string> show_health_dialog(wxWindow* parent,
                                                            AppController& controller);

void show_change_master_dialog(wxWindow* parent, AppController& controller);
void show_vault_settings_dialog(wxWindow* parent, AppController& controller);

[[nodiscard]] std::optional<logic::VaultCreds>
show_ask_creds_dialog(wxWindow* parent, AppController& controller, std::string_view title,
                      std::string_view prompt, bool require_password = true,
                      bool allow_empty_password = false);

/// Post-vault-creation prompt inviting immediate encrypted export. Returns true if user wants
/// Export.
[[nodiscard]] bool show_created_prompt_dialog(wxWindow* parent, AppController& controller);

void show_backups_dialog(wxWindow* parent, AppController& controller,
                         std::function<void()> on_changed = {});
void show_import_dialog(wxWindow* parent, AppController& controller,
                        std::function<void()> on_changed = {});
void show_export_dialog(wxWindow* parent, AppController& controller);

// ---- Entry Editor (implemented in entry_editor_dialog.cpp) ---------------------

/// Create or edit a vault entry using the 12-category template system.
/// Returns created/updated entry ID on save, or std::nullopt on cancel.
[[nodiscard]] std::optional<std::string>
show_entry_editor_dialog(wxWindow* parent, AppController& controller, std::string_view entry_id,
                         std::string_view initial_kind, std::string_view default_group_id);

// ---- Main Vault Sub-Panels ------------------------------------------------------

class VaultLockPanel final : public wxPanel {
  public:
    VaultLockPanel(wxWindow* parent, AppController& controller,
                   std::function<void()> on_vault_created, std::function<void()> on_vault_unlocked);
    ~VaultLockPanel() override;

    void set_mode(logic::VaultScreen screen);
    void refresh_state();
    void refresh_theme();
    void clear_secrets();

  private:
    void do_create();
    void do_unlock();
    void update_countdown();

    AppController& controller_;
    std::function<void()> on_vault_created_;
    std::function<void()> on_vault_unlocked_;
    logic::VaultScreen mode_{logic::VaultScreen::Locked};
    logic::RateLimitCountdown rate_limit_;
    wxTimer countdown_timer_;
    wxTimer strength_timer_;

    class Impl;
    Impl* impl_{nullptr};
};

[[nodiscard]] AppPagePanel* create_vault_page(wxWindow* parent, AppController& controller);

} // namespace moonpassword::ui
