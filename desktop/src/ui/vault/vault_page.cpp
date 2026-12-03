#include "moonpassword/ui/vault_views.hpp"

#include <wx/simplebook.h>
#include <wx/sizer.h>

#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/theme.hpp"
#include "vault/vault_internal.hpp"

namespace moonpassword::ui {

namespace {

class VaultPage final : public AppPagePanel {
  public:
    VaultPage(wxWindow* parent, AppController& controller)
        : AppPagePanel(parent), controller_(controller) {
        auto* root = new wxBoxSizer(wxVERTICAL);
        book_ = new wxSimplebook(this, wxID_ANY);

        loading_panel_ = new wxPanel(book_, wxID_ANY);
        auto* lcol = new wxBoxSizer(wxVERTICAL);
        lcol->AddStretchSpacer(1);
        loading_lbl_ = make_muted_label(loading_panel_, logic::strings::kVaultLoading);
        lcol->Add(loading_lbl_, 0, wxALIGN_CENTER_HORIZONTAL);
        lcol->AddStretchSpacer(1);
        loading_panel_->SetSizer(lcol);

        lock_panel_ = new VaultLockPanel(
            book_, controller_,
            [this]() {
                controller_.refresh_vault_status(true);
                if (show_created_prompt_dialog(this, controller_)) {
                    show_export_dialog(this, controller_);
                }
            },
            [this]() { controller_.refresh_vault_status(true); });

        main_panel_ = new VaultMainPanel(book_, controller_);

        book_->AddPage(loading_panel_, "loading");
        book_->AddPage(lock_panel_, "lock");
        book_->AddPage(main_panel_, "main");
        root->Add(book_, 1, wxEXPAND);
        SetSizer(root);

        state_sub_ = controller_.add_state_listener([this]() { sync_screen(); });
        refresh_theme();
        sync_screen();
    }

    ~VaultPage() override {
        if (state_sub_ != 0)
            controller_.remove_state_listener(state_sub_);
    }

    void focus_search() override {
        if (current_screen_ == logic::VaultScreen::Unlocked && main_panel_) {
            main_panel_->focus_search();
        }
    }

    void refresh_theme() override {
        const auto& pal = theme();
        SetBackgroundColour(pal.bg_window);
        loading_panel_->SetBackgroundColour(pal.bg_window);
        lock_panel_->refresh_theme();
        main_panel_->refresh_theme();
        Refresh();
    }

  private:
    void sync_screen() {
        const auto next = controller_.is_core_running()
                              ? logic::vault_screens::from_status(controller_.vault_status())
                              : logic::VaultScreen::Loading;
        loading_lbl_->SetLabel(wx_str(controller_.is_core_running()
                                          ? logic::strings::kVaultLoading
                                          : logic::strings::kVaultNotRunning));

        const bool screen_changed = (next != current_screen_);
        current_screen_ = next;

        if (next == logic::VaultScreen::Loading) {
            book_->SetSelection(0);
        } else if (next == logic::VaultScreen::Create || next == logic::VaultScreen::Locked) {
            if (screen_changed) {
                lock_panel_->clear_secrets();
                lock_panel_->set_mode(next);
            } else {
                lock_panel_->refresh_state();
            }
            book_->SetSelection(1);
        } else {
            book_->SetSelection(2);
            if (screen_changed) {
                main_panel_->reload_all();
            }
        }
        Layout();
    }

    AppController& controller_;
    AppController::ListenerId state_sub_{0};
    wxSimplebook* book_{nullptr};
    wxPanel* loading_panel_{nullptr};
    wxStaticText* loading_lbl_{nullptr};
    VaultLockPanel* lock_panel_{nullptr};
    VaultMainPanel* main_panel_{nullptr};
    logic::VaultScreen current_screen_{logic::VaultScreen::Loading};
};

} // namespace

AppPagePanel* create_vault_page(wxWindow* parent, AppController& controller) {
    return new VaultPage(parent, controller);
}

} // namespace moonpassword::ui
