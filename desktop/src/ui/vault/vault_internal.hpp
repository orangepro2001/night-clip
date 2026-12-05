#pragma once

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <wx/button.h>
#include <wx/listbox.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/timer.h>
#include <wx/vlbox.h>

#include "moonpassword/logic/models.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/app_controller.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

struct VaultFilterItem {
    enum class Kind : std::uint8_t { Header, Quick, Category, Tag, Group };
    Kind kind{Kind::Quick};
    logic::QuickFilter quick;
    std::string key;
    std::string label;
    int count{0};
    int depth{0};
};

class FilterListBox final : public wxVListBox {
  public:
    explicit FilterListBox(wxWindow* parent);

    void set_items(std::vector<VaultFilterItem> items, int initial_sel = 0);
    [[nodiscard]] const std::vector<VaultFilterItem>& items() const noexcept { return items_; }
    [[nodiscard]] const VaultFilterItem* selected_item() const noexcept;
    [[nodiscard]] int hit_test_index(wxPoint client_pos) const;
    [[nodiscard]] int last_valid_selection() const noexcept { return last_valid_sel_; }
    void set_valid_selection(int idx);

  protected:
    void OnDrawBackground(wxDC& dc, const wxRect& rect, std::size_t n) const override;
    void OnDrawItem(wxDC& dc, const wxRect& rect, std::size_t n) const override;
    [[nodiscard]] wxCoord OnMeasureItem(std::size_t n) const override;

  private:
    std::vector<VaultFilterItem> items_;
    int hovered_{-1};
    int last_valid_sel_{0};
};

class EntryListBox final : public wxVListBox {
  public:
    explicit EntryListBox(wxWindow* parent);

    void set_entries(std::vector<logic::EntrySummary> entries,
                     std::vector<logic::CategorySpec> categories);
    void select_entry_id(std::string_view id);
    [[nodiscard]] const logic::EntrySummary* selected_entry() const noexcept;
    [[nodiscard]] int hovered_index() const noexcept { return hovered_; }

  protected:
    void OnDrawBackground(wxDC& dc, const wxRect& rect, std::size_t n) const override;
    void OnDrawItem(wxDC& dc, const wxRect& rect, std::size_t n) const override;
    [[nodiscard]] wxCoord OnMeasureItem(std::size_t n) const override;

  private:
    std::vector<logic::EntrySummary> entries_;
    std::vector<logic::CategorySpec> categories_;
    int hovered_{-1};
};

class EntryDetailPane final : public wxPanel {
  public:
    struct Callbacks {
        std::function<void(const std::string& id)> on_edit;
        std::function<void()> on_changed;
        std::function<void(const std::string& id, bool fav)> on_favorite_toggled;
    };

    EntryDetailPane(wxWindow* parent, AppController& controller, Callbacks callbacks);
    ~EntryDetailPane() override;

    void load_entry(std::string_view entry_id);
    void clear_entry();
    void refresh_theme();

  private:
    void render_detail();
    void rebuild_fields();
    void rebuild_ssh_section();
    void rebuild_attachments();
    void rebuild_password_history();
    void rebuild_version_history();
    void toggle_reveal_field(const logic::DetailRow& row);
    void copy_detail_row(const logic::DetailRow& row);
    void refresh_totp();
    void tick_totp_and_reveal();
    void on_toggle_favorite();
    void on_delete_or_permanent();
    void on_restore_from_trash();
    void on_normalize_ssh();
    void on_write_pub();
    void on_add_attachment();
    void on_save_attachment(const std::string& name);
    void on_remove_attachment(const std::string& name);
    void on_restore_version(int index);
    void register_wrap_label(wxStaticText* lbl, const wxString& raw, int inset);
    void schedule_relayout(bool force);
    void relayout_responsive(bool force);

    AppController& controller_;
    Callbacks callbacks_;

    wxPanel* empty_panel_{nullptr};
    wxStaticBitmap* empty_icon_{nullptr};
    wxPanel* detail_container_{nullptr};
    wxPanel* detail_header_{nullptr};
    wxSizerItem* h_left_spacer_{nullptr};
    wxSizerItem* h_right_spacer_{nullptr};
    wxScrolledWindow* scroll_{nullptr};
    wxSizerItem* s_left_spacer_{nullptr};
    wxSizerItem* s_right_spacer_{nullptr};
    wxBoxSizer* content_col_{nullptr};

