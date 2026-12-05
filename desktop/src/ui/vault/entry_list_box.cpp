#include "vault/vault_internal.hpp"

#include <algorithm>
#include <ctime>
#include <memory>

#include <wx/dc.h>
#include <wx/graphics.h>

#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/icons.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui {

EntryListBox::EntryListBox(wxWindow* parent)
    : wxVListBox(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE) {
    SetItemCount(0);
    Bind(wxEVT_MOTION, [this](wxMouseEvent& ev) {
        const int hit = VirtualHitTest(ev.GetY());
        if (hit != hovered_) {
            hovered_ = hit;
            Refresh();
        }
        ev.Skip();
    });
    Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent& ev) {
        if (hovered_ != -1) {
            hovered_ = -1;
            Refresh();
        }
        ev.Skip();
    });
}

void EntryListBox::set_entries(std::vector<logic::EntrySummary> entries,
                               std::vector<logic::CategorySpec> categories) {
    entries_ = std::move(entries);
    categories_ = std::move(categories);
    hovered_ = -1;
    SetItemCount(entries_.size());
    Refresh();
}

void EntryListBox::select_entry_id(std::string_view id) {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].id == id) {
            SetSelection(static_cast<int>(i));
            ScrollToRow(i);
            Refresh();
            return;
        }
    }
    SetSelection(wxNOT_FOUND);
    Refresh();
}

const logic::EntrySummary* EntryListBox::selected_entry() const noexcept {
    const int sel = GetSelection();
    if (sel < 0 || sel >= static_cast<int>(entries_.size()))
        return nullptr;
    return &entries_[static_cast<std::size_t>(sel)];
}

wxCoord EntryListBox::OnMeasureItem(std::size_t) const { return 68; }

void EntryListBox::OnDrawBackground(wxDC& dc, const wxRect& rect, std::size_t n) const {
    const auto& pal = theme();
    dc.SetBrush(wxBrush(pal.bg_card));
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.DrawRectangle(rect);

    const bool selected = IsSelected(n);
    const bool hovered = (static_cast<int>(n) == hovered_);
    if (!selected && !hovered) {
        if (n + 1 < entries_.size() && !IsSelected(n + 1) && static_cast<int>(n + 1) != hovered_) {
            dc.SetPen(wxPen(pal.border, 1));
            dc.DrawLine(rect.GetX() + 20, rect.GetBottom(), rect.GetRight() - 20, rect.GetBottom());
        }
        return;
    }

    wxRect inner = rect.Deflate(10, 4);
    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::CreateFromUnknownDC(dc));
    if (gc) {
        wxGraphicsPath p = gc->CreatePath();
        p.AddRoundedRectangle(inner.GetX(), inner.GetY(), inner.GetWidth(), inner.GetHeight(), 8.0);
        gc->SetBrush(wxBrush(selected ? pal.bg_selected : pal.bg_hover));
        if (selected) {
            gc->SetPen(wxPen(pal.accent, 1));
            gc->DrawPath(p);
        } else {
            gc->FillPath(p);
        }
    } else {
        dc.SetBrush(wxBrush(selected ? pal.bg_selected : pal.bg_hover));
        dc.DrawRectangle(inner);
    }
}

void EntryListBox::OnDrawItem(wxDC& dc, const wxRect& rect, std::size_t n) const {
    if (n >= entries_.size())
        return;
    const auto& e = entries_[n];
    const auto& pal = theme();
    const bool selected = IsSelected(n);

    // Category icon
    const std::string icon_name = logic::kind_icon_name(e.kind, categories_);
    const wxColour icon_color = selected ? pal.accent : pal.text_secondary;
    const wxBitmap bmp = icons::bundle(icon_name, 20, icon_color).GetBitmap(wxSize(20, 20));
    const int icon_x = rect.GetX() + 20;
    const int icon_y =
        rect.GetY() + (rect.GetHeight() - static_cast<int>(bmp.GetLogicalHeight())) / 2;
    dc.DrawBitmap(bmp, icon_x, icon_y, true);

    // Reserve right space for star & pills
    int right_edge = rect.GetRight() - 18;
    if (e.favorite) {
        const wxBitmap star =
            icons::bundle("star-filled", 14, pal.warning).GetBitmap(wxSize(14, 14));
        dc.DrawBitmap(star, right_edge - 14, rect.GetY() + 15, true);
        right_edge -= 20;
    }

    const auto exp_state =
        logic::compute_expiry_state(e.expires_at, static_cast<std::int64_t>(std::time(nullptr)));
    std::string pill_text;
    wxColour pill_bg;
    wxColour pill_fg;
    if (exp_state == logic::ExpiryState::Expired) {
        pill_text = std::string(logic::strings::kBadgeExpired);
        pill_bg = pal.danger_bg;
        pill_fg = pal.danger;
    } else if (exp_state == logic::ExpiryState::Soon) {
        pill_text = std::string(logic::strings::kBadgeExpiring);
        pill_bg = pal.warning_bg;
        pill_fg = pal.warning;
    } else if (e.has_totp) {
        pill_text = std::string(logic::strings::kBadgeTotp);
        pill_bg = pal.accent_soft;
        pill_fg = pal.accent;
    }

    const int text_x = icon_x + 28;
    const int avail_w = std::max(60, right_edge - text_x);

    const std::string title = e.title.empty() ? std::string(logic::strings::kUntitled) : e.title;
    dc.SetFont(ThemeManager::instance().ui_font(0, true));
    dc.SetTextForeground(pal.text_primary);
    const wxString elided_title = wxControl::Ellipsize(wx_str(title), dc, wxELLIPSIZE_END, avail_w);
    dc.DrawText(elided_title, text_x, rect.GetY() + 13);

    std::string sub = !e.subtitle.empty() ? e.subtitle : (!e.username.empty() ? e.username : e.url);
    if (sub.empty()) {
        sub = logic::kind_display_label(e.kind, categories_);
    }

    int sub_max_w = avail_w;
    if (!pill_text.empty()) {
        dc.SetFont(ThemeManager::instance().ui_font(-2, true));
        const wxSize p_ext = dc.GetTextExtent(wx_str(pill_text));
        const int pw = p_ext.GetWidth() + 12;
        const int ph = 18;
        const int px = right_edge - pw;
        const int py = rect.GetY() + 37;
        dc.SetBrush(wxBrush(pill_bg));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRoundedRectangle(px, py, pw, ph, 4);
        dc.SetTextForeground(pill_fg);
        dc.DrawText(wx_str(pill_text), px + 6, py + (ph - p_ext.GetHeight()) / 2);
        sub_max_w = std::max(40, px - text_x - 8);
    }

    dc.SetFont(ThemeManager::instance().ui_font(-1));
    dc.SetTextForeground(pal.text_muted);
    const wxString elided_sub = wxControl::Ellipsize(wx_str(sub), dc, wxELLIPSIZE_END, sub_max_w);
    dc.DrawText(elided_sub, text_x, rect.GetY() + 38);
}

} // namespace moonpassword::ui
