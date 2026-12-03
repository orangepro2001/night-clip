#pragma once

#include <functional>
#include <string>
#include <string_view>

#include <wx/menu.h>
#include <wx/notifmsg.h>
#include <wx/taskbar.h>

namespace moonpassword::ui {

class TrayIcon final : public wxTaskBarIcon {
  public:
    struct Callbacks {
        std::function<void()> on_open;
        std::function<void()> on_lock;
        std::function<void(bool)> on_toggle_autostart;
        std::function<void()> on_check_update;
        std::function<void()> on_exit;
        std::function<bool()> is_vault_unlocked;
        std::function<bool()> is_autostart_enabled;
        std::function<bool()> is_update_check_enabled;
    };

    explicit TrayIcon(Callbacks callbacks);
    ~TrayIcon() override;

    void refresh_status(bool unlocked, bool has_warning, bool ssh_agent_active);
    void notify(std::string_view title, std::string_view message, bool warning = false);

  protected:
    wxMenu* CreatePopupMenu() override;

  private:
    enum MenuId : std::uint16_t {
        kOpen = wxID_HIGHEST + 100,
        kLock,
        kAutoStart,
        kCheckUpdate,
        kExit,
    };

    Callbacks callbacks_;
    bool installed_{false};
};

} // namespace moonpassword::ui
