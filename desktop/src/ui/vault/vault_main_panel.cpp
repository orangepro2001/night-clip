#include "vault/vault_internal.hpp"

#include <algorithm>
#include <ctime>
#include <memory>
#include <variant>

#include <wx/dc.h>
#include <wx/graphics.h>
#include <wx/menu.h>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/ssh_views.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/vault_views.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

namespace {

enum VaultMenuId : std::uint16_t {
    kMenuCatBase = wxID_HIGHEST + 1000,
    kMenuSshImport = wxID_HIGHEST + 1100,
    kMenuSshGenerate,
    kMenuSshMigrate,
    kMenuImport = wxID_HIGHEST + 1200,
    kMenuExport,
    kMenuChangeMaster,
    kMenuVaultSettings,
    kMenuRenameGroup = wxID_HIGHEST + 1300,
    kMenuDeleteGroup,
};

} // namespace

FilterListBox::FilterListBox(wxWindow* parent)
    : wxVListBox(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE) {
    SetItemCount(0);
    Bind(wxEVT_MOTION, [this](wxMouseEvent& ev) {
        const int hit = VirtualHitTest(ev.GetY());
        int next = -1;
        if (hit >= 0 && static_cast<std::size_t>(hit) < items_.size() &&
            items_[static_cast<std::size_t>(hit)].kind != VaultFilterItem::Kind::Header) {
            next = hit;
        }
        if (next != hovered_) {
            hovered_ = next;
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

void FilterListBox::set_items(std::vector<VaultFilterItem> items, int initial_sel) {
    items_ = std::move(items);
    hovered_ = -1;
    SetItemCount(items_.size());
    set_valid_selection(initial_sel);
    Refresh();
}

const VaultFilterItem* FilterListBox::selected_item() const noexcept {
    const int sel = GetSelection();
    if (sel < 0 || sel >= static_cast<int>(items_.size()))
        return nullptr;
    return &items_[static_cast<std::size_t>(sel)];
}

int FilterListBox::hit_test_index(wxPoint client_pos) const { return VirtualHitTest(client_pos.y); }

void FilterListBox::set_valid_selection(int idx) {
    if (idx >= 0 && static_cast<std::size_t>(idx) < items_.size() &&
        items_[static_cast<std::size_t>(idx)].kind != VaultFilterItem::Kind::Header) {
        last_valid_sel_ = idx;
        SetSelection(idx);
        return;
    }
    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].kind != VaultFilterItem::Kind::Header) {
            last_valid_sel_ = static_cast<int>(i);
            SetSelection(last_valid_sel_);
            return;
        }
    }
    last_valid_sel_ = 0;
    SetSelection(wxNOT_FOUND);
}

wxCoord FilterListBox::OnMeasureItem(std::size_t n) const {
    if (n < items_.size() && items_[n].kind == VaultFilterItem::Kind::Header) {
        return 30;
    }
    return 34;
}

void FilterListBox::OnDrawBackground(wxDC& dc, const wxRect& rect, std::size_t n) const {
    const auto& pal = theme();
    dc.SetBrush(wxBrush(pal.bg_sidebar));
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.DrawRectangle(rect);

    if (n >= items_.size() || items_[n].kind == VaultFilterItem::Kind::Header)
        return;

    const bool selected = IsSelected(n);
    const bool hovered = (static_cast<int>(n) == hovered_);
    if (!selected && !hovered)
        return;

    wxRect inner = rect.Deflate(6, 2);
    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::CreateFromUnknownDC(dc));
    if (gc) {
        wxGraphicsPath p = gc->CreatePath();
        p.AddRoundedRectangle(inner.GetX(), inner.GetY(), inner.GetWidth(), inner.GetHeight(), 7.0);
        gc->SetBrush(wxBrush(selected ? pal.bg_selected : pal.bg_hover));
        gc->FillPath(p);
    } else {
        dc.SetBrush(wxBrush(selected ? pal.bg_selected : pal.bg_hover));
        dc.DrawRectangle(inner);
    }
}

