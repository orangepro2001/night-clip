#include "moonpassword/ui/main_frame.hpp"

#include <algorithm>
#include <memory>

#include <wx/accel.h>
#include <wx/dcbuffer.h>
#include <wx/display.h>
#include <wx/graphics.h>
#include <wx/sizer.h>

#include "moonpassword/logic/strings.hpp"
#include "moonpassword/ui/icons.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/tray_icon.hpp"

namespace moonpassword::ui {

namespace {

enum ShortcutId : std::uint16_t {
    kShortcutVault = wxID_HIGHEST + 500,
    kShortcutSettings,
    kShortcutFind,
    kShortcutLock,
};

} // namespace

class MainFrame::NavButton final : public wxPanel {
  public:
    NavButton(wxWindow* parent, std::string icon_name, std::string_view label,
              std::function<void()> on_click)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(-1, 40), wxFULL_REPAINT_ON_RESIZE),
          icon_name_(std::move(icon_name)), label_(label), on_click_(std::move(on_click)) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetMinSize(wxSize(156, 40));
        SetCursor(wxCursor(wxCURSOR_HAND));

        Bind(wxEVT_PAINT, [this](wxPaintEvent&) { paint(); });
        Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent&) {
            hovered_ = true;
            Refresh();
        });
        Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) {
            hovered_ = false;
            Refresh();
        });
        Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) {
            if (on_click_)
                on_click_();
        });
    }

    void set_selected(bool selected) {
        if (selected_ == selected)
            return;
        selected_ = selected;
        Refresh();
    }

    void set_badge_count(int count) {
        if (badge_count_ == count)
            return;
        badge_count_ = count;
        Refresh();
    }

  private:
    void paint() {
        wxAutoBufferedPaintDC dc(this);
        const auto& pal = theme();
        dc.SetBackground(wxBrush(pal.bg_sidebar));
        dc.Clear();

        const wxSize sz = GetClientSize();
        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        if (gc && (selected_ || hovered_)) {
            wxGraphicsPath bg = gc->CreatePath();
            bg.AddRoundedRectangle(2.0, 2.0, sz.GetWidth() - 4.0, sz.GetHeight() - 4.0, 8.0);
            gc->SetBrush(wxBrush(selected_ ? pal.bg_selected : pal.bg_hover));
            gc->FillPath(bg);
        }

        const wxColour ink = selected_ ? pal.accent : pal.text_primary;
        const wxBitmap bmp = icons::bundle(icon_name_, 18, ink).GetBitmap(wxSize(18, 18));
        const int y_bmp = (sz.GetHeight() - static_cast<int>(bmp.GetLogicalHeight())) / 2;
        dc.DrawBitmap(bmp, 12, y_bmp, true);

        dc.SetFont(ThemeManager::instance().ui_font(0, selected_));
        dc.SetTextForeground(ink);
        const wxString txt = wx_str(label_);
        const wxSize ext = dc.GetTextExtent(txt);
        dc.DrawText(txt, 38, (sz.GetHeight() - ext.GetHeight()) / 2);

        if (badge_count_ > 0) {
            const wxString badge = badge_count_ > 99 ? "99+" : wxString::Format("%d", badge_count_);
            dc.SetFont(ThemeManager::instance().ui_font(-2, true));
            const wxSize bext = dc.GetTextExtent(badge);
            const int pw = std::max(22, bext.GetWidth() + 12);
            const int ph = 20;
            const int px = sz.GetWidth() - pw - 10;
            const int py = (sz.GetHeight() - ph) / 2;
            if (gc) {
                wxGraphicsPath pill = gc->CreatePath();
                pill.AddRoundedRectangle(px, py, pw, ph, ph / 2.0);
                gc->SetBrush(wxBrush(selected_ ? pal.accent : pal.bg_subtle));
                gc->FillPath(pill);
            }
            dc.SetTextForeground(selected_ ? pal.accent_fg : pal.text_secondary);
            dc.DrawText(badge, px + (pw - bext.GetWidth()) / 2, py + (ph - bext.GetHeight()) / 2);
        }
    }

    std::string icon_name_;
    std::string label_;
    std::function<void()> on_click_;
    bool selected_{false};
    bool hovered_{false};
    int badge_count_{0};
};

