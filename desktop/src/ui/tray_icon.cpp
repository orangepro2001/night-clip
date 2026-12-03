#include "moonpassword/ui/tray_icon.hpp"

#include "moonpassword/logic/strings.hpp"
#include "moonpassword/ui/icons.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui {

TrayIcon::TrayIcon(Callbacks callbacks) : callbacks_(std::move(callbacks)) {
    wxNotificationMessage::UseTaskBarIcon(this);
    Bind(wxEVT_TASKBAR_LEFT_DCLICK, [this](wxTaskBarIconEvent&) {
        if (callbacks_.on_open)
            callbacks_.on_open();
    });
    Bind(wxEVT_MENU, [this](wxCommandEvent& ev) {
        switch (ev.GetId()) {
        case kOpen:
            if (callbacks_.on_open)
                callbacks_.on_open();
            break;
        case kLock:
            if (callbacks_.on_lock)
                callbacks_.on_lock();
            break;
        case kAutoStart:
            if (callbacks_.on_toggle_autostart && callbacks_.is_autostart_enabled) {
                callbacks_.on_toggle_autostart(!callbacks_.is_autostart_enabled());
            }
            break;
        case kCheckUpdate:
            if (callbacks_.on_check_update)
                callbacks_.on_check_update();
            break;
        case kExit:
            if (callbacks_.on_exit)
                callbacks_.on_exit();
            break;
        default:
            ev.Skip();
            break;
        }
    });
    refresh_status(false, false, false);
}

TrayIcon::~TrayIcon() {
    if (installed_) {
        RemoveIcon();
    }
}

void TrayIcon::refresh_status(bool unlocked, bool has_warning, bool ssh_agent_active) {
    std::string tip = has_warning ? std::string(logic::strings::kTrayTipWarning)
                                  : (unlocked ? std::string(logic::strings::kTrayTipUnlocked)
                                              : std::string(logic::strings::kTrayTipLocked));
    if (ssh_agent_active && unlocked && !has_warning) {
        tip += " · SSH";
    }
    const wxBitmap bmp = icons::render_brand_bitmap(32);
    SetIcon(wxBitmapBundle::FromBitmap(bmp), wx_str(tip));
    installed_ = true;
}

void TrayIcon::notify(std::string_view title, std::string_view message, bool warning) {
    wxNotificationMessage msg(wx_str(title), wx_str(message), nullptr,
                              warning ? wxICON_WARNING : wxICON_INFORMATION);
    msg.Show(wxNotificationMessage::Timeout_Auto);
}

wxMenu* TrayIcon::CreatePopupMenu() {
    auto* menu = new wxMenu();
    auto* open_item = menu->Append(kOpen, wx_str(logic::strings::kTrayOpen));
    wxFont bold_font = open_item->GetFont();
    bold_font.MakeBold();
    open_item->SetFont(bold_font);

    menu->AppendSeparator();

    auto* lock_item = menu->Append(kLock, wx_str(logic::strings::kTrayLockVault));
    const bool unlocked = callbacks_.is_vault_unlocked && callbacks_.is_vault_unlocked();
    lock_item->Enable(unlocked);

    auto* auto_item = menu->AppendCheckItem(kAutoStart, wx_str(logic::strings::kTrayAutoStart));
    if (callbacks_.is_autostart_enabled) {
        auto_item->Check(callbacks_.is_autostart_enabled());
    }

    auto* upd_item = menu->Append(kCheckUpdate, wx_str(logic::strings::kTrayCheckUpdate));
    if (callbacks_.is_update_check_enabled) {
        upd_item->Enable(callbacks_.is_update_check_enabled());
    }

    menu->AppendSeparator();
    menu->Append(kExit, wx_str(logic::strings::kTrayExit));
    return menu;
}

} // namespace moonpassword::ui