void FilterListBox::OnDrawItem(wxDC& dc, const wxRect& rect, std::size_t n) const {
    if (n >= items_.size())
        return;
    const auto& fi = items_[n];
    const auto& pal = theme();

    if (fi.kind == VaultFilterItem::Kind::Header) {
        dc.SetFont(ThemeManager::instance().ui_font(-2, true));
        dc.SetTextForeground(pal.text_muted);
        dc.DrawText(wx_str(fi.label), rect.GetX() + 14, rect.GetY() + 11);
        return;
    }

    const bool selected = IsSelected(n);
    const int left_x = rect.GetX() + 14 + fi.depth * 12;
    int right_x = rect.GetRight() - 14;

    if (fi.count > 0) {
        const wxString cnt_str = wxString::Format("%d", fi.count);
        dc.SetFont(ThemeManager::instance().ui_font(-1, false));
        const wxSize cnt_ext = dc.GetTextExtent(cnt_str);
        dc.SetTextForeground(selected ? pal.accent : pal.text_muted);
        dc.DrawText(cnt_str, right_x - cnt_ext.GetWidth(),
                    rect.GetY() + (rect.GetHeight() - cnt_ext.GetHeight()) / 2);
        right_x -= cnt_ext.GetWidth() + 8;
    }

    dc.SetFont(ThemeManager::instance().ui_font(0, selected));
    dc.SetTextForeground(selected ? pal.accent : pal.text_primary);
    const int avail_w = std::max(40, right_x - left_x);
    const wxString lbl = wxControl::Ellipsize(wx_str(fi.label), dc, wxELLIPSIZE_END, avail_w);
    const wxSize lbl_ext = dc.GetTextExtent(lbl);
    dc.DrawText(lbl, left_x, rect.GetY() + (rect.GetHeight() - lbl_ext.GetHeight()) / 2);
}