MainFrame::MainFrame(AppController& controller, const PageFactories& factories)
    : wxFrame(nullptr, wxID_ANY, wx_str(logic::strings::kAppName), wxDefaultPosition,
              wxSize(1240, 760), wxDEFAULT_FRAME_STYLE),
      controller_(controller) {
    SetMinSize(wxSize(920, 580));
    const wxRect area = wxDisplay(this).GetClientArea();
    SetSize(std::min(1240, std::max(920, area.GetWidth() - 48)),
            std::min(760, std::max(580, area.GetHeight() - 48)));
#ifdef __WXMSW__
    SetIcon(wxIcon("IDI_APPICON", wxBITMAP_TYPE_ICO_RESOURCE));
#else
    wxIcon icon;
    icon.CopyFromBitmap(icons::render_brand_bitmap(32));
    SetIcon(icon);
#endif

    build_ui(factories);
    bind_shortcuts();

    state_sub_ = controller_.add_state_listener([this]() { refresh_from_controller(); });
    Bind(wxEVT_CLOSE_WINDOW, &MainFrame::on_close, this);
    Bind(wxEVT_SIZE, [this](wxSizeEvent& ev) {
        ev.Skip();
        if (toast_ && toast_->IsShown()) {
            CallAfter([this]() {
                if (toast_)
                    toast_->reposition();
            });
        }
    });

    auto on_activity = [this](wxEvent& ev) {
        controller_.on_user_activity();
        ev.Skip();
    };
    Bind(wxEVT_LEFT_DOWN, on_activity);
    Bind(wxEVT_KEY_DOWN, on_activity);

    refresh_theme();
    refresh_from_controller();
    CentreOnScreen();
}

MainFrame::~MainFrame() {
    if (state_sub_ != 0) {
        controller_.remove_state_listener(state_sub_);
    }
}

void MainFrame::build_ui(const PageFactories& factories) {
    auto* root = new wxBoxSizer(wxHORIZONTAL);

    // ---- Left Navigation Rail ---------------------------------------------------
    sidebar_ = new wxPanel(this, wxID_ANY);
    sidebar_->SetMinSize(wxSize(192, -1));
    sidebar_->SetMaxSize(wxSize(192, -1));
    auto* side_col = new wxBoxSizer(wxVERTICAL);

    auto* brand_row = new wxBoxSizer(wxHORIZONTAL);
    brand_bmp_ = new wxStaticBitmap(sidebar_, wxID_ANY, icons::render_brand_bitmap(32));
    brand_title_ = new wxStaticText(sidebar_, wxID_ANY, wx_str(logic::strings::kAppName));
    brand_title_->SetFont(ThemeManager::instance().ui_font(2, true));
    brand_row->Add(brand_bmp_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
    brand_row->Add(brand_title_, 1, wxALIGN_CENTER_VERTICAL);
    side_col->Add(brand_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 18);
    side_col->AddSpacer(22);

    nav_vault_ = new NavButton(sidebar_, "vault", logic::strings::kNavVault,
                               [this]() { navigate(MainPage::Vault); });
    side_col->Add(nav_vault_, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);

    side_col->AddSpacer(22);
    nav_group_lbl_ = new wxStaticText(sidebar_, wxID_ANY, wx_str(logic::strings::kNavGroupSystem));
    nav_group_lbl_->SetFont(ThemeManager::instance().ui_font(-2, true));
    side_col->Add(nav_group_lbl_, 0, wxLEFT | wxRIGHT, 20);
    side_col->AddSpacer(6);

    nav_settings_ = new NavButton(sidebar_, "settings", logic::strings::kNavSettings,
                                  [this]() { navigate(MainPage::Settings); });
    nav_diagnostics_ = new NavButton(sidebar_, "diagnostics", logic::strings::kNavDiagnostics,
                                     [this]() { navigate(MainPage::Diagnostics); });
    side_col->Add(nav_settings_, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);
    side_col->AddSpacer(6);
    side_col->Add(nav_diagnostics_, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);

    side_col->AddStretchSpacer(1);
    side_col->Add(make_divider(sidebar_), 0, wxEXPAND);

    footer_panel_ = new wxPanel(sidebar_, wxID_ANY);
    auto* foot_col = new wxBoxSizer(wxVERTICAL);
    lock_badge_ = new wxStaticText(footer_panel_, wxID_ANY, wx_str(logic::strings::kFooterLocked));
    lock_badge_->SetFont(ThemeManager::instance().ui_font(-1));
    lock_btn_ = make_secondary_button(footer_panel_, logic::strings::kBtnLockNow);
    lock_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { controller_.lock_vault("user"); });
    foot_col->Add(lock_badge_, 0, wxEXPAND | wxBOTTOM, 8);
    foot_col->Add(lock_btn_, 0, wxEXPAND);
    footer_panel_->SetSizer(foot_col);
    side_col->Add(footer_panel_, 0, wxEXPAND | wxALL, 14);

    sidebar_->SetSizer(side_col);

    nav_divider_ = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(1, -1));
    nav_divider_->SetMinSize(wxSize(1, -1));
    nav_divider_->SetMaxSize(wxSize(1, -1));

    // ---- Main Content Area ------------------------------------------------------
    content_area_ = new wxPanel(this, wxID_ANY);
    auto* content_col = new wxBoxSizer(wxVERTICAL);

    banner_ = new BannerBar(content_area_);
    banner_->set_callbacks([this]() { navigate(MainPage::Diagnostics); },
                           [this]() { controller_.run_update_action(this); },
                           [this]() { controller_.dismiss_update(); });

    book_ = new wxSimplebook(content_area_, wxID_ANY);

    auto make_fallback = [](wxWindow* p, std::string_view name) {
        auto* page = new AppPagePanel(p);
        auto* s = new wxBoxSizer(wxVERTICAL);
        s->Add(make_title_label(page, name), 0, wxALL, 24);
        page->SetSizer(s);
        return page;
    };

    vault_page_ = factories.vault ? factories.vault(book_, controller_)
                                  : make_fallback(book_, logic::strings::kNavVault);
    settings_page_ = factories.settings ? factories.settings(book_, controller_)
                                        : make_fallback(book_, logic::strings::kNavSettings);
    diagnostics_page_ = factories.diagnostics
                            ? factories.diagnostics(book_, controller_)
                            : make_fallback(book_, logic::strings::kNavDiagnostics);

    book_->AddPage(vault_page_, wx_str(logic::strings::kNavVault));
    book_->AddPage(settings_page_, wx_str(logic::strings::kNavSettings));
    book_->AddPage(diagnostics_page_, wx_str(logic::strings::kNavDiagnostics));

    content_col->Add(banner_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    content_col->Add(book_, 1, wxEXPAND);
    content_area_->SetSizer(content_col);

    root->Add(sidebar_, 0, wxEXPAND);
    root->Add(nav_divider_, 0, wxEXPAND);
    root->Add(content_area_, 1, wxEXPAND);
    SetSizer(root);

    toast_ = new ToastOverlay(content_area_);
}

