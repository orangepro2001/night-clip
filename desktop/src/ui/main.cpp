#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include <wx/app.h>
#include <wx/settings.h>

#include "moonpassword/logic/app_launch.hpp"
#include "moonpassword/logic/shell_prefs.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/update_applier.hpp"
#include "moonpassword/platform/platform_services.hpp"
#include "moonpassword/ui/app_controller.hpp"
#include "moonpassword/ui/diagnostics_page.hpp"
#include "moonpassword/ui/main_frame.hpp"
#include "moonpassword/ui/settings_views.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/tray_icon.hpp"
#include "moonpassword/ui/vault_views.hpp"

#ifdef __WXMSW__
#include <wx/msw/darkmode.h>
#endif

namespace moonpassword::ui {

namespace {

#ifdef __WXMSW__
class CustomDarkModeSettings final : public wxDarkModeSettings {
  public:
    wxColour GetColour(wxSystemColour index) override {
        switch (index) {
        case wxSYS_COLOUR_ACTIVECAPTION:
        case wxSYS_COLOUR_APPWORKSPACE:
        case wxSYS_COLOUR_INFOBK:
        case wxSYS_COLOUR_WINDOW:
            return ThemePalette::from_rgb(0x16181E);
        case wxSYS_COLOUR_LISTBOX:
            return ThemePalette::from_rgb(0x1B1E26);
        case wxSYS_COLOUR_BTNFACE:
            return ThemePalette::from_rgb(0x20242E);
        default:
            return wxDarkModeSettings::GetColour(index);
        }
    }
};
#endif

class MoonPasswordApp final : public wxApp {
  public:
    bool OnInit() override {
        SetAppName("MoonPassword");

        std::vector<std::string> args;
        args.reserve(static_cast<std::size_t>(argc));
        for (int i = 0; i < argc; ++i) {
            args.push_back(utf8_str(wxString(argv[i])));
        }

        platform_ = platform::create_platform_bundle();
        const auto startup = logic::StartupOptions::parse(args);

        // 1. Handle --apply-update worker handoff before creating any GUI window.
        if (auto apply_args = logic::UpdateApplier::try_parse_apply_args(args)) {
            const std::filesystem::path staged_dir =
                platform_.system->current_executable_path().parent_path();
            auto res = logic::UpdateApplier::apply(
                staged_dir, apply_args->target_dir, apply_args->pid, std::chrono::seconds(15),
                [this](int pid, std::chrono::milliseconds timeout) {
                    return platform_.system->wait_for_pid(pid, timeout);
                });
            if (!res) {
                platform_.system->show_fatal_dialog(
                    logic::strings::kUpdateApplyFailedTitle,
                    logic::strings::update_apply_failed(res.error()));
                return false;
            }
            const std::filesystem::path target_exe =
                apply_args->target_dir / logic::UpdateApplier::kExeName;
            std::vector<std::string> launch_args;
            if (startup.minimized) {
                launch_args.emplace_back(logic::StartupOptions::kMinimizedFlag);
            }
            (void)platform_.system->launch_process(target_exe, launch_args, apply_args->target_dir);
            early_exit_ok_ = true;
            return true;
        }

        const auto data_dir = logic::resolve_data_dir();
        const auto prefs = logic::ShellPrefs::load(data_dir);

        // 2. Configure appearance BEFORE creating any window on wxMSW.
        Appearance app_mode = Appearance::System;
        if (prefs.theme == "light")
            app_mode = Appearance::Light;
        if (prefs.theme == "dark")
            app_mode = Appearance::Dark;
        SetAppearance(app_mode);
#ifdef __WXMSW__
        if (app_mode == Appearance::Dark) {
            MSWEnableDarkMode(DarkMode_Always, new CustomDarkModeSettings());
        } else if (app_mode == Appearance::System) {
            MSWEnableDarkMode(0, new CustomDarkModeSettings());
        }
#endif

        // 3. Enforce single instance per data directory.
        const std::string suffix =
            logic::compute_instance_suffix(data_dir, logic::has_data_dir_override());
        platform_.single_instance->set_activation_callback([this]() {
            if (!controller_)
                return;
            CallAfter([this]() {
                if (controller_)
                    controller_->show_main_window();
            });
        });
        if (!platform_.single_instance->try_acquire(suffix)) {
            early_exit_ok_ = true;
            return true;
        }

        controller_ = std::make_unique<AppController>(std::move(platform_));

        // 4. Optional auto-exit timer for isolated smoke tests.
        const char* smoke_ms = std::getenv("MOONPASSWORD_SMOKE_EXIT_MS");

        tray_ = std::make_unique<TrayIcon>(TrayIcon::Callbacks{
            .on_open = [this]() { controller_->show_main_window(); },
            .on_lock = [this]() { controller_->lock_vault("user"); },
            .on_toggle_autostart =
                [this](bool enabled) { controller_->set_autostart_enabled(enabled); },
            .on_check_update = [this]() { controller_->check_for_updates(); },
            .on_exit = [this]() { controller_->request_exit(); },
            .is_vault_unlocked = [this]() { return controller_->is_vault_unlocked(); },
            .is_autostart_enabled = [this]() { return controller_->is_autostart_enabled(); },
            .is_update_check_enabled = [this]() { return controller_->update_info().enabled; },
        });

        MainFrame::PageFactories factories{
            .vault = &create_vault_page,
            .settings = &create_settings_page,
            .diagnostics = &create_diagnostics_page,
        };
        frame_ = new MainFrame(*controller_, factories);

        controller_->set_toast_handler([this](std::string_view msg, StatusKind kind) {
            if (frame_)
                frame_->show_toast(msg, kind);
        });
        controller_->set_navigate_handler([this](MainPage page) {
            if (frame_)
                frame_->navigate(page);
        });
        controller_->set_theme_handler([this]() {
            if (frame_)
                frame_->refresh_theme();
        });
        controller_->set_exit_handler([this]() {
            smoke_timer_.reset();
            if (controller_) {
                controller_->attach_ui(nullptr, nullptr);
                controller_->shutdown();
            }
            tray_.reset();
            if (frame_) {
                frame_->allow_close_exit();
                frame_->Destroy();
                frame_ = nullptr;
            }
            ExitMainLoop();
        });
        controller_->attach_ui(frame_, tray_.get());

        std::string fatal_title;
        std::string fatal_msg;
        if (!controller_->start(&fatal_title, &fatal_msg)) {
            controller_->platform().system->show_fatal_dialog(fatal_title, fatal_msg);
            controller_->shutdown();
            return false;
        }

        if (!startup.minimized && !(smoke_ms && *smoke_ms)) {
            frame_->Show(true);
        }

        if (smoke_ms && *smoke_ms) {
            int delay = static_cast<int>(std::strtol(smoke_ms, nullptr, 10));
            if (delay <= 0)
                delay = 800;
            smoke_timer_ = std::make_unique<wxTimer>(frame_);
            frame_->Bind(
                wxEVT_TIMER,
                [this](wxTimerEvent&) {
                    if (controller_)
                        controller_->request_exit();
                },
                smoke_timer_->GetId());
            smoke_timer_->StartOnce(delay);
        }

        return true;
    }

    int OnRun() override {
        if (early_exit_ok_) {
            return 0;
        }
        return wxApp::OnRun();
    }

    int OnExit() override {
        smoke_timer_.reset();
        if (controller_) {
            controller_->attach_ui(nullptr, nullptr);
            controller_->shutdown();
            controller_.reset();
        }
        tray_.reset();
        return wxApp::OnExit();
    }

  private:
    platform::PlatformBundle platform_;
    std::unique_ptr<AppController> controller_;
    std::unique_ptr<TrayIcon> tray_;
    std::unique_ptr<wxTimer> smoke_timer_;
    MainFrame* frame_{nullptr};
    bool early_exit_ok_{false};
};

} // namespace

} // namespace moonpassword::ui

wxIMPLEMENT_APP(moonpassword::ui::MoonPasswordApp);
