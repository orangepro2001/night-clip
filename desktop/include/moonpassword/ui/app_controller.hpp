#pragma once

#include <atomic>
#include <chrono>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <wx/app.h>
#include <wx/frame.h>
#include <wx/timer.h>

#include "moonpassword/core/account_sync_api.hpp"
#include "moonpassword/core/core_api.hpp"
#include "moonpassword/core/core_client.hpp"
#include "moonpassword/core/core_events.hpp"
#include "moonpassword/core/ssh_api.hpp"
#include "moonpassword/core/vault_api.hpp"
#include "moonpassword/logic/log_file.hpp"
#include "moonpassword/logic/models.hpp"
#include "moonpassword/logic/shell_prefs.hpp"
#include "moonpassword/logic/ssh_logic.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/platform/platform_services.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

class TrayIcon;

enum class MainPage : std::uint8_t { Vault, Settings, Diagnostics };

class AppController final : public wxEvtHandler, public ISensitiveDialogHost {
  public:
    explicit AppController(platform::PlatformBundle platform);
    ~AppController() override;

    AppController(const AppController&) = delete;
    AppController& operator=(const AppController&) = delete;

    void attach_ui(wxFrame* main_frame, TrayIcon* tray);

    [[nodiscard]] bool start(std::string* fatal_title_out = nullptr,
                             std::string* fatal_msg_out = nullptr);
    void shutdown();

    // ---- Background RPC helper (UI thread callback via CallAfter) ----------------
    template <typename WorkFn, typename DoneFn> void run_async(WorkFn&& work, DoneFn&& done) {
        if (shutting_down_.load())
            return;
        auto alive = alive_flag_;
        std::lock_guard lk(workers_mu_);
        prune_finished_workers_locked();
        workers_.emplace_back([work = std::forward<WorkFn>(work), done = std::forward<DoneFn>(done),
                               alive]() mutable {
            auto result = work();
            if (!alive->load())
                return;
            if (wxTheApp) {
                wxTheApp->CallAfter(
                    [done = std::move(done), result = std::move(result), alive]() mutable {
                        if (alive->load()) {
                            done(std::move(result));
                        }
                    });
            }
        });
    }

    // ---- API & State access -----------------------------------------------------
    [[nodiscard]] core::CoreHost& core_host() noexcept { return core_; }
    [[nodiscard]] core::CoreApi& core_api() noexcept { return core_api_; }
    [[nodiscard]] core::VaultApi& vault_api() noexcept { return vault_api_; }
    [[nodiscard]] core::SshApi& ssh_api() noexcept { return ssh_api_; }
    [[nodiscard]] core::AccountSyncApi& account_api() noexcept { return account_api_; }
    [[nodiscard]] platform::PlatformBundle& platform() noexcept { return platform_; }
    [[nodiscard]] const std::filesystem::path& data_dir() const noexcept { return data_dir_; }
    [[nodiscard]] logic::LogFile& log_file() noexcept { return *log_; }

    [[nodiscard]] bool is_core_running() const noexcept {
        return core_started_ && core_.is_running();
    }
    [[nodiscard]] const logic::ShellPrefs& prefs() const noexcept { return prefs_; }
    [[nodiscard]] const logic::VaultStatus& vault_status() const noexcept { return vault_status_; }
    [[nodiscard]] bool is_vault_unlocked() const noexcept { return vault_status_.unlocked; }
    [[nodiscard]] const std::vector<logic::CategorySpec>& categories() const noexcept {
        return categories_;
    }
    [[nodiscard]] const logic::VaultOverview& vault_overview() const noexcept {
        return vault_overview_;
    }
    [[nodiscard]] const logic::SshStatus& ssh_status() const noexcept { return ssh_status_; }
    [[nodiscard]] const logic::UpdateInfo& update_info() const noexcept { return update_info_; }
    [[nodiscard]] const std::string& lock_reason() const noexcept { return lock_reason_; }
    [[nodiscard]] bool unlock_slow_hint() const noexcept { return unlock_slow_hint_; }
    void clear_unlock_slow_hint() noexcept { unlock_slow_hint_ = false; }
    void mark_unlock_elapsed(std::chrono::milliseconds elapsed);
    [[nodiscard]] bool is_update_suppressed() const noexcept;
    [[nodiscard]] bool theme_restart_needed() const noexcept { return theme_restart_needed_; }

    [[nodiscard]] std::optional<std::string> banner_warning() const;
    [[nodiscard]] bool can_close_to_tray() const noexcept { return tray_ != nullptr; }

    // ---- Shell & Vault Actions --------------------------------------------------
    void refresh_all();
    void refresh_vault_status(bool also_overview = true);
    void refresh_categories();
    void refresh_ssh_status();
    void refresh_update_status();

    void lock_vault(std::string_view reason = "user");
    void on_user_activity();
    void dismiss_update();
    void check_for_updates();
    void run_update_action(wxWindow* anchor = nullptr);
    void set_auto_download_update(bool enabled);

