#include "moonpassword/ui/diagnostics_page.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>

#include <wx/button.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/wrapsizer.h>

#include "moonpassword/logic/build_info.hpp"
#include "moonpassword/logic/diagnostics_text.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui {

namespace {

constexpr int kMaxDiagWidth = 860;
constexpr int kDiagPad = 24;

class DiagnosticsPage final : public AppPagePanel {
  public:
    DiagnosticsPage(wxWindow* parent, AppController& controller)
        : AppPagePanel(parent), controller_(controller) {
        auto* scroll =
            new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
        scroll->SetScrollRate(0, 16);
        auto* root = new wxBoxSizer(wxVERTICAL);
        root->Add(scroll, 1, wxEXPAND);
        SetSizer(root);

        page_col_ = new wxBoxSizer(wxVERTICAL);
        page_col_->Add(make_title_label(scroll, logic::strings::kNavDiagnostics), 0, wxBOTTOM, 4);
        auto* intro_lbl = make_muted_label(scroll, logic::strings::kDiagIntro);
        intro_lbl->SetMinSize(wxSize(0, -1));
        wrap_labels_.push_back(ResponsiveLabel{wxWeakRef<wxStaticText>(intro_lbl),
                                               wx_str(logic::strings::kDiagIntro), 0});
        page_col_->Add(intro_lbl, 0, wxEXPAND | wxBOTTOM, 18);

        status_card_ = new CardPanel(scroll);
        auto* status_row = new wxWrapSizer(wxHORIZONTAL);
        core_state_lbl_ = new wxStaticText(status_card_, wxID_ANY, wxEmptyString);
        vault_state_lbl_ = new wxStaticText(status_card_, wxID_ANY, wxEmptyString);
        core_state_lbl_->SetFont(ThemeManager::instance().ui_font(0, true));
        vault_state_lbl_->SetFont(ThemeManager::instance().ui_font(0, true));
        auto* open_data_btn = make_secondary_button(status_card_, logic::strings::kDiagOpenData);
        auto* open_logs_btn = make_secondary_button(status_card_, logic::strings::kDiagOpenLogs);
        status_row->Add(core_state_lbl_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 10);
        status_row->Add(vault_state_lbl_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 16);
        status_row->Add(open_data_btn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 8);
        status_row->Add(open_logs_btn, 0, wxALIGN_CENTER_VERTICAL | wxBOTTOM, 8);
        status_card_->body_sizer()->Add(status_row, 0, wxEXPAND);
        page_col_->Add(status_card_, 0, wxEXPAND | wxBOTTOM, 16);

        report_card_ = new CardPanel(scroll, wx_str(logic::strings::kDiagReportTitle),
                                     wx_str(logic::strings::kDiagReportHint));
        report_box_ =
            new wxTextCtrl(report_card_, wxID_ANY, wxEmptyString, wxDefaultPosition,
                           wxSize(-1, 360), wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
        report_box_->SetFont(ThemeManager::instance().mono_font());
        report_card_->body_sizer()->Add(report_box_, 1, wxEXPAND | wxBOTTOM, 12);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        auto* refresh_btn = make_secondary_button(report_card_, logic::strings::kBtnRefresh);
        auto* copy_btn = make_primary_button(report_card_, logic::strings::kDiagCopy);
        btn_row->AddStretchSpacer();
        btn_row->Add(refresh_btn, 0, wxRIGHT, 8);
        btn_row->Add(copy_btn, 0);
        report_card_->body_sizer()->Add(btn_row, 0, wxEXPAND);

        page_col_->Add(report_card_, 1, wxEXPAND);

        auto* outer = new wxBoxSizer(wxHORIZONTAL);
        left_sp_ = outer->AddSpacer(kDiagPad);
        outer->Add(page_col_, 1, wxEXPAND | wxTOP | wxBOTTOM, kDiagPad);
        right_sp_ = outer->AddSpacer(kDiagPad);
        scroll->SetSizer(outer);
        scroll_ = scroll;
        scroll_->Bind(wxEVT_SIZE, [this](wxSizeEvent& ev) {
            ev.Skip();
            schedule_relayout(false);
        });

        open_data_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            (void)controller_.platform().system->open_folder(controller_.data_dir());
        });
        open_logs_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            std::filesystem::path dir = controller_.log_file().directory();
            if (dir.empty())
                dir = controller_.data_dir();
            (void)controller_.platform().system->open_folder(dir);
        });
        refresh_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { refresh_report(); });
        copy_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (!last_report_.empty()) {
                controller_.copy_plain(last_report_, logic::strings::kDiagCopied);
            }
        });

        state_sub_ = controller_.add_state_listener([this]() { refresh_badges(); });
        Bind(wxEVT_SHOW, [this](wxShowEvent& ev) {
            if (ev.IsShown()) {
                refresh_badges();
                refresh_report();
            }
            ev.Skip();
        });

        refresh_theme();
        refresh_badges();
        refresh_report();
        relayout_responsive(true);
    }

    ~DiagnosticsPage() override {
        if (state_sub_ != 0) {
            controller_.remove_state_listener(state_sub_);
        }
    }

    void refresh_theme() override {
        const auto& pal = theme();
        SetBackgroundColour(pal.bg_window);
        if (scroll_)
            scroll_->SetBackgroundColour(pal.bg_window);
        if (status_card_)
            status_card_->refresh_theme();
        if (report_card_)
            report_card_->refresh_theme();
        if (report_box_) {
            report_box_->SetBackgroundColour(pal.bg_subtle);
            report_box_->SetForegroundColour(pal.text_primary);
        }
        refresh_badges();
        Refresh();
    }

  private:
    void schedule_relayout(bool force) {
        relayout_force_ = relayout_force_ || force;
        if (relayout_queued_)
            return;
        relayout_queued_ = true;
        CallAfter([this]() {
            const bool f = relayout_force_;
            relayout_queued_ = false;
            relayout_force_ = false;
            relayout_responsive(f);
        });
    }

    void relayout_responsive(bool force) {
        if (!scroll_)
            return;
        const int cw = scroll_->GetClientSize().GetWidth();
        if (cw < 200)
            return;
        if (!force && cw == last_layout_w_)
            return;
        last_layout_w_ = cw;

        const int content_w = std::min(kMaxDiagWidth, std::max(180, cw - kDiagPad * 2));
        const int side_pad = std::max(kDiagPad, (cw - content_w) / 2);
        if (left_sp_)
            left_sp_->AssignSpacer(side_pad, 0);
        if (right_sp_)
            right_sp_->AssignSpacer(side_pad, 0);

        apply_responsive_wraps(wrap_labels_, content_w, 4);
        page_col_->SetMinSize(wxSize(content_w, -1));
        scroll_->FitInside();
        const wxSize vs = scroll_->GetVirtualSize();
        if (vs.GetWidth() != cw) {
            scroll_->SetVirtualSize(cw, vs.GetHeight());
        }
        scroll_->Layout();
    }

    void refresh_badges() {
        const bool core_ok = controller_.is_core_running();
        const bool unlocked = controller_.is_vault_unlocked();
        core_state_lbl_->SetLabel(wx_str(std::string(logic::strings::kDiagCoreLabel) + ": " +
                                         std::string(core_ok ? logic::strings::kDiagCoreRunning
                                                             : logic::strings::kDiagCoreStopped)));
        core_state_lbl_->SetForegroundColour(core_ok ? theme().success : theme().danger);

        vault_state_lbl_->SetLabel(
            wx_str(std::string(logic::strings::kDiagVaultLabel) + ": " +
                   std::string(unlocked ? logic::strings::kDiagVaultUnlocked
                                        : logic::strings::kDiagVaultLocked)));
        vault_state_lbl_->SetForegroundColour(unlocked ? theme().success : theme().text_muted);
        if (status_card_)
            status_card_->Layout();
    }

    void refresh_report() {
        refresh_badges();
        if (!controller_.is_core_running()) {
            last_report_ = std::string(logic::strings::kDiagUnavailable);
            report_box_->SetValue(wx_str(last_report_));
            return;
        }
        controller_.run_async([this]() { return controller_.core_api().diagnostics(); },
                              [this](std::expected<nlohmann::json, core::CoreError> res) {
                                  if (!res) {
                                      last_report_ = std::string(logic::strings::kDiagUnavailable);
                                  } else {
                                      const auto now_s =
                                          static_cast<std::int64_t>(std::time(nullptr));
                                      last_report_ = logic::build_diagnostics_text(
                                          *res, logic::build_info::kVersionName, now_s);
                                  }
                                  report_box_->SetValue(wx_str(last_report_));
                              });
    }

    AppController& controller_;
    AppController::ListenerId state_sub_{0};
    wxScrolledWindow* scroll_{nullptr};
    CardPanel* status_card_{nullptr};
    CardPanel* report_card_{nullptr};
    wxStaticText* core_state_lbl_{nullptr};
    wxStaticText* vault_state_lbl_{nullptr};
    wxTextCtrl* report_box_{nullptr};
    wxBoxSizer* page_col_{nullptr};
    wxSizerItem* left_sp_{nullptr};
    wxSizerItem* right_sp_{nullptr};
    std::vector<ResponsiveLabel> wrap_labels_;
    int last_layout_w_{0};
    bool relayout_queued_{false};
    bool relayout_force_{false};
    std::string last_report_;
};

} // namespace

AppPagePanel* create_diagnostics_page(wxWindow* parent, AppController& controller) {
    return new DiagnosticsPage(parent, controller);
}

} // namespace moonpassword::ui