VaultMainPanel::VaultMainPanel(wxWindow* parent, AppController& controller)
    : wxPanel(parent, wxID_ANY), controller_(controller), search_timer_(this) {
    auto* root = new wxBoxSizer(wxVERTICAL);

    outer_split_ = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxSP_LIVE_UPDATE | wxSP_NOBORDER);
    outer_split_->SetMinimumPaneSize(164);

    // ---- Left Sidebar (Filters / Categories / Tags / Groups) --------------------
    sidebar_panel_ = new wxPanel(outer_split_, wxID_ANY);
    auto* side_wrap = new wxBoxSizer(wxHORIZONTAL);
    auto* side_col = new wxBoxSizer(wxVERTICAL);
    side_col->AddSpacer(14);
    filter_list_ = new FilterListBox(sidebar_panel_);
    new_group_btn_ = make_secondary_button(sidebar_panel_, logic::strings::kBtnNewGroup);
    side_col->Add(filter_list_, 1, wxEXPAND | wxLEFT | wxRIGHT, 4);
    side_col->Add(make_divider(sidebar_panel_), 0, wxEXPAND);
    side_col->Add(new_group_btn_, 0, wxEXPAND | wxALL, 14);
    sidebar_divider_ = new wxPanel(sidebar_panel_, wxID_ANY, wxDefaultPosition, wxSize(1, -1));
    sidebar_divider_->SetMinSize(wxSize(1, -1));
    sidebar_divider_->SetMaxSize(wxSize(1, -1));
    side_wrap->Add(side_col, 1, wxEXPAND);
    side_wrap->Add(sidebar_divider_, 0, wxEXPAND);
    sidebar_panel_->SetSizer(side_wrap);

    // ---- Inner Split (Entries List + Detail Pane) -------------------------------
    inner_split_ = new wxSplitterWindow(outer_split_, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxSP_LIVE_UPDATE | wxSP_NOBORDER);
    inner_split_->SetMinimumPaneSize(320);

    middle_panel_ = new wxPanel(inner_split_, wxID_ANY);
    auto* mid_wrap = new wxBoxSizer(wxHORIZONTAL);
    auto* mid_col = new wxBoxSizer(wxVERTICAL);

    // Command bar row 1: search + primary "+ New"
    auto* search_row = new wxBoxSizer(wxHORIZONTAL);
    search_box_ = new wxTextCtrl(middle_panel_, wxID_ANY, wxEmptyString);
    search_box_->SetMinSize(wxSize(-1, 30));
    search_box_->SetHint(wx_str(logic::strings::kSearchHint));
    clear_search_btn_ = make_secondary_button(middle_panel_, logic::strings::kBtnClear);
    clear_search_btn_->Hide();
    new_btn_ = make_primary_button(middle_panel_, std::string(logic::strings::kBtnNewEntry) + " ▾");
    search_row->Add(search_box_, 1, wxALIGN_CENTER_VERTICAL);
    search_row->Add(clear_search_btn_, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
    search_row->Add(new_btn_, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 8);
    mid_col->Add(search_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 14);
    mid_col->AddSpacer(10);

    // Command bar row 2: count + secondary tools
    auto* meta_row = new wxBoxSizer(wxHORIZONTAL);
    count_lbl_ = make_muted_label(middle_panel_, logic::strings::vault_count(0));
    empty_trash_btn_ = make_danger_button(middle_panel_, logic::strings::kBtnEmptyTrash);
    empty_trash_btn_->Hide();
    health_btn_ = make_secondary_button(middle_panel_, logic::strings::kBtnHealth);
    backups_btn_ = make_secondary_button(middle_panel_, logic::strings::kBtnBackups);
    more_btn_ = make_secondary_button(middle_panel_, std::string(logic::strings::kBtnMore) + " ▾");
    meta_row->Add(count_lbl_, 1, wxALIGN_CENTER_VERTICAL);
    meta_row->Add(empty_trash_btn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    meta_row->Add(health_btn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    meta_row->Add(backups_btn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    meta_row->Add(more_btn_, 0, wxALIGN_CENTER_VERTICAL);
    mid_col->Add(meta_row, 0, wxEXPAND | wxLEFT | wxRIGHT, 14);
    mid_col->AddSpacer(10);
    mid_col->Add(make_divider(middle_panel_), 0, wxEXPAND);
    mid_col->AddSpacer(6);

    empty_hint_lbl_ = make_muted_label(middle_panel_, logic::strings::kVaultEmpty, 240);
    empty_hint_lbl_->Hide();
    mid_col->Add(empty_hint_lbl_, 0, wxLEFT | wxRIGHT | wxBOTTOM, 14);

    entry_list_ = new EntryListBox(middle_panel_);
    mid_col->Add(entry_list_, 1, wxEXPAND);

    middle_divider_ = new wxPanel(middle_panel_, wxID_ANY, wxDefaultPosition, wxSize(1, -1));
    middle_divider_->SetMinSize(wxSize(1, -1));
    middle_divider_->SetMaxSize(wxSize(1, -1));
    mid_wrap->Add(mid_col, 1, wxEXPAND);
    mid_wrap->Add(middle_divider_, 0, wxEXPAND);
    middle_panel_->SetSizer(mid_wrap);

    // Detail Pane
    detail_pane_ = new EntryDetailPane(
        inner_split_, controller_,
        EntryDetailPane::Callbacks{
            .on_edit =
                [this](const std::string& id) {
                    if (auto saved = show_entry_editor_dialog(this, controller_, id, "", "")) {
                        reload_all(saved);
                    }
                },
            .on_changed = [this]() { reload_all(); },
            .on_favorite_toggled = [this](const std::string& id, bool) { reload_all(id); },
        });

    inner_split_->SplitVertically(middle_panel_, detail_pane_, 376);
    inner_split_->SetSashGravity(0.0);

    outer_split_->SplitVertically(sidebar_panel_, inner_split_, 196);
    outer_split_->SetSashGravity(0.0);

    root->Add(outer_split_, 1, wxEXPAND);
    SetSizer(root);

    // Bindings
    filter_list_->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { on_sidebar_select(); });
    filter_list_->Bind(wxEVT_CONTEXT_MENU,
                       [this](wxContextMenuEvent& ev) { on_sidebar_context_menu(ev); });
    new_group_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_new_group(); });
    new_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_new_entry_menu(); });
    health_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_health_report(); });
    backups_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        show_backups_dialog(this, controller_, [this]() { reload_all(); });
    });
    more_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_more_menu(); });
    empty_trash_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_empty_trash(); });

    search_box_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        clear_search_btn_->Show(!search_box_->GetValue().IsEmpty());
        middle_panel_->Layout();
        search_timer_.StartOnce(logic::kSearchDebounceMs);
    });
    clear_search_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        search_box_->ChangeValue(wxEmptyString);
        clear_search_btn_->Hide();
        middle_panel_->Layout();
        apply_selected_filter_and_search();
    });
    Bind(
        wxEVT_TIMER, [this](wxTimerEvent&) { apply_selected_filter_and_search(); },
        search_timer_.GetId());

    entry_list_->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) {
        const auto* e = entry_list_->selected_entry();
        if (e) {
            detail_pane_->load_entry(e->id);
        } else {
            detail_pane_->clear_entry();
        }
    });
    entry_list_->Bind(wxEVT_LISTBOX_DCLICK, [this](wxCommandEvent&) {
        const auto* e = entry_list_->selected_entry();
        if (e && !e->in_trash) {
            if (auto saved = show_entry_editor_dialog(this, controller_, e->id, "", "")) {
                reload_all(saved);
            }
        }
    });

    refresh_theme();
}