    bool copy_sensitive(std::string_view utf8_text, std::string_view label, int clear_after_s = 0);
    bool copy_plain(std::string_view utf8_text, std::string_view toast = {});
    [[nodiscard]] std::optional<std::string> open_web_url(std::string_view url);
    [[nodiscard]] std::optional<std::string> open_sso_url(std::string_view url);

    void set_theme(std::string_view theme_pref, const std::optional<std::string>& accent_pref);
    void set_prevent_capture(bool enabled);
    void set_notifications(bool enabled);
    void set_ssh_notify(std::string_view mode);
    void set_sidebar_open(bool open);
    void set_first_run_done();
    void set_git_ssh_command_set(std::optional<std::string> prev);
    [[nodiscard]] bool is_autostart_enabled() const;
    void set_autostart_enabled(bool enabled);

    void restart_application();
    void show_main_window(std::optional<MainPage> page = std::nullopt);
    void request_exit();

    void show_status(std::string_view msg, StatusKind kind = StatusKind::Info);
    void log_line(std::string_view line);

    // ---- Listeners --------------------------------------------------------------
    using ListenerId = std::size_t;
    ListenerId add_state_listener(std::function<void()> cb);
    void remove_state_listener(ListenerId id);

    ListenerId add_event_listener(std::function<void(const core::CoreEventVariant&)> cb);
    void remove_event_listener(ListenerId id);

    void set_toast_handler(std::function<void(std::string_view, StatusKind)> cb) {
        toast_cb_ = std::move(cb);
    }
    void set_navigate_handler(std::function<void(MainPage)> cb) { nav_cb_ = std::move(cb); }
    void set_theme_handler(std::function<void()> cb) { theme_cb_ = std::move(cb); }
    void set_exit_handler(std::function<void()> cb) { exit_cb_ = std::move(cb); }

    // ---- ISensitiveDialogHost ---------------------------------------------------
    void register_sensitive_dialog(wxDialog* dlg, bool sensitive) override;
    void unregister_sensitive_dialog(wxDialog* dlg) override;
    void apply_privacy_to_window(wxWindow* win, bool sensitive) override;

  private:
    struct TrackedDialog {
        wxDialog* dlg{nullptr};
        bool sensitive{false};
    };

    struct ActiveWorker {
        std::shared_ptr<std::atomic<bool>> done;
        std::jthread thread;
    };

    void handle_core_event(const nlohmann::json& raw_json);
    void handle_vault_locked_ui(std::string_view reason);
    void on_clip_timer(wxTimerEvent&);
    void on_keepalive_timer(wxTimerEvent&);
    void clear_sensitive_clipboard(bool from_lock);
    void update_tray_and_notify();
    void notify_state_listeners();
    void prune_finished_workers_locked();

    platform::PlatformBundle platform_;
    std::filesystem::path data_dir_;
    std::unique_ptr<logic::LogFile> log_;
    logic::ShellPrefs prefs_;
    logic::KeyLoadResult db_key_;

    core::CoreHost core_;
    core::CoreApi core_api_;
    core::VaultApi vault_api_;
    core::SshApi ssh_api_;
    core::AccountSyncApi account_api_;

    bool core_started_{false};
    std::optional<std::string> core_start_error_;

    logic::VaultStatus vault_status_;
    std::vector<logic::CategorySpec> categories_;
    logic::VaultOverview vault_overview_;
    logic::SshStatus ssh_status_;
    logic::UpdateInfo update_info_;
    std::string dismissed_update_key_;
    std::string lock_reason_;
    bool unlock_slow_hint_{false};
    bool theme_restart_needed_{false};

    logic::ClipboardClearGuard clip_guard_;
    std::chrono::steady_clock::time_point clip_deadline_{};
    logic::SshNotifier ssh_notifier_;
    std::chrono::steady_clock::time_point last_activity_;
    std::chrono::steady_clock::time_point last_touch_;

    wxTimer clip_timer_;
    wxTimer keepalive_timer_;

    wxFrame* main_frame_{nullptr};
    TrayIcon* tray_{nullptr};
    std::vector<TrackedDialog> tracked_dialogs_;

    std::atomic<bool> shutting_down_{false};
    std::shared_ptr<std::atomic<bool>> alive_flag_{std::make_shared<std::atomic<bool>>(true)};
    std::mutex workers_mu_;
    std::vector<std::jthread> workers_;

    std::size_t next_listener_id_{1};
    std::vector<std::pair<ListenerId, std::function<void()>>> state_listeners_;
    std::vector<std::pair<ListenerId, std::function<void(const core::CoreEventVariant&)>>>
        event_listeners_;
    std::function<void(std::string_view, StatusKind)> toast_cb_;
    std::function<void(MainPage)> nav_cb_;
    std::function<void()> theme_cb_;
    std::function<void()> exit_cb_;
};

} // namespace moonpassword::ui