void MainFrame::bind_shortcuts() {
    wxAcceleratorEntry entries[4];
    entries[0].Set(wxACCEL_CTRL, '1', kShortcutVault);
    entries[1].Set(wxACCEL_CTRL, ',', kShortcutSettings);
    entries[2].Set(wxACCEL_CTRL, 'F', kShortcutFind);
    entries[3].Set(wxACCEL_CTRL, 'L', kShortcutLock);
    SetAcceleratorTable(wxAcceleratorTable(4, entries));

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { navigate(MainPage::Vault); }, kShortcutVault);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { navigate(MainPage::Settings); }, kShortcutSettings);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&) {
            if (current_page_ == MainPage::Vault && vault_page_) {
                vault_page_->focus_search();
            }
        },
        kShortcutFind);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&) {
            if (controller_.is_vault_unlocked()) {
                controller_.lock_vault("user");
            }
        },
        kShortcutLock);
}

void MainFrame::navigate(MainPage page) {
    current_page_ = page;
    std::size_t idx = 0;
    if (page == MainPage::Settings)
        idx = 1;
    if (page == MainPage::Diagnostics)
        idx = 2;
    book_->SetSelection(idx);
    refresh_nav_styles();
}

void MainFrame::show_toast(std::string_view message, StatusKind kind) {
    if (toast_) {
        toast_->show_toast(message, kind);
    }
}

void MainFrame::refresh_from_controller() {
    banner_->set_warning(controller_.banner_warning());
    banner_->set_update(controller_.update_info(), controller_.is_update_suppressed());

    const bool unlocked = controller_.is_vault_unlocked();
    lock_badge_->SetLabel(
        wx_str(unlocked ? logic::strings::kFooterUnlocked : logic::strings::kFooterLocked));
    lock_badge_->SetForegroundColour(unlocked ? theme().success : theme().text_muted);
    lock_btn_->Show(unlocked);

    nav_vault_->set_badge_count(unlocked ? controller_.vault_status().entries : 0);
    sidebar_->Layout();
    content_area_->Layout();
}

void MainFrame::refresh_nav_styles() {
    nav_vault_->set_selected(current_page_ == MainPage::Vault);
    nav_settings_->set_selected(current_page_ == MainPage::Settings);
    nav_diagnostics_->set_selected(current_page_ == MainPage::Diagnostics);
}

void MainFrame::refresh_theme() {
    const auto& pal = theme();
    SetBackgroundColour(pal.bg_window);
    sidebar_->SetBackgroundColour(pal.bg_sidebar);
    if (nav_divider_)
        nav_divider_->SetBackgroundColour(pal.border);
    footer_panel_->SetBackgroundColour(pal.bg_sidebar);
    content_area_->SetBackgroundColour(pal.bg_window);
    brand_title_->SetForegroundColour(pal.text_primary);
    nav_group_lbl_->SetForegroundColour(pal.text_muted);

    banner_->refresh_theme();
    toast_->refresh_theme();
    if (vault_page_)
        vault_page_->refresh_theme();
    if (settings_page_)
        settings_page_->refresh_theme();
    if (diagnostics_page_)
        diagnostics_page_->refresh_theme();

    refresh_from_controller();
    refresh_nav_styles();
    Refresh();
}

void MainFrame::on_close(wxCloseEvent& ev) {
    if (allow_exit_ || !ev.CanVeto() || !controller_.can_close_to_tray()) {
        ev.Skip();
        return;
    }
    ev.Veto();
    Hide();
    if (!controller_.prefs().first_run_done) {
        controller_.set_first_run_done();
        controller_.show_status(logic::strings::kStillRunningText, StatusKind::Info);
    }
}

} // namespace moonpassword::ui