void VaultMainPanel::reload_all(const std::optional<std::string>& select_id) {
    if (!controller_.is_core_running() || !controller_.is_vault_unlocked()) {
        detail_pane_->clear_entry();
        return;
    }
    const int gen = ++list_gen_;
    controller_.run_async(
        [this]() {
            struct Bundle {
                std::expected<logic::VaultOverview, core::CoreError> overview;
                std::expected<std::vector<logic::GroupInfo>, core::CoreError> groups;
                std::expected<std::vector<logic::EntrySummary>, core::CoreError> entries;
            } out;
            out.overview = controller_.vault_api().overview();
            out.groups = controller_.vault_api().groups();
            logic::VaultQuery q;
            q.include_trash = true;
            out.entries = controller_.vault_api().list(q);
            return out;
        },
        [this, gen, select_id](auto res) {
            if (gen != list_gen_)
                return;
            if (res.groups)
                groups_ = std::move(*res.groups);
            if (res.entries)
                entries_ = std::move(*res.entries);
            rebuild_sidebar();
            apply_selected_filter_and_search();
            if (select_id) {
                entry_list_->select_entry_id(*select_id);
                detail_pane_->load_entry(*select_id);
            }
        });
}

void VaultMainPanel::rebuild_sidebar() {
    std::vector<VaultFilterItem> items;
    const auto& ov = controller_.vault_overview();
    const auto& cats = controller_.categories();

    const int all_cnt = ov.total > 0 ? ov.total : static_cast<int>(entries_.size());
    items.push_back({VaultFilterItem::Kind::Quick,
                     {logic::QuickFilterKind::All, ""},
                     "",
                     std::string(logic::strings::kFilterAll),
                     all_cnt,
                     0});
    items.push_back({VaultFilterItem::Kind::Quick,
                     {logic::QuickFilterKind::Favorites, ""},
                     "",
                     std::string(logic::strings::kFilterFavorites),
                     ov.favorites,
                     0});
    items.push_back({VaultFilterItem::Kind::Quick,
                     {logic::QuickFilterKind::Expiring, ""},
                     "",
                     std::string(logic::strings::kFilterExpiring),
                     0,
                     0});
    items.push_back({VaultFilterItem::Kind::Quick,
                     {logic::QuickFilterKind::Trash, ""},
                     "",
                     std::string(logic::strings::kFilterTrash),
                     ov.trash,
                     0});

    // Categories from core
    bool added_cat_hdr = false;
    for (const auto& c : cats) {
        const int cnt = ov.count_for_kind(c.kind);
        if (cnt <= 0)
            continue;
        if (!added_cat_hdr) {
            items.push_back({VaultFilterItem::Kind::Header,
                             {},
                             "__hdr__",
                             std::string(logic::strings::kCategoriesTitle),
                             -1,
                             0});
            added_cat_hdr = true;
        }
        items.push_back({VaultFilterItem::Kind::Category,
                         {logic::QuickFilterKind::Category, c.kind},
                         c.kind,
                         c.label,
                         cnt,
                         0});
    }

    // Tags
    if (!ov.tags.empty()) {
        items.push_back({VaultFilterItem::Kind::Header,
                         {},
                         "__hdr__",
                         std::string(logic::strings::kTagsFilterTitle),
                         -1,
                         0});
        for (const auto& t : ov.tags) {
            items.push_back({VaultFilterItem::Kind::Tag, {}, t.name, "#" + t.name, t.count, 0});
        }
    }

    // Groups
    const auto flat = logic::flatten_groups(groups_);
    if (!flat.empty()) {
        items.push_back({VaultFilterItem::Kind::Header,
                         {},
                         "__hdr__",
                         std::string(logic::strings::kGroupsTitle),
                         -1,
                         0});
        for (const auto& g : flat) {
            items.push_back({VaultFilterItem::Kind::Group, {}, g.id, g.name, g.entries, g.depth});
        }
    }

    int restore_sel = 0;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto& fi = items[i];
        if (fi.kind != VaultFilterItem::Kind::Header) {
            const bool match_tag = !active_tag_.empty() && fi.kind == VaultFilterItem::Kind::Tag &&
                                   fi.key == active_tag_;
            const bool match_group = !active_group_id_.empty() &&
                                     fi.kind == VaultFilterItem::Kind::Group &&
                                     fi.key == active_group_id_;
            const bool match_quick = active_tag_.empty() && active_group_id_.empty() &&
                                     fi.kind == VaultFilterItem::Kind::Quick &&
                                     fi.quick.kind == active_quick_.kind;
            const bool match_cat = active_tag_.empty() && active_group_id_.empty() &&
                                   fi.kind == VaultFilterItem::Kind::Category &&
                                   active_quick_.kind == logic::QuickFilterKind::Category &&
                                   fi.key == active_quick_.entry_kind;
            if (match_tag || match_group || match_quick || match_cat) {
                restore_sel = static_cast<int>(i);
            }
        }
    }
    filter_list_->set_items(std::move(items), restore_sel);
}

