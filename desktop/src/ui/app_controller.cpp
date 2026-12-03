#include "moonpassword/ui/app_controller.hpp"

#include <algorithm>
#include <cstdlib>
#include <variant>

#include <wx/utils.h>

#include "moonpassword/logic/app_launch.hpp"
#include "moonpassword/logic/build_info.hpp"
#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/update_applier.hpp"
#include "moonpassword/logic/update_view.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/tray_icon.hpp"

namespace moonpassword::ui {

namespace {

constexpr int kClipCheckIntervalMs = 500;
constexpr int kKeepaliveIntervalMs = 15000;

} // namespace

AppController::AppController(platform::PlatformBundle platform)
    : platform_(std::move(platform)), data_dir_(logic::resolve_data_dir()),
      log_(std::make_unique<logic::LogFile>(data_dir_ / "shell.log")), core_api_(core_),
      vault_api_(core_), ssh_api_(core_), account_api_(core_),
      last_activity_(std::chrono::steady_clock::now()),
      last_touch_(std::chrono::steady_clock::now()), clip_timer_(this), keepalive_timer_(this) {
    prefs_ = logic::ShellPrefs::load(data_dir_);
    ssh_notifier_.set_mode(prefs_.ssh_notify);
    ThemeManager::instance().configure(prefs_.theme, prefs_.accent);

    Bind(wxEVT_TIMER, &AppController::on_clip_timer, this, clip_timer_.GetId());
    Bind(wxEVT_TIMER, &AppController::on_keepalive_timer, this, keepalive_timer_.GetId());
}

AppController::~AppController() { shutdown(); }

void AppController::attach_ui(wxFrame* main_frame, TrayIcon* tray) {
    main_frame_ = main_frame;
    tray_ = tray;
    apply_privacy_to_window(main_frame_, false);
    update_tray_and_notify();
}

bool AppController::start(std::string* fatal_title_out, std::string* fatal_msg_out) {
    std::error_code ec;
    std::filesystem::create_directories(data_dir_, ec);

    logic::UpdateApplier::cleanup(data_dir_ / "updates",
                                  platform_.system->current_executable_path().parent_path());

    logic::DpapiKeyStore key_store(*platform_.key_protector);
    auto key_res = key_store.load_or_create(data_dir_);
    if (!key_res) {
        log_line("DPAPI key error: " + key_res.error());
        if (fatal_title_out)
            *fatal_title_out = std::string(logic::strings::kKeyCorruptTitle);
        if (fatal_msg_out)
            *fatal_msg_out = logic::strings::key_corrupt_text(key_res.error());
        return false;
    }
    db_key_ = std::move(*key_res);
    if (db_key_.warning) {
        log_line("DB key warning: " + *db_key_.warning);
    }

    core_.set_event_callback([this](const nlohmann::json& ev) {
        if (!alive_flag_->load() || !wxTheApp)
            return;
        wxTheApp->CallAfter([this, ev, alive = alive_flag_]() {
            if (alive->load()) {
                handle_core_event(ev);
            }
        });
    });

    const std::filesystem::path exe_dir = platform_.system->current_executable_path().parent_path();
    const std::filesystem::path dll_near_exe = exe_dir / "moonpassword_core.dll";
    std::string lib_path =
        std::filesystem::exists(dll_near_exe, ec) ? dll_near_exe.string() : std::string{};

    nlohmann::json cfg = {
        {"data_dir", data_dir_.string()},
        {"db_key_b64", db_key_.key_base64},
        {"device_name", platform_.system->device_name()},
        {"platform", "windows"},
        {"app_version_code", logic::build_info::kVersionCode},
        {"app_version_name", std::string(logic::build_info::kVersionName)},
        {"update_url", std::string(logic::build_info::kUpdateUrl)},
    };
    const std::filesystem::path ssh_host_near_exe = exe_dir / "moonpassword-ssh-agent.exe";
    if (std::filesystem::exists(ssh_host_near_exe, ec)) {
        cfg["ssh_agent_host_path"] = ssh_host_near_exe.string();
    }

    auto start_res = core_.start(cfg, lib_path);
    db_key_.wipe();

    if (!start_res) {
        core_start_error_ = start_res.error().message;
        log_line("Core start failed: [" + start_res.error().code + "] " +
                 start_res.error().message);
        if (start_res.error().code == "CORE_MISSING") {
            if (fatal_title_out)
                *fatal_title_out = std::string(logic::strings::kStartupFailedTitle);
            if (fatal_msg_out)
                *fatal_msg_out = std::string(logic::strings::kCoreMissingText);
            return false;
        }
        // Core failure is surfaced cleanly via BannerBar & DiagnosticsPage.
    } else {
        core_started_ = true;
        refresh_all();
    }

    if (platform_.session_watcher) {
        platform_.session_watcher->start([this](logic::LockTrigger trigger) {
            if (!alive_flag_->load() || !wxTheApp)
                return;
            if (!logic::lock_policy::should_lock(trigger))
                return;
            const auto reason = std::string(logic::lock_policy::reason(trigger));
            wxTheApp->CallAfter([this, reason, alive = alive_flag_]() {
                if (alive->load()) {
                    lock_vault(reason);
                }
            });
        });
    }

    keepalive_timer_.Start(kKeepaliveIntervalMs);
    return true;
}

void AppController::shutdown() {
    if (shutting_down_.exchange(true))
        return;
    alive_flag_->store(false);

    clip_timer_.Stop();
    keepalive_timer_.Stop();
    clear_sensitive_clipboard(true);

    if (platform_.session_watcher) {
        platform_.session_watcher->stop();
    }

    core_.shutdown();
    core_started_ = false;

    std::vector<std::jthread> pending;
    {
        std::lock_guard lk(workers_mu_);
        pending = std::move(workers_);
    }
    for (auto& t : pending) {
        if (t.joinable())
            t.join();
    }
    db_key_.wipe();
}

void AppController::prune_finished_workers_locked() {
    // Wait on any already-excessive workers; keep vector bounded cleanly.
    if (workers_.size() > 24) {
        std::vector<std::jthread> old = std::move(workers_);
        workers_.clear();
        for (auto& t : old) {
            if (t.joinable())
                t.join();
        }
    }
}

std::optional<std::string> AppController::banner_warning() const {
    if (!is_core_running()) {
        return std::string(logic::strings::kCoreNotRunningBanner);
    }
    if (db_key_.warning) {
        return db_key_.warning;
    }
    return std::nullopt;
}

bool AppController::is_update_suppressed() const noexcept {
    const std::string key = update_info_.state + ":" + update_info_.latest_name;
    return !dismissed_update_key_.empty() && key == dismissed_update_key_;
}

void AppController::mark_unlock_elapsed(std::chrono::milliseconds elapsed) {
    if (elapsed > std::chrono::seconds(4)) {
        unlock_slow_hint_ = true;
    }
}

void AppController::refresh_all() {
    if (!is_core_running())
        return;
    refresh_categories();
    refresh_vault_status(true);
    refresh_ssh_status();
    refresh_update_status();
}

void AppController::refresh_categories() {
    if (!is_core_running())
        return;
    run_async([this]() { return vault_api_.categories(); },
              [this](std::expected<std::vector<logic::CategorySpec>, core::CoreError> res) {
                  if (res) {
                      categories_ = std::move(*res);
                      notify_state_listeners();
                  }
              });
}

void AppController::refresh_vault_status(bool also_overview) {
    if (!is_core_running())
        return;
    run_async(
        [this, also_overview]() {
            struct Bundle {
                std::expected<logic::VaultStatus, core::CoreError> status;
                std::optional<logic::VaultOverview> overview;
            } out;
            out.status = vault_api_.status();
            if (also_overview && out.status && out.status->unlocked) {
                if (auto ov = vault_api_.overview()) {
                    out.overview = std::move(*ov);
                }
            }
            return out;
        },
        [this](auto res) {
            if (res.status) {
                const bool was_unlocked = vault_status_.unlocked;
                vault_status_ = *res.status;
                if (vault_status_.unlocked) {
                    lock_reason_.clear();
                } else if (was_unlocked && !vault_status_.unlocked) {
                    clear_sensitive_clipboard(true);
                }
                if (res.overview) {
                    vault_overview_ = *res.overview;
                } else if (!vault_status_.unlocked) {
                    vault_overview_ = logic::VaultOverview{};
                }
                apply_privacy_to_window(main_frame_, false);
                update_tray_and_notify();
                notify_state_listeners();
            }
        });
}

void AppController::refresh_ssh_status() {
    if (!is_core_running())
        return;
    run_async([this]() { return ssh_api_.status(); },
              [this](std::expected<logic::SshStatus, core::CoreError> res) {
                  if (res) {
                      ssh_status_ = std::move(*res);
                      update_tray_and_notify();
                      notify_state_listeners();
                  }
              });
}

void AppController::refresh_update_status() {
    if (!is_core_running())
        return;
    run_async(
        [this]() -> std::optional<logic::UpdateInfo> {
            auto r = core_api_.update_status();
            if (!r)
                return std::nullopt;
            return logic::UpdateInfo::from_json(*r);
        },
        [this](std::optional<logic::UpdateInfo> res) {
            if (res) {
                update_info_ = std::move(*res);
                notify_state_listeners();
            }
        });
}

void AppController::lock_vault(std::string_view reason) {
    if (!is_core_running())
        return;
    const std::string r(reason);
    clear_sensitive_clipboard(true);
    run_async([this, r]() { return vault_api_.lock(r); },
              [this, r](std::expected<void, core::CoreError> res) {
                  if (res) {
                      handle_vault_locked_ui(r);
                  }
              });
}

void AppController::on_user_activity() { last_activity_ = std::chrono::steady_clock::now(); }

void AppController::dismiss_update() {
    dismissed_update_key_ = update_info_.state + ":" + update_info_.latest_name;
    notify_state_listeners();
}

void AppController::check_for_updates() {
    if (!is_core_running())
        return;
    show_status(logic::strings::kUpdateChecking, StatusKind::Info);
    run_async([this]() { return core_api_.update_check(); },
              [this](std::expected<void, core::CoreError> res) {
                  if (!res) {
                      show_status(logic::error_for_code(res.error().code), StatusKind::Error);
                  }
                  refresh_update_status();
              });
}

void AppController::run_update_action(wxWindow* anchor) {
    if (!is_core_running())
        return;
    const auto action = update_info_.button_action();
    if (action == logic::UpdateInfo::Action::Check) {
        check_for_updates();
        return;
    }
    if (action == logic::UpdateInfo::Action::Download) {
        run_async([this]() { return core_api_.update_download(); },
                  [this](std::expected<void, core::CoreError> res) {
                      if (!res) {
                          show_status(logic::error_for_code(res.error().code), StatusKind::Error);
                      }
                      refresh_update_status();
                  });
        return;
    }
    if (action == logic::UpdateInfo::Action::Install) {
        if (update_info_.ready_path.empty())
            return;
        const std::filesystem::path staging_root = data_dir_ / "updates";
        auto staged = logic::UpdateApplier::stage(std::filesystem::path(update_info_.ready_path),
                                                  staging_root);
        if (!staged) {
            alert_dialog(anchor ? anchor : main_frame_, logic::strings::kUpdatePrepareFailedTitle,
                         logic::strings::update_prepare_failed(staged.error()), true);
            return;
        }
        const std::filesystem::path helper_exe = *staged / logic::UpdateApplier::kExeName;
        const std::filesystem::path target_dir =
            platform_.system->current_executable_path().parent_path();
        const unsigned long pid = wxGetProcessId();
        std::vector<std::string> args = {
            std::string(logic::UpdateApplier::kApplyFlag),
            "--pid",
            std::to_string(pid),
            "--target",
            target_dir.string(),
        };
        if (!platform_.system->launch_process(helper_exe, args, target_dir)) {
            alert_dialog(anchor ? anchor : main_frame_, logic::strings::kUpdatePrepareFailedTitle,
                         logic::strings::update_prepare_failed("launch failed"), true);
            return;
        }
        request_exit();
    }
}

void AppController::set_auto_download_update(bool enabled) {
    if (!is_core_running())
        return;
    run_async([this, enabled]() { return core_api_.update_config_auto(enabled); },
              [this](std::expected<void, core::CoreError>) { refresh_update_status(); });
}

bool AppController::copy_sensitive(std::string_view utf8_text, std::string_view label,
                                   int clear_after_s) {
    const std::string crlf = logic::to_clipboard_crlf(utf8_text);
    if (!platform_.clipboard->write_text(crlf, true)) {
        show_status(logic::strings::kClipboardCopyFailed, StatusKind::Error);
        return false;
    }
    const int effective_s = clear_after_s > 0 ? clear_after_s : vault_status_.clip_clear_s;
    const auto seq = platform_.clipboard->sequence_number();
    clip_guard_.arm(seq, effective_s);
    clip_timer_.Stop();
    if (effective_s > 0) {
        clip_deadline_ = std::chrono::steady_clock::now() + std::chrono::seconds(effective_s);
        clip_timer_.Start(kClipCheckIntervalMs);
    }
    show_status(logic::strings::copied(label, effective_s), StatusKind::Success);
    return true;
}

bool AppController::copy_plain(std::string_view utf8_text, std::string_view toast) {
    const std::string crlf = logic::to_clipboard_crlf(utf8_text);
    if (!platform_.clipboard->write_text(crlf, false)) {
        show_status(logic::strings::kClipboardCopyFailed, StatusKind::Error);
        return false;
    }
    clip_guard_.disarm();
    clip_timer_.Stop();
    show_status(toast.empty() ? logic::strings::kCopiedPlain : toast, StatusKind::Success);
    return true;
}

std::optional<std::string> AppController::open_web_url(std::string_view url) {
    if (!logic::is_safe_web_url(url)) {
        return std::string(logic::strings::kUrlNotOpened);
    }
    if (!platform_.system->open_url(url)) {
        return std::string(logic::strings::kUrlNotOpened);
    }
    return std::nullopt;
}

std::optional<std::string> AppController::open_sso_url(std::string_view url) {
    if (!logic::is_safe_moon_sso_url(url)) {
        return std::string("无法打开 Moon SSO 授权页。");
    }
    if (!platform_.system->open_url(url)) {
        return std::string("无法打开 Moon SSO 授权页。");
    }
    return std::nullopt;
}

void AppController::set_theme(std::string_view theme_pref,
                              const std::optional<std::string>& accent_pref) {
    const std::string norm = logic::ShellPrefs::normalize_theme(theme_pref);
    const bool mode_changed = (prefs_.theme != norm);
    prefs_.theme = norm;
    prefs_.accent = accent_pref ? logic::ShellPrefs::normalize_accent(*accent_pref) : std::nullopt;
    prefs_.save(data_dir_);
    ThemeManager::instance().configure(prefs_.theme, prefs_.accent);
    if (mode_changed) {
        theme_restart_needed_ = true;
    }
    if (theme_cb_)
        theme_cb_();
    notify_state_listeners();
}

void AppController::set_prevent_capture(bool enabled) {
    prefs_.prevent_capture = enabled;
    prefs_.save(data_dir_);
    apply_privacy_to_window(main_frame_, false);
    for (const auto& d : tracked_dialogs_) {
        apply_privacy_to_window(d.dlg, d.sensitive);
    }
    notify_state_listeners();
}

void AppController::set_notifications(bool enabled) {
    prefs_.notifications = enabled;
    prefs_.save(data_dir_);
    notify_state_listeners();
}

void AppController::set_ssh_notify(std::string_view mode) {
    prefs_.ssh_notify = logic::ShellPrefs::normalize_ssh_notify(mode);
    prefs_.save(data_dir_);
    ssh_notifier_.set_mode(prefs_.ssh_notify);
    notify_state_listeners();
}

void AppController::set_sidebar_open(bool open) {
    prefs_.sidebar_open = open;
    prefs_.save(data_dir_);
}

void AppController::set_first_run_done() {
    if (prefs_.first_run_done)
        return;
    prefs_.first_run_done = true;
    prefs_.save(data_dir_);
}

void AppController::set_git_ssh_command_set(std::optional<std::string> prev) {
    prefs_.git_ssh_command_set = std::move(prev);
    prefs_.save(data_dir_);
    notify_state_listeners();
}

bool AppController::is_autostart_enabled() const {
    return platform_.auto_start->is_enabled(platform_.system->current_executable_path());
}

void AppController::set_autostart_enabled(bool enabled) {
    if (!platform_.auto_start->set_enabled(platform_.system->current_executable_path(), enabled)) {
        show_status(logic::strings::kApplyFailed, StatusKind::Error);
    }
    notify_state_listeners();
}

void AppController::restart_application() {
    const auto exe = platform_.system->current_executable_path();
    std::vector<std::string> args;
    if (platform_.system->launch_process(exe, args, exe.parent_path())) {
        request_exit();
    }
}

void AppController::show_main_window(std::optional<MainPage> page) {
    if (main_frame_) {
        if (main_frame_->IsIconized()) {
            main_frame_->Iconize(false);
        }
        main_frame_->Show(true);
        main_frame_->Raise();
    }
    if (page && nav_cb_) {
        nav_cb_(*page);
    }
}

void AppController::request_exit() {
    if (exit_cb_) {
        exit_cb_();
    } else if (main_frame_) {
        main_frame_->Destroy();
    }
}

void AppController::show_status(std::string_view msg, StatusKind kind) {
    if (toast_cb_) {
        toast_cb_(msg, kind);
    }
}

void AppController::log_line(std::string_view line) {
    if (log_) {
        log_->write(line);
    }
}

AppController::ListenerId AppController::add_state_listener(std::function<void()> cb) {
    const ListenerId id = next_listener_id_++;
    state_listeners_.emplace_back(id, std::move(cb));
    return id;
}

void AppController::remove_state_listener(ListenerId id) {
    std::erase_if(state_listeners_, [id](const auto& item) { return item.first == id; });
}

AppController::ListenerId
AppController::add_event_listener(std::function<void(const core::CoreEventVariant&)> cb) {
    const ListenerId id = next_listener_id_++;
    event_listeners_.emplace_back(id, std::move(cb));
    return id;
}

void AppController::remove_event_listener(ListenerId id) {
    std::erase_if(event_listeners_, [id](const auto& item) { return item.first == id; });
}

void AppController::register_sensitive_dialog(wxDialog* dlg, bool sensitive) {
    if (!dlg)
        return;
    tracked_dialogs_.push_back({dlg, sensitive});
}

void AppController::unregister_sensitive_dialog(wxDialog* dlg) {
    std::erase_if(tracked_dialogs_, [dlg](const TrackedDialog& d) { return d.dlg == dlg; });
}

void AppController::apply_privacy_to_window(wxWindow* win, bool sensitive) {
    if (!win || !platform_.display_privacy)
        return;
    const bool exclude = prefs_.prevent_capture && (sensitive || vault_status_.unlocked);
    (void)platform_.display_privacy->set_exclude_from_capture(win->GetHandle(), exclude);
}

void AppController::handle_core_event(const nlohmann::json& raw_json) {
    const auto parsed = core::parse_core_event(raw_json);
    const auto& ev = parsed.payload;

    if (std::holds_alternative<core::CoreStartedEvent>(ev)) {
        core_started_ = true;
        refresh_all();
    } else if (const auto* locked = std::get_if<core::VaultLockedEvent>(&ev)) {
        handle_vault_locked_ui(locked->reason);
    } else if (std::holds_alternative<core::VaultChangedEvent>(ev)) {
        refresh_vault_status(true);
    } else if (std::holds_alternative<core::UpdateEvent>(ev)) {
        refresh_update_status();
    } else if (const auto* ssh_used = std::get_if<core::SshUsedEvent>(&ev)) {
        if (prefs_.notifications && tray_) {
            if (auto msg = ssh_notifier_.on_use(ssh_used->use)) {
                tray_->notify(msg->first, msg->second, ssh_used->type == "ssh.refused");
            }
        }
    } else if (const auto* ssh_needed = std::get_if<core::SshKeysNeededEvent>(&ev)) {
        if (prefs_.notifications && tray_) {
            if (auto msg = ssh_notifier_.on_keys_needed(ssh_needed->client)) {
                tray_->notify(msg->first, msg->second, true);
            }
        }
        if (main_frame_) {
            platform_.system->flash_taskbar(main_frame_->GetHandle());
        }
    } else if (std::holds_alternative<core::SshKeysEvent>(ev) ||
               std::holds_alternative<core::SshAgentEvent>(ev)) {
        refresh_ssh_status();
    }

    auto listeners = event_listeners_;
    for (const auto& [_, fn] : listeners) {
        if (fn)
            fn(ev);
    }
}

void AppController::handle_vault_locked_ui(std::string_view reason) {
    lock_reason_ = std::string(reason);
    vault_status_.unlocked = false;
    vault_overview_ = logic::VaultOverview{};
    clear_sensitive_clipboard(true);

    // Snapshot & close all tracked sensitive dialogs immediately on lock.
    std::vector<wxDialog*> to_close;
    for (const auto& t : tracked_dialogs_) {
        if (t.sensitive && t.dlg) {
            to_close.push_back(t.dlg);
        }
    }
    for (wxDialog* d : to_close) {
        if (auto* base = dynamic_cast<VaultDialogBase*>(d)) {
            base->close_for_lock();
        } else {
            d->EndModal(wxID_CANCEL);
        }
    }

    apply_privacy_to_window(main_frame_, false);
    update_tray_and_notify();
    notify_state_listeners();
    refresh_vault_status(false);
    refresh_ssh_status();
}

void AppController::on_clip_timer(wxTimerEvent&) {
    if (!clip_guard_.armed()) {
        clip_timer_.Stop();
        return;
    }
    if (std::chrono::steady_clock::now() >= clip_deadline_) {
        clear_sensitive_clipboard(false);
    }
}

void AppController::clear_sensitive_clipboard(bool from_lock) {
    if (!clip_guard_.armed()) {
        clip_timer_.Stop();
        return;
    }
    const auto current_seq = platform_.clipboard->sequence_number();
    const auto decision =
        from_lock ? clip_guard_.on_lock(current_seq) : clip_guard_.on_timer(current_seq);
    clip_guard_.disarm();
    clip_timer_.Stop();
    if (decision == logic::ClearDecision::Clear) {
        if (platform_.clipboard->clear() && !from_lock) {
            show_status(logic::strings::kClipboardClearedByTimer, StatusKind::Info);
        }
    }
}

void AppController::on_keepalive_timer(wxTimerEvent&) {
    if (!is_core_running() || !vault_status_.unlocked)
        return;
    const auto now = std::chrono::steady_clock::now();
    if (logic::idle_keepalive::should_ping(last_activity_, last_touch_, now,
                                           vault_status_.autolock_s)) {
        last_touch_ = now;
        run_async([this]() { return vault_api_.touch(); },
                  [](std::expected<void, core::CoreError>) {});
    }
}

void AppController::update_tray_and_notify() {
    if (!tray_)
        return;
    const bool warn = banner_warning().has_value();
    const bool ssh_ok = ssh_status_.listening() && ssh_status_.keys_loaded > 0;
    tray_->refresh_status(vault_status_.unlocked, warn, ssh_ok);
}

void AppController::notify_state_listeners() {
    auto copy = state_listeners_;
    for (const auto& [_, fn] : copy) {
        if (fn)
            fn();
    }
}

} // namespace moonpassword::ui