    wxStaticBitmap* icon_bmp_{nullptr};
    wxStaticText* title_lbl_{nullptr};
    wxStaticText* badge_lbl_{nullptr};
    wxButton* fav_btn_{nullptr};
    wxButton* edit_btn_{nullptr};
    wxButton* delete_btn_{nullptr};
    wxButton* restore_btn_{nullptr};

    wxBoxSizer* fields_sizer_{nullptr};
    CardPanel* totp_card_{nullptr};
    TotpRing* totp_ring_{nullptr};
    CardPanel* ssh_card_{nullptr};
    wxBoxSizer* ssh_body_{nullptr};
    CardPanel* notes_card_{nullptr};
    wxBoxSizer* notes_body_{nullptr};
    CardPanel* attach_card_{nullptr};
    wxBoxSizer* attach_body_{nullptr};
    CardPanel* pw_hist_card_{nullptr};
    wxBoxSizer* pw_hist_body_{nullptr};
    CardPanel* ver_hist_card_{nullptr};
    wxBoxSizer* ver_hist_body_{nullptr};
    CardPanel* meta_card_{nullptr};
    wxBoxSizer* meta_body_{nullptr};

    std::string entry_id_;
    int load_gen_{0};
    std::optional<logic::EntryDetail> detail_;
    std::vector<logic::DetailRow> rows_;
    std::unordered_map<std::string, std::string> revealed_values_;
    std::vector<logic::PasswordChange> pw_history_;
    std::set<std::size_t> pw_hist_revealed_;
    std::vector<logic::VersionInfo> versions_;

    logic::RevealState reveal_state_;
    logic::TotpCountdown totp_countdown_;
    wxTimer tick_timer_;
    bool totp_fetching_{false};

    wxString raw_title_;
    wxString raw_badge_;
    std::vector<ResponsiveLabel> wrap_labels_;
    int last_layout_w_{0};
    bool relayout_queued_{false};
    bool relayout_force_{false};
};

class VaultMainPanel final : public wxPanel {
  public:
    VaultMainPanel(wxWindow* parent, AppController& controller);

    void reload_all(const std::optional<std::string>& select_id = std::nullopt);
    void focus_search();
    void refresh_theme();

  private:
    void rebuild_sidebar();
    void refresh_entries(std::optional<std::string> select_id = std::nullopt);
    void apply_selected_filter_and_search();
    void on_new_entry_menu();
    void on_more_menu();
    void on_sidebar_select();
    void on_sidebar_context_menu(wxContextMenuEvent& ev);
    void on_new_group();
    void on_rename_group(const std::string& group_id, const std::string& cur_name);
    void on_delete_group(const std::string& group_id);
    void on_empty_trash();
    void on_health_report();

    AppController& controller_;

    wxSplitterWindow* outer_split_{nullptr};
    wxSplitterWindow* inner_split_{nullptr};

    wxPanel* sidebar_panel_{nullptr};
    wxPanel* sidebar_divider_{nullptr};
    FilterListBox* filter_list_{nullptr};
    wxButton* new_group_btn_{nullptr};

    wxPanel* middle_panel_{nullptr};
    wxPanel* middle_divider_{nullptr};
    wxTextCtrl* search_box_{nullptr};
    wxButton* clear_search_btn_{nullptr};
    wxButton* new_btn_{nullptr};
    wxButton* health_btn_{nullptr};
    wxButton* backups_btn_{nullptr};
    wxButton* more_btn_{nullptr};
    wxButton* empty_trash_btn_{nullptr};
    wxStaticText* count_lbl_{nullptr};
    wxStaticText* empty_hint_lbl_{nullptr};
    EntryListBox* entry_list_{nullptr};

    EntryDetailPane* detail_pane_{nullptr};

    std::vector<logic::GroupInfo> groups_;
    std::vector<logic::EntrySummary> entries_;

    logic::QuickFilter active_quick_;
    std::string active_tag_;
    std::string active_group_id_;
    int list_gen_{0};
    wxTimer search_timer_;
};

} // namespace moonpassword::ui