void VaultMainPanel::on_sidebar_select() {
    const int sel = filter_list_->GetSelection();
    const auto& items = filter_list_->items();
    if (sel < 0 || sel >= static_cast<int>(items.size()))
        return;
    const auto& fi = items[static_cast<std::size_t>(sel)];
    if (fi.kind == VaultFilterItem::Kind::Header) {
        filter_list_->set_valid_selection(filter_list_->last_valid_selection());
        return;
    }
    filter_list_->set_valid_selection(sel);
    if (fi.kind == VaultFilterItem::Kind::Tag) {
        active_quick_ = {logic::QuickFilterKind::All, ""};
        active_tag_ = fi.key;
        active_group_id_.clear();
    } else if (fi.kind == VaultFilterItem::Kind::Group) {
        active_quick_ = {logic::QuickFilterKind::All, ""};
        active_tag_.clear();
        active_group_id_ = fi.key;
    } else {
        active_quick_ = fi.quick;
        active_tag_.clear();
        active_group_id_.clear();
    }
    apply_selected_filter_and_search();
}

void VaultMainPanel::apply_selected_filter_and_search() {
    const std::string q = utf8_str(search_box_->GetValue());
    std::set<std::string> grp_set;
    const std::set<std::string>* grp_ptr = nullptr;
    if (!active_group_id_.empty()) {
        grp_set = logic::group_with_descendants(groups_, active_group_id_);
        grp_ptr = &grp_set;
    }

    auto filtered = logic::apply_client_filter(entries_, active_quick_, grp_ptr, q,
                                               static_cast<std::int64_t>(std::time(nullptr)));
    if (!active_tag_.empty()) {
        std::erase_if(filtered, [this](const logic::EntrySummary& e) {
            return std::find(e.tags.begin(), e.tags.end(), active_tag_) == e.tags.end();
        });
    }

    const auto prev_sel_ptr = entry_list_->selected_entry();
    const std::string prev_id = prev_sel_ptr ? prev_sel_ptr->id : std::string{};

    entry_list_->set_entries(filtered, controller_.categories());
    count_lbl_->SetLabel(wx_str(logic::strings::vault_count(static_cast<int>(filtered.size()))));

    const bool is_trash = (active_quick_.kind == logic::QuickFilterKind::Trash);
    empty_trash_btn_->Show(is_trash && !filtered.empty());

    if (filtered.empty()) {
        empty_hint_lbl_->SetLabel(wx_str(is_trash ? logic::strings::kVaultTrashEmpty
                                                  : (q.empty() ? logic::strings::kVaultEmpty
                                                               : logic::strings::kVaultNoMatches)));
        empty_hint_lbl_->Show();
        detail_pane_->clear_entry();
    } else {
        empty_hint_lbl_->Hide();
        if (!prev_id.empty()) {
            entry_list_->select_entry_id(prev_id);
        }
        if (entry_list_->GetSelection() == wxNOT_FOUND) {
            entry_list_->SetSelection(0);
            detail_pane_->load_entry(filtered.front().id);
        }
    }
    middle_panel_->Layout();
}

void VaultMainPanel::focus_search() {
    if (search_box_) {
        search_box_->SetFocus();
        search_box_->SelectAll();
    }
}

