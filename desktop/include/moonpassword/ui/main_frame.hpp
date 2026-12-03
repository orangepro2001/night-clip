#pragma once

#include <functional>
#include <vector>

#include <wx/frame.h>
#include <wx/panel.h>
#include <wx/simplebook.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>

#include "moonpassword/ui/app_controller.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

class MainFrame final : public wxFrame {
  public:
    struct PageFactories {
        std::function<AppPagePanel*(wxWindow*, AppController&)> vault;
        std::function<AppPagePanel*(wxWindow*, AppController&)> settings;
        std::function<AppPagePanel*(wxWindow*, AppController&)> diagnostics;
    };

    MainFrame(AppController& controller, const PageFactories& factories);
    ~MainFrame() override;

    void navigate(MainPage page);
    void allow_close_exit() noexcept { allow_exit_ = true; }
    void show_toast(std::string_view message, StatusKind kind);
    void refresh_theme();

  private:
    class NavButton;

    void build_ui(const PageFactories& factories);
    void bind_shortcuts();
    void refresh_from_controller();
    void refresh_nav_styles();
    void on_close(wxCloseEvent& ev);

    AppController& controller_;
    AppController::ListenerId state_sub_{0};

    wxPanel* sidebar_{nullptr};
    wxPanel* nav_divider_{nullptr};
    wxStaticBitmap* brand_bmp_{nullptr};
    wxStaticText* brand_title_{nullptr};
    wxStaticText* nav_group_lbl_{nullptr};
    NavButton* nav_vault_{nullptr};
    NavButton* nav_settings_{nullptr};
    NavButton* nav_diagnostics_{nullptr};
    wxPanel* footer_panel_{nullptr};
    wxStaticText* lock_badge_{nullptr};
    wxButton* lock_btn_{nullptr};

    wxPanel* content_area_{nullptr};
    BannerBar* banner_{nullptr};
    wxSimplebook* book_{nullptr};
    AppPagePanel* vault_page_{nullptr};
    AppPagePanel* settings_page_{nullptr};
    AppPagePanel* diagnostics_page_{nullptr};
    ToastOverlay* toast_{nullptr};

    MainPage current_page_{MainPage::Vault};
    bool allow_exit_{false};
};

} // namespace moonpassword::ui