void VaultMainPanel::on_new_entry_menu() {
    wxMenu menu;
    const auto& cats = controller_.categories();
    std::vector<std::string> kinds;
    if (cats.empty()) {
        kinds = {"login", "secret", "note", "ssh"};
        for (std::size_t i = 0; i < kinds.size(); ++i) {
            menu.Append(kMenuCatBase + static_cast<int>(i),
                        wx_str(logic::kind_display_label(kinds[i])));
        }
    } else {
        for (std::size_t i = 0; i < cats.size(); ++i) {
            kinds.push_back(cats[i].kind);
            menu.Append(kMenuCatBase + static_cast<int>(i), wx_str(cats[i].label));
        }
    }
    menu.AppendSeparator();
    menu.Append(kMenuSshImport, wx_str(logic::strings::kSshMenuImport));
    menu.Append(kMenuSshGenerate, wx_str(logic::strings::kSshMenuGenerate));
    menu.Append(kMenuSshMigrate, wx_str(logic::strings::kSshMenuMigrate));

    menu.Bind(wxEVT_MENU, [this, kinds](wxCommandEvent& ev) {
        const int id = ev.GetId();
        if (id == kMenuSshImport) {
            if (show_ssh_import_dialog(this, controller_, active_group_id_))
                reload_all();
        } else if (id == kMenuSshGenerate) {
            if (show_ssh_generate_dialog(this, controller_, active_group_id_))
                reload_all();
        } else if (id == kMenuSshMigrate) {
            if (show_ssh_migrate_dialog(this, controller_))
                reload_all();
        } else if (id >= kMenuCatBase && id < kMenuCatBase + static_cast<int>(kinds.size())) {
            const std::string& kind = kinds[static_cast<std::size_t>(id - kMenuCatBase)];
            if (auto created_id =
                    show_entry_editor_dialog(this, controller_, "", kind, active_group_id_)) {
                reload_all(created_id);
            }
        }
    });
    PopupMenu(&menu, new_btn_->GetPosition() + wxPoint(0, new_btn_->GetSize().GetHeight()));
}

void VaultMainPanel::on_more_menu() {
    wxMenu menu;
    menu.Append(kMenuImport, wx_str(logic::strings::kBtnImport));
    menu.Append(kMenuExport, wx_str(logic::strings::kBtnExport));
    menu.AppendSeparator();
    menu.Append(kMenuChangeMaster, wx_str(logic::strings::kBtnChangeMaster));
    menu.Append(kMenuVaultSettings, wx_str(logic::strings::kBtnVaultSettings));
    menu.Bind(wxEVT_MENU, [this](wxCommandEvent& ev) {
        switch (ev.GetId()) {
        case kMenuImport:
            show_import_dialog(this, controller_, [this]() { reload_all(); });
            break;
        case kMenuExport:
            show_export_dialog(this, controller_);
            break;
        case kMenuChangeMaster:
            show_change_master_dialog(this, controller_);
            break;
        case kMenuVaultSettings:
            show_vault_settings_dialog(this, controller_);
            break;
        default:
            break;
        }
    });
    PopupMenu(&menu, more_btn_->GetPosition() + wxPoint(0, more_btn_->GetSize().GetHeight()));
}

void VaultMainPanel::on_sidebar_context_menu(wxContextMenuEvent& ev) {
    const wxPoint screen_pt = ev.GetPosition();
    if (screen_pt != wxDefaultPosition) {
        const int hit = filter_list_->hit_test_index(filter_list_->ScreenToClient(screen_pt));
        const auto& items = filter_list_->items();
        if (hit >= 0 && static_cast<std::size_t>(hit) < items.size() &&
            items[static_cast<std::size_t>(hit)].kind != VaultFilterItem::Kind::Header) {
            filter_list_->set_valid_selection(hit);
            on_sidebar_select();
        }
    }
    const VaultFilterItem* fi = filter_list_->selected_item();
    if (!fi || fi->kind != VaultFilterItem::Kind::Group)
        return;

    wxMenu menu;
    menu.Append(kMenuRenameGroup, wx_str(logic::strings::kBtnRenameGroup));
    menu.Append(kMenuDeleteGroup, wx_str(logic::strings::kBtnDeleteGroup));
    menu.Bind(wxEVT_MENU, [this, gid = fi->key, raw_name = fi->label](wxCommandEvent& ev_cmd) {
        if (ev_cmd.GetId() == kMenuRenameGroup)
            on_rename_group(gid, raw_name);
        if (ev_cmd.GetId() == kMenuDeleteGroup)
            on_delete_group(gid);
    });
    filter_list_->PopupMenu(&menu);
}

void VaultMainPanel::on_new_group() {
    auto name = prompt_text_dialog(
        this, &controller_, logic::strings::kBtnNewGroup, logic::strings::kGroupNamePrompt, "",
        logic::strings::kBtnOk, [](std::string_view v) { return logic::normalize_group_name(v); },
        logic::strings::kGroupNameInvalid);
    if (!name)
        return;
    controller_.run_async(
        [this, nm = *name]() { return controller_.vault_api().group_add(active_group_id_, nm); },
        [this](std::expected<std::string, core::CoreError> res) {
            if (!res) {
                controller_.show_status(logic::error_for_vault(res.error().code),
                                        StatusKind::Error);
                return;
            }
            active_group_id_ = *res;
            reload_all();
        });
}

void VaultMainPanel::on_rename_group(const std::string& group_id, const std::string& cur_name) {
    auto name = prompt_text_dialog(
        this, &controller_, logic::strings::kBtnRenameGroup, logic::strings::kGroupNamePrompt,
        cur_name, logic::strings::kBtnOk,
        [](std::string_view v) { return logic::normalize_group_name(v); },
        logic::strings::kGroupNameInvalid);
    if (!name)
        return;
    controller_.run_async(
        [this, group_id, nm = *name]() {
            return controller_.vault_api().group_rename(group_id, nm);
        },
        [this](std::expected<void, core::CoreError> res) {
            if (!res) {
                controller_.show_status(logic::error_for_vault(res.error().code),
                                        StatusKind::Error);
                return;
            }
            reload_all();
        });
}

void VaultMainPanel::on_delete_group(const std::string& group_id) {
    controller_.run_async(
        [this, group_id]() { return controller_.vault_api().group_delete(group_id); },
        [this, group_id](std::expected<void, core::CoreError> res) {
            if (!res) {
                controller_.show_status(logic::strings::kGroupDeleteHint, StatusKind::Warning);
                return;
            }
            if (active_group_id_ == group_id)
                active_group_id_.clear();
            reload_all();
        });
}

void VaultMainPanel::on_empty_trash() {
    const int n = controller_.vault_overview().trash;
    if (n <= 0) {
        controller_.show_status(logic::strings::kTrashAlreadyEmpty, StatusKind::Info);
        return;
    }
    if (!confirm_dialog(this, &controller_, logic::strings::kConfirmTitle,
                        logic::strings::empty_trash_confirm(n), logic::strings::kBtnEmptyTrash,
                        true)) {
        return;
    }
    controller_.run_async([this]() { return controller_.vault_api().empty_trash(); },
                          [this](std::expected<int, core::CoreError> res) {
                              if (!res) {
                                  controller_.show_status(logic::error_for_vault(res.error().code),
                                                          StatusKind::Error);
                                  return;
                              }
                              controller_.show_status(logic::strings::trash_emptied(*res),
                                                      StatusKind::Success);
                              reload_all();
                          });
}

void VaultMainPanel::on_health_report() {
    if (auto jump_id = show_health_dialog(this, controller_)) {
        active_quick_ = {logic::QuickFilterKind::All, ""};
        active_tag_.clear();
        active_group_id_.clear();
        reload_all(jump_id);
    }
}

void VaultMainPanel::refresh_theme() {
    const auto& pal = theme();
    SetBackgroundColour(pal.bg_window);
    sidebar_panel_->SetBackgroundColour(pal.bg_sidebar);
    if (sidebar_divider_)
        sidebar_divider_->SetBackgroundColour(pal.border);
    filter_list_->SetBackgroundColour(pal.bg_sidebar);
    filter_list_->SetForegroundColour(pal.text_primary);
    filter_list_->Refresh();
    middle_panel_->SetBackgroundColour(pal.bg_card);
    if (middle_divider_)
        middle_divider_->SetBackgroundColour(pal.border);
    entry_list_->SetBackgroundColour(pal.bg_card);
    entry_list_->Refresh();
    detail_pane_->refresh_theme();
    Refresh();
}

} // namespace moonpassword::ui
