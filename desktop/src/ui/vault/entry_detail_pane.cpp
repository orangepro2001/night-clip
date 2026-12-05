#include "vault/vault_internal.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>

#include <wx/checkbox.h>
#include <wx/filedlg.h>
#include <wx/statbmp.h>
#include <wx/wrapsizer.h>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/key_store.hpp"
#include "moonpassword/logic/ssh_logic.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/vault_logic.hpp"
#include "moonpassword/ui/icons.hpp"
#include "moonpassword/ui/ssh_views.hpp"
#include "moonpassword/ui/theme.hpp"
#include "moonpassword/ui/vault_views.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

namespace {

constexpr int kScrollPad = 22;
constexpr int kMaxDetailWidth = 720;
constexpr int kCardInset = 38;

} // namespace

EntryDetailPane::EntryDetailPane(wxWindow* parent, AppController& controller, Callbacks callbacks)
    : wxPanel(parent, wxID_ANY), controller_(controller), callbacks_(std::move(callbacks)),
      tick_timer_(this) {
    auto* root = new wxBoxSizer(wxVERTICAL);

    // ---- Empty state ------------------------------------------------------------
    empty_panel_ = new wxPanel(this, wxID_ANY);
    auto* emp_col = new wxBoxSizer(wxVERTICAL);
    emp_col->AddStretchSpacer(2);
    empty_icon_ =
        new wxStaticBitmap(empty_panel_, wxID_ANY, icons::bundle("vault", 36, theme().text_muted));
    emp_col->Add(empty_icon_, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 12);
    emp_col->Add(make_title_label(empty_panel_, logic::strings::kDetailEmptyTitle), 0,
                 wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 6);
    emp_col->Add(make_muted_label(empty_panel_, logic::strings::kDetailEmpty), 0,
                 wxALIGN_CENTER_HORIZONTAL);
    emp_col->AddStretchSpacer(3);
    empty_panel_->SetSizer(emp_col);

    // ---- Sticky header + Scrollable detail body ---------------------------------
    detail_container_ = new wxPanel(this, wxID_ANY);
    auto* det_root = new wxBoxSizer(wxVERTICAL);

    detail_header_ = new wxPanel(detail_container_, wxID_ANY);
    auto* header_inner = new wxBoxSizer(wxVERTICAL);

    auto* hdr_id_row = new wxBoxSizer(wxHORIZONTAL);
    icon_bmp_ =
        new wxStaticBitmap(detail_header_, wxID_ANY, icons::bundle("login", 28, theme().accent));
    auto* hdr_text = new wxBoxSizer(wxVERTICAL);
    title_lbl_ = make_title_label(detail_header_, "");
    title_lbl_->SetMinSize(wxSize(0, -1));
    badge_lbl_ = make_muted_label(detail_header_, "");
    badge_lbl_->SetMinSize(wxSize(0, -1));
    hdr_text->Add(title_lbl_, 0, wxEXPAND | wxBOTTOM, 2);
    hdr_text->Add(badge_lbl_, 0, wxEXPAND);
    hdr_id_row->Add(icon_bmp_, 0, wxALIGN_TOP | wxRIGHT, 12);
    hdr_id_row->Add(hdr_text, 1, wxALIGN_CENTER_VERTICAL);
    header_inner->Add(hdr_id_row, 0, wxEXPAND | wxBOTTOM, 10);

    auto* hdr_act_row = new wxWrapSizer(wxHORIZONTAL);
    fav_btn_ = make_secondary_button(detail_header_, logic::strings::kBtnFavoriteAdd);
    edit_btn_ = make_secondary_button(detail_header_, logic::strings::kBtnEditEntry);
    restore_btn_ = make_primary_button(detail_header_, logic::strings::kBtnRestoreEntry);
    delete_btn_ = make_danger_button(detail_header_, logic::strings::kBtnDeleteEntry);
    hdr_act_row->Add(fav_btn_, 0, wxRIGHT | wxBOTTOM, 6);
    hdr_act_row->Add(edit_btn_, 0, wxRIGHT | wxBOTTOM, 6);
    hdr_act_row->Add(restore_btn_, 0, wxRIGHT | wxBOTTOM, 6);
    hdr_act_row->Add(delete_btn_, 0, wxRIGHT | wxBOTTOM, 6);
    header_inner->Add(hdr_act_row, 0, wxEXPAND);

    auto* h_outer = new wxBoxSizer(wxHORIZONTAL);
    h_left_spacer_ = h_outer->AddSpacer(kScrollPad);
    h_outer->Add(header_inner, 1, wxEXPAND | wxTOP | wxBOTTOM, 16);
    h_right_spacer_ = h_outer->AddSpacer(kScrollPad);
    detail_header_->SetSizer(h_outer);

    scroll_ = new wxScrolledWindow(detail_container_, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                   wxVSCROLL);
    scroll_->SetScrollRate(0, 16);
    content_col_ = new wxBoxSizer(wxVERTICAL);

    fields_sizer_ = new wxBoxSizer(wxVERTICAL);
    content_col_->Add(fields_sizer_, 0, wxEXPAND | wxBOTTOM, 14);

    totp_card_ = new CardPanel(scroll_, wx_str(logic::strings::kTotpTitle));
    totp_ring_ = new TotpRing(totp_card_);
    totp_ring_->set_on_copy([this](const std::string& code) {
        controller_.copy_sensitive(code, logic::strings::kLabelTotp);
    });
    totp_card_->body_sizer()->Add(totp_ring_, 0, wxEXPAND);
    totp_card_->Hide();
    content_col_->Add(totp_card_, 0, wxEXPAND | wxBOTTOM, 14);

    ssh_card_ = new CardPanel(scroll_, wx_str(logic::strings::kKindSsh));
    ssh_body_ = ssh_card_->body_sizer();
    ssh_card_->Hide();
    content_col_->Add(ssh_card_, 0, wxEXPAND | wxBOTTOM, 14);

    notes_card_ = new CardPanel(scroll_, wx_str(logic::strings::kLabelNotes));
    notes_body_ = notes_card_->body_sizer();
    notes_card_->Hide();
    content_col_->Add(notes_card_, 0, wxEXPAND | wxBOTTOM, 14);

    attach_card_ = new CardPanel(scroll_, wx_str(logic::strings::kAttachmentsTitle));
    attach_body_ = attach_card_->body_sizer();
    content_col_->Add(attach_card_, 0, wxEXPAND | wxBOTTOM, 14);

    pw_hist_card_ = new CardPanel(scroll_, wx_str(logic::strings::kPasswordHistoryTitle));
    pw_hist_body_ = pw_hist_card_->body_sizer();
    pw_hist_card_->Hide();
    content_col_->Add(pw_hist_card_, 0, wxEXPAND | wxBOTTOM, 14);

    ver_hist_card_ = new CardPanel(scroll_, wx_str(logic::strings::kHistoryTitle));
    ver_hist_body_ = ver_hist_card_->body_sizer();
    ver_hist_card_->Hide();
    content_col_->Add(ver_hist_card_, 0, wxEXPAND | wxBOTTOM, 14);

    meta_card_ = new CardPanel(scroll_);
    meta_body_ = meta_card_->body_sizer();
    content_col_->Add(meta_card_, 0, wxEXPAND);

    auto* s_outer = new wxBoxSizer(wxHORIZONTAL);
    s_left_spacer_ = s_outer->AddSpacer(kScrollPad);
    s_outer->Add(content_col_, 1, wxEXPAND | wxTOP | wxBOTTOM, 20);
    s_right_spacer_ = s_outer->AddSpacer(kScrollPad);
    scroll_->SetSizer(s_outer);
    scroll_->Bind(wxEVT_SIZE, [this](wxSizeEvent& ev) {
        ev.Skip();
        schedule_relayout(false);
    });

    det_root->Add(detail_header_, 0, wxEXPAND);
    det_root->Add(make_divider(detail_container_), 0, wxEXPAND);
    det_root->Add(scroll_, 1, wxEXPAND);
    detail_container_->SetSizer(det_root);
    detail_container_->Hide();

    root->Add(empty_panel_, 1, wxEXPAND);
    root->Add(detail_container_, 1, wxEXPAND);
    SetSizer(root);

    fav_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_toggle_favorite(); });
    edit_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (detail_ && callbacks_.on_edit) {
            callbacks_.on_edit(detail_->id());
        }
    });
    restore_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_restore_from_trash(); });
    delete_btn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_delete_or_permanent(); });
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { tick_totp_and_reveal(); }, tick_timer_.GetId());

    refresh_theme();
}

EntryDetailPane::~EntryDetailPane() { clear_entry(); }

void EntryDetailPane::register_wrap_label(wxStaticText* lbl, const wxString& raw, int inset) {
    if (!lbl)
        return;
    lbl->SetMinSize(wxSize(0, -1));
    wrap_labels_.push_back(ResponsiveLabel{wxWeakRef<wxStaticText>(lbl), raw, inset});
}

void EntryDetailPane::schedule_relayout(bool force) {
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

void EntryDetailPane::relayout_responsive(bool force) {
    if (!detail_container_ || !detail_container_->IsShown() || !scroll_)
        return;
    const int cw = scroll_->GetClientSize().GetWidth();
    if (cw < 160)
        return;
    if (!force && cw == last_layout_w_)
        return;
    last_layout_w_ = cw;

    const int content_w = std::min(kMaxDetailWidth, std::max(140, cw - kScrollPad * 2));
    const int side_pad = std::max(kScrollPad, (cw - content_w) / 2);
    if (s_left_spacer_)
        s_left_spacer_->AssignSpacer(side_pad, 0);
    if (s_right_spacer_)
        s_right_spacer_->AssignSpacer(side_pad, 0);

    if (detail_header_) {
        const int hw = detail_header_->GetClientSize().GetWidth();
        const int h_content_w = std::min(kMaxDetailWidth, std::max(140, hw - kScrollPad * 2));
        const int h_side = std::max(kScrollPad, (hw - h_content_w) / 2);
        if (h_left_spacer_)
            h_left_spacer_->AssignSpacer(h_side, 0);
        if (h_right_spacer_)
            h_right_spacer_->AssignSpacer(h_side, 0);
    }

    apply_responsive_wraps(wrap_labels_, content_w, 4);
    content_col_->SetMinSize(wxSize(content_w, -1));
    if (detail_header_)
        detail_header_->Layout();
    detail_container_->Layout();
    scroll_->FitInside();
    const wxSize vs = scroll_->GetVirtualSize();
    if (vs.GetWidth() != cw) {
        scroll_->SetVirtualSize(cw, vs.GetHeight());
    }
    scroll_->Layout();
}

void EntryDetailPane::clear_entry() {
    ++load_gen_;
    tick_timer_.Stop();
    entry_id_.clear();
    detail_.reset();
    rows_.clear();
    wrap_labels_.clear();
    raw_title_.Clear();
    raw_badge_.Clear();
    last_layout_w_ = 0;
    for (auto& [_, val] : revealed_values_) {
        logic::secure_zero_string(val);
    }
    revealed_values_.clear();
    for (auto& ch : pw_history_) {
        ch.wipe();
    }
    pw_history_.clear();
    pw_hist_revealed_.clear();
    versions_.clear();
    reveal_state_.clear();
    totp_countdown_.clear();
    totp_fetching_ = false;

    if (detail_container_)
        detail_container_->Hide();
    if (empty_panel_)
        empty_panel_->Show();
    Layout();
}

void EntryDetailPane::load_entry(std::string_view entry_id) {
    if (entry_id.empty()) {
        clear_entry();
        return;
    }
    if (entry_id != entry_id_) {
        for (auto& [_, val] : revealed_values_)
            logic::secure_zero_string(val);
        revealed_values_.clear();
        pw_hist_revealed_.clear();
        reveal_state_.select_entry(entry_id);
        totp_countdown_.clear();
    }
    entry_id_ = std::string(entry_id);
    const int gen = ++load_gen_;
    const std::string target_id = entry_id_;

    controller_.run_async(
        [this, target_id]() {
            struct Bundle {
                std::expected<logic::EntryDetail, core::CoreError> detail;
                std::vector<logic::PasswordChange> pw_hist;
                std::vector<logic::VersionInfo> versions;
            } out;
            out.detail = controller_.vault_api().get(target_id);
            if (out.detail) {
                if (auto ph = controller_.vault_api().password_history(target_id)) {
                    out.pw_hist = std::move(*ph);
                }
                if (auto vh = controller_.vault_api().history(target_id)) {
                    out.versions = std::move(*vh);
                }
            }
            return out;
        },
        [this, gen](auto res) {
            if (gen != load_gen_) {
                for (auto& p : res.pw_hist)
                    p.wipe();
                return;
            }
            if (!res.detail) {
                clear_entry();
                return;
            }
            detail_ = std::move(*res.detail);
            pw_history_ = std::move(res.pw_hist);
            versions_ = std::move(res.versions);
            render_detail();
        });
}

void EntryDetailPane::render_detail() {
    if (!detail_)
        return;
    wrap_labels_.clear();
    const auto& d = *detail_;
    const auto& cats = controller_.categories();
    const logic::CategorySpec* spec = nullptr;
    for (const auto& c : cats) {
        if (c.kind == d.summary.kind) {
            spec = &c;
            break;
        }
    }

    const std::string icon_name = logic::kind_icon_name(d.summary.kind, cats);
    icon_bmp_->SetBitmap(icons::bundle(icon_name, 28, theme().accent));
    raw_title_ =
        wx_str(d.summary.title.empty() ? std::string(logic::strings::kUntitled) : d.summary.title);
    title_lbl_->SetLabel(raw_title_);
    register_wrap_label(title_lbl_, raw_title_, 44);

    std::string badge = logic::kind_display_label(d.summary.kind, cats);
    if (d.summary.in_trash) {
        badge += " · " + std::string(logic::strings::kInTrashLabel);
    }
    raw_badge_ = wx_str(badge);
    badge_lbl_->SetLabel(raw_badge_);
    register_wrap_label(badge_lbl_, raw_badge_, 44);

    fav_btn_->SetLabel(wx_str(d.summary.favorite ? logic::strings::kBtnFavoriteRemove
                                                 : logic::strings::kBtnFavoriteAdd));
    restore_btn_->Show(d.summary.in_trash);
    edit_btn_->Show(!d.summary.in_trash);
    delete_btn_->SetLabel(wx_str(d.summary.in_trash ? logic::strings::kBtnDeletePermanent
                                                    : logic::strings::kBtnDeleteEntry));

    rows_ = logic::build_detail_rows(d, spec);
    rebuild_fields();

    if (d.summary.has_totp && !d.summary.in_trash) {
        totp_card_->Show();
        refresh_totp();
    } else {
        totp_card_->Hide();
        totp_countdown_.clear();
    }

    rebuild_ssh_section();

    notes_body_->Clear(true);
    if (!d.notes.empty()) {
        auto* nbox = new wxTextCtrl(notes_card_, wxID_ANY, wx_str(d.notes), wxDefaultPosition,
                                    wxSize(-1, 90), wxTE_MULTILINE | wxTE_READONLY);
        notes_body_->Add(nbox, 0, wxEXPAND | wxBOTTOM, 8);
        auto* copy_n = make_secondary_button(notes_card_, logic::strings::kBtnCopyField);
        copy_n->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (detail_)
                controller_.copy_sensitive(detail_->notes, logic::strings::kLabelNotes);
        });
        notes_body_->Add(copy_n, 0, wxALIGN_RIGHT);
        notes_card_->Show();
    } else {
        notes_card_->Hide();
    }

    rebuild_attachments();
    rebuild_password_history();
    rebuild_version_history();

    meta_body_->Clear(true);
    if (d.has_password) {
        auto* sb = new StrengthBar(meta_card_);
        sb->set_strength(d.strength);
        meta_body_->Add(sb, 0, wxEXPAND | wxBOTTOM, 10);
    }
    if (!d.summary.tags.empty()) {
        std::string tags_joined;
        for (const auto& t : d.summary.tags) {
            if (!tags_joined.empty())
                tags_joined += ", ";
            tags_joined += t;
        }
        const wxString tags_txt =
            wx_str(std::string(logic::strings::kLabelTagsShort) + ": " + tags_joined);
        auto* tags_lbl = make_muted_label(meta_card_, tags_txt.ToStdString());
        register_wrap_label(tags_lbl, tags_txt, kCardInset);
        meta_body_->Add(tags_lbl, 0, wxEXPAND | wxBOTTOM, 4);
    }
    if (d.created_at > 0) {
        meta_body_->Add(
            make_muted_label(meta_card_, std::string(logic::strings::kLabelCreated) + ": " +
                                             logic::format_local_datetime(d.created_at)),
            0, wxBOTTOM, 4);
    }
    if (d.summary.modified_at > 0) {
        meta_body_->Add(
            make_muted_label(meta_card_, std::string(logic::strings::kLabelModified) + ": " +
                                             logic::format_local_datetime(d.summary.modified_at)),
            0, wxBOTTOM, 4);
    }
    if (d.summary.expires_at > 0) {
        meta_body_->Add(
            make_muted_label(meta_card_, std::string(logic::strings::kLabelExpiresAt) + ": " +
                                             logic::format_local_date(d.summary.expires_at)),
            0);
    }

    empty_panel_->Hide();
    detail_container_->Show();
    last_layout_w_ = 0;
    Layout();
    relayout_responsive(true);
    schedule_relayout(true);

    if (d.summary.has_totp || !revealed_values_.empty()) {
        if (!tick_timer_.IsRunning())
            tick_timer_.Start(500);
    } else {
        tick_timer_.Stop();
    }
}

void EntryDetailPane::rebuild_fields() {
    fields_sizer_->Clear(true);
    if (rows_.empty())
        return;

    auto* card = new CardPanel(scroll_);
    auto* body = card->body_sizer();
    const auto now = logic::RevealState::Clock::now();

    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const auto& r = rows_[i];
        auto* top_row = new wxBoxSizer(wxHORIZONTAL);
        top_row->Add(make_muted_label(card, r.label), 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

        if (r.kind == logic::DetailKind::Link && logic::is_safe_web_url(r.known_value)) {
            auto* open_btn = make_secondary_button(card, logic::strings::kBtnOpenUrl);
            open_btn->Bind(wxEVT_BUTTON, [this, url = r.known_value](wxCommandEvent&) {
                if (auto err = controller_.open_web_url(url)) {
                    controller_.show_status(*err, StatusKind::Warning);
                }
            });
            top_row->Add(open_btn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        }

        const auto now_copy = now;
        if (r.concealed) {
            const bool is_shown = reveal_state_.is_revealed(r.key, now_copy);
            auto* rev_btn = make_secondary_button(card, is_shown ? logic::strings::kBtnHide
                                                                 : logic::strings::kBtnReveal);
            rev_btn->Bind(wxEVT_BUTTON, [this, r](wxCommandEvent&) { toggle_reveal_field(r); });
            top_row->Add(rev_btn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        }

        if (r.can_copy) {
            auto* copy_btn = make_secondary_button(card, logic::strings::kBtnCopyField);
            copy_btn->Bind(wxEVT_BUTTON, [this, r](wxCommandEvent&) { copy_detail_row(r); });
            top_row->Add(copy_btn, 0, wxALIGN_CENTER_VERTICAL);
        }

        body->Add(top_row, 0, wxEXPAND | wxBOTTOM, 4);

        std::optional<std::string> rev;
        if (r.concealed && reveal_state_.is_revealed(r.key, now)) {
            if (auto it = revealed_values_.find(r.key); it != revealed_values_.end()) {
                rev = it->second;
            }
        }
        const std::string disp = logic::display_detail_row(r, rev);
        const wxString raw_val = wx_str(disp);
        auto* val_lbl = new wxStaticText(card, wxID_ANY, raw_val);
        val_lbl->SetFont(r.concealed ? ThemeManager::instance().mono_font(0, true)
                                     : ThemeManager::instance().ui_font());
        register_wrap_label(val_lbl, raw_val, kCardInset);
        body->Add(val_lbl, 0, wxEXPAND);

        if (i + 1 < rows_.size()) {
            body->Add(make_divider(card), 0, wxEXPAND | wxTOP | wxBOTTOM, 10);
        }
    }

    fields_sizer_->Add(card, 0, wxEXPAND);
}

void EntryDetailPane::rebuild_ssh_section() {
    ssh_body_->Clear(true);
    if (!detail_ || !detail_->ssh) {
        ssh_card_->Hide();
        return;
    }
    const auto& s = *detail_->ssh;

    if (!s.problem.empty()) {
        const wxString p_txt = wx_str(logic::ssh_text::problem(s.problem, s.reason));
        auto* p_lbl = new wxStaticText(ssh_card_, wxID_ANY, p_txt);
        p_lbl->SetForegroundColour(theme().warning);
        register_wrap_label(p_lbl, p_txt, kCardInset);
        ssh_body_->Add(p_lbl, 0, wxEXPAND | wxBOTTOM, 10);

        if (s.problem == "missing_settings") {
            auto* fix_btn = make_primary_button(ssh_card_, logic::strings::kSshBtnEnableAgent);
            fix_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
                controller_.run_async(
                    [this]() {
                        return controller_.core_api().settings_set("ssh.agent.enabled", "true");
                    },
                    [this](std::expected<void, core::CoreError>) {
                        controller_.refresh_ssh_status();
                        load_entry(entry_id_);
                    });
            });
            ssh_body_->Add(fix_btn, 0, wxBOTTOM, 10);
        }
    }

    const wxString type_txt =
        wx_str(std::string(logic::strings::kSshLabelType) + ": " + s.type_text());
    auto* type_lbl = make_muted_label(ssh_card_, utf8_str(type_txt));
    register_wrap_label(type_lbl, type_txt, kCardInset);
    ssh_body_->Add(type_lbl, 0, wxEXPAND | wxBOTTOM, 6);

    if (!s.fingerprint.empty()) {
        const wxString fp_txt =
            wx_str(std::string(logic::strings::kSshLabelFingerprint) + ": " + s.fingerprint);
        auto* fp_lbl = make_muted_label(ssh_card_, utf8_str(fp_txt));
        fp_lbl->SetFont(ThemeManager::instance().mono_font(-1));
        register_wrap_label(fp_lbl, fp_txt, kCardInset);
        ssh_body_->Add(fp_lbl, 0, wxEXPAND | wxBOTTOM, 6);
    }
    if (!s.comment.empty()) {
        const wxString cm_txt =
            wx_str(std::string(logic::strings::kSshLabelComment) + ": " + s.comment);
        auto* cm_lbl = make_muted_label(ssh_card_, utf8_str(cm_txt));
        register_wrap_label(cm_lbl, cm_txt, kCardInset);
        ssh_body_->Add(cm_lbl, 0, wxEXPAND | wxBOTTOM, 10);
    }

    const auto& agent_st = controller_.ssh_status();
    std::string badge;
    if (!agent_st.listening()) {
        badge = std::string(logic::strings::kSshBadgeAgentOff);
    } else if (s.loaded && agent_st.in_grace() && agent_st.expires_at > 0) {
        badge = logic::strings::ssh_badge_grace(agent_st.expires_at);
    } else if (s.loaded) {
        badge = std::string(logic::strings::kSshBadgeLoaded);
    } else {
        badge = std::string(logic::strings::kSshBadgeNotLoaded);
    }
    auto* agent_row = new wxWrapSizer(wxHORIZONTAL);
    auto* agent_chk = new wxCheckBox(ssh_card_, wxID_ANY, wx_str(logic::strings::kSshLabelAgent));
    agent_chk->SetValue(s.agent);
    agent_chk->Enable(s.usable());
    auto* badge_status = make_muted_label(ssh_card_, "[" + badge + "]");
    agent_row->Add(agent_chk, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 6);
    agent_row->Add(badge_status, 0, wxALIGN_CENTER_VERTICAL | wxBOTTOM, 6);
    ssh_body_->Add(agent_row, 0, wxEXPAND | wxBOTTOM, 2);

    const wxString hint_txt = wx_str(logic::strings::kSshAgentHint);
    auto* hint_lbl = make_muted_label(ssh_card_, utf8_str(hint_txt));
    register_wrap_label(hint_lbl, hint_txt, kCardInset);
    ssh_body_->Add(hint_lbl, 0, wxEXPAND | wxBOTTOM, 10);

    agent_chk->Bind(wxEVT_CHECKBOX, [this, agent_chk](wxCommandEvent&) {
        const bool en = agent_chk->GetValue();
        controller_.run_async(
            [this, en]() { return controller_.ssh_api().set_agent(entry_id_, en); },
            [this](std::expected<bool, core::CoreError> res) {
                if (!res) {
                    controller_.show_status(logic::error_for_ssh(res.error().code),
                                            StatusKind::Error);
                }
                controller_.refresh_ssh_status();
                load_entry(entry_id_);
            });
    });

    // Host binding (2-tier responsive)
    std::string hosts_txt = std::string(logic::strings::kSshHostsAny);
    if (!s.hosts.empty()) {
        hosts_txt.clear();
        for (const auto& h : s.hosts) {
            if (!hosts_txt.empty())
                hosts_txt += ", ";
            hosts_txt += logic::ssh_hosts::display(h);
        }
    }
    auto* hosts_hdr = new wxBoxSizer(wxHORIZONTAL);
    hosts_hdr->Add(make_muted_label(ssh_card_, logic::strings::kSshHostsTitle), 1,
                   wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    auto* hosts_btn = make_secondary_button(ssh_card_, logic::strings::kSshHostsEdit);
    hosts_btn->Bind(wxEVT_BUTTON, [this, s](wxCommandEvent&) {
        if (show_ssh_hosts_dialog(this, controller_, s))
            load_entry(entry_id_);
    });
    hosts_hdr->Add(hosts_btn, 0, wxALIGN_CENTER_VERTICAL);
    ssh_body_->Add(hosts_hdr, 0, wxEXPAND | wxBOTTOM, 4);

    const wxString hosts_val_txt = wx_str(hosts_txt);
    auto* hosts_val = new wxStaticText(ssh_card_, wxID_ANY, hosts_val_txt);
    hosts_val->SetFont(ThemeManager::instance().ui_font());
    register_wrap_label(hosts_val, hosts_val_txt, kCardInset);
    ssh_body_->Add(hosts_val, 0, wxEXPAND | wxBOTTOM, 12);

    // Actions row (wraps when narrow)
    auto* act_row = new wxWrapSizer(wxHORIZONTAL);
    if (!s.public_key.empty()) {
        auto* cp_pub = make_secondary_button(ssh_card_, logic::strings::kSshBtnCopyPublic);
        cp_pub->Bind(wxEVT_BUTTON, [this, pub = s.public_key](wxCommandEvent&) {
            controller_.copy_plain(pub, logic::strings::kSshCopiedPublic);
        });
        act_row->Add(cp_pub, 0, wxRIGHT | wxBOTTOM, 6);

        auto* wr_pub = make_secondary_button(ssh_card_, logic::strings::kSshBtnWritePub);
        wr_pub->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_write_pub(); });
        act_row->Add(wr_pub, 0, wxRIGHT | wxBOTTOM, 6);
    }
    if (s.problem == "encrypted") {
        auto* norm_btn = make_secondary_button(ssh_card_, logic::strings::kSshBtnNormalize);
        norm_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_normalize_ssh(); });
        act_row->Add(norm_btn, 0, wxRIGHT | wxBOTTOM, 6);
    }
    auto* exp_btn = make_secondary_button(ssh_card_, logic::strings::kSshBtnExport);
    exp_btn->Bind(wxEVT_BUTTON,
                  [this, s](wxCommandEvent&) { show_ssh_export_dialog(this, controller_, s); });
    act_row->Add(exp_btn, 0, wxRIGHT | wxBOTTOM, 6);
    ssh_body_->Add(act_row, 0, wxEXPAND);
    ssh_card_->Show();
}

void EntryDetailPane::rebuild_attachments() {
    attach_body_->Clear(true);
    if (!detail_)
        return;
    const auto list = detail_->other_attachments();
    if (list.empty()) {
        attach_body_->Add(make_muted_label(attach_card_, logic::strings::kAttachmentsNone), 0,
                          wxBOTTOM, 8);
    } else {
        for (const auto& a : list) {
            auto* row = new wxBoxSizer(wxHORIZONTAL);
            const wxString fname = wx_str(a.name + "  (" + logic::format_bytes(a.size) + ")");
            auto* nm_lbl = new wxStaticText(attach_card_, wxID_ANY, fname, wxDefaultPosition,
                                            wxDefaultSize, wxST_ELLIPSIZE_END);
            nm_lbl->SetMinSize(wxSize(0, -1));
            nm_lbl->SetToolTip(fname);
            row->Add(nm_lbl, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
            auto* save_b = make_secondary_button(attach_card_, logic::strings::kBtnSaveAttachment);
            auto* rm_b = make_secondary_button(attach_card_, logic::strings::kBtnRemoveAttachment);
            save_b->Bind(wxEVT_BUTTON,
                         [this, nm = a.name](wxCommandEvent&) { on_save_attachment(nm); });
            rm_b->Bind(wxEVT_BUTTON,
                       [this, nm = a.name](wxCommandEvent&) { on_remove_attachment(nm); });
            row->Add(save_b, 0, wxRIGHT, 6);
            row->Add(rm_b, 0);
            attach_body_->Add(row, 0, wxEXPAND | wxBOTTOM, 6);
        }
    }
    auto* add_btn = make_secondary_button(attach_card_, logic::strings::kBtnAddAttachment);
    add_btn->Enable(!detail_->summary.in_trash);
    add_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { on_add_attachment(); });
    attach_body_->Add(add_btn, 0);
}

void EntryDetailPane::rebuild_password_history() {
    pw_hist_body_->Clear(true);
    if (pw_history_.empty()) {
        pw_hist_card_->Hide();
        return;
    }
    for (std::size_t i = 0; i < pw_history_.size(); ++i) {
        const auto& ch = pw_history_[i];
        const bool rev = pw_hist_revealed_.contains(i);
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        const std::string ts =
            ch.used_until > 0 ? logic::format_local_datetime(ch.used_until) : "—";
        row->Add(make_muted_label(pw_hist_card_, ts), 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

        auto* rev_btn = make_secondary_button(pw_hist_card_, rev ? logic::strings::kBtnHide
                                                                 : logic::strings::kBtnReveal);
        auto* cp_btn = make_secondary_button(pw_hist_card_, logic::strings::kBtnCopyField);
        rev_btn->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) {
            if (pw_hist_revealed_.contains(i)) {
                pw_hist_revealed_.erase(i);
            } else {
                pw_hist_revealed_.insert(i);
            }
            rebuild_password_history();
            relayout_responsive(true);
        });
        cp_btn->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) {
            if (i < pw_history_.size()) {
                controller_.copy_sensitive(pw_history_[i].password, logic::strings::kLabelPassword);
            }
        });
        row->Add(rev_btn, 0, wxRIGHT, 6);
        row->Add(cp_btn, 0);
        pw_hist_body_->Add(row, 0, wxEXPAND | wxBOTTOM, 4);

        const wxString pw_txt = wx_str(rev ? ch.password : std::string("••••••••••••"));
        auto* val_lbl = new wxStaticText(pw_hist_card_, wxID_ANY, pw_txt);
        val_lbl->SetFont(ThemeManager::instance().mono_font());
        register_wrap_label(val_lbl, pw_txt, kCardInset);
        pw_hist_body_->Add(val_lbl, 0, wxEXPAND | wxBOTTOM, (i + 1 < pw_history_.size()) ? 10 : 0);
    }
    pw_hist_card_->Show();
}

void EntryDetailPane::rebuild_version_history() {
    ver_hist_body_->Clear(true);
    if (versions_.empty()) {
        ver_hist_card_->Hide();
        return;
    }
    for (const auto& v : versions_) {
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        std::string txt = logic::format_local_datetime(v.modified_at) + " · " + v.title;
        if (!v.username.empty())
            txt += " (" + v.username + ")";
        const wxString v_txt = wx_str(txt);
        auto* ver_lbl = new wxStaticText(ver_hist_card_, wxID_ANY, v_txt, wxDefaultPosition,
                                         wxDefaultSize, wxST_ELLIPSIZE_END);
        ver_lbl->SetFont(ThemeManager::instance().ui_font(-1));
        ver_lbl->SetForegroundColour(theme().text_muted);
        ver_lbl->SetMinSize(wxSize(0, -1));
        ver_lbl->SetToolTip(v_txt);
        row->Add(ver_lbl, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        auto* rst_btn = make_secondary_button(ver_hist_card_, logic::strings::kBtnRestoreVersion);
        rst_btn->Bind(wxEVT_BUTTON,
                      [this, idx = v.index](wxCommandEvent&) { on_restore_version(idx); });
        row->Add(rst_btn, 0);
        ver_hist_body_->Add(row, 0, wxEXPAND | wxBOTTOM, 6);
    }
    ver_hist_card_->Show();
}

void EntryDetailPane::toggle_reveal_field(const logic::DetailRow& row) {
    if (!detail_)
        return;
    if (reveal_state_.is_revealed(row.key)) {
        reveal_state_.hide(row.key);
        if (auto it = revealed_values_.find(row.key); it != revealed_values_.end()) {
            logic::secure_zero_string(it->second);
            revealed_values_.erase(it);
        }
        rebuild_fields();
        relayout_responsive(true);
        return;
    }

    if (!logic::detail_row_needs_fetch(row)) {
        revealed_values_[row.key] = row.known_value;
        reveal_state_.reveal(row.key);
        rebuild_fields();
        relayout_responsive(true);
        if (!tick_timer_.IsRunning())
            tick_timer_.Start(500);
        return;
    }

    const int gen = load_gen_;
    controller_.run_async(
        [this, id = detail_->id(), fld = row.reveal_field]() {
            return controller_.vault_api().reveal(id, fld);
        },
        [this, gen, key = row.key](std::expected<std::string, core::CoreError> res) {
            if (gen != load_gen_ || !res)
                return;
            revealed_values_[key] = std::move(*res);
            reveal_state_.reveal(key);
            rebuild_fields();
            relayout_responsive(true);
            if (!tick_timer_.IsRunning())
                tick_timer_.Start(500);
        });
}

void EntryDetailPane::copy_detail_row(const logic::DetailRow& row) {
    if (!detail_)
        return;
    if (!row.concealed || !logic::detail_row_needs_fetch(row)) {
        const std::string& val = row.known_value;
        if (row.concealed) {
            controller_.copy_sensitive(val, row.label);
        } else {
            controller_.copy_plain(val, logic::strings::kCopiedPlain);
        }
        return;
    }
    controller_.run_async(
        [this, id = detail_->id(), fld = row.reveal_field]() {
            return controller_.vault_api().copy(id, fld);
        },
        [this, lbl = row.label](std::expected<logic::CopyResult, core::CoreError> res) {
            if (!res) {
                controller_.show_status(logic::error_for_vault(res.error().code),
                                        StatusKind::Error);
                return;
            }
            controller_.copy_sensitive(res->value, lbl, res->clear_after_s);
            res->wipe();
        });
}

void EntryDetailPane::refresh_totp() {
    if (!detail_ || !detail_->summary.has_totp || totp_fetching_)
        return;
    totp_fetching_ = true;
    const int gen = load_gen_;
    controller_.run_async([this, id = detail_->id()]() { return controller_.vault_api().totp(id); },
                          [this, gen](std::expected<logic::TotpCode, core::CoreError> res) {
                              totp_fetching_ = false;
                              if (gen != load_gen_ || !res)
                                  return;
                              totp_countdown_.update(*res);
                              totp_ring_->set_totp(totp_countdown_.code(),
                                                   totp_countdown_.seconds_left(),
                                                   totp_countdown_.fraction());
                              totp_ring_->set_paused(false);
                          });
}

void EntryDetailPane::tick_totp_and_reveal() {
    auto expired = reveal_state_.take_expired();
    if (!expired.empty()) {
        for (const auto& k : expired) {
            if (auto it = revealed_values_.find(k); it != revealed_values_.end()) {
                logic::secure_zero_string(it->second);
                revealed_values_.erase(it);
            }
        }
        rebuild_fields();
        relayout_responsive(true);
    }

    if (detail_ && detail_->summary.has_totp && !detail_->summary.in_trash) {
        totp_ring_->set_totp(totp_countdown_.code(), totp_countdown_.seconds_left(),
                             totp_countdown_.fraction());
        if (totp_countdown_.needs_refresh()) {
            refresh_totp();
        }
    }
}

void EntryDetailPane::on_toggle_favorite() {
    if (!detail_)
        return;
    const bool next_fav = !detail_->summary.favorite;
    const std::string id = detail_->id();
    controller_.run_async(
        [this, id, next_fav]() { return controller_.vault_api().set_favorite(id, next_fav); },
        [this, id, next_fav](std::expected<void, core::CoreError> res) {
            if (!res) {
                controller_.show_status(logic::error_for_vault(res.error().code),
                                        StatusKind::Error);
                return;
            }
            if (detail_ && detail_->id() == id) {
                detail_->summary.favorite = next_fav;
                fav_btn_->SetLabel(wx_str(next_fav ? logic::strings::kBtnFavoriteRemove
                                                   : logic::strings::kBtnFavoriteAdd));
            }
            if (callbacks_.on_favorite_toggled)
                callbacks_.on_favorite_toggled(id, next_fav);
        });
}

void EntryDetailPane::on_delete_or_permanent() {
    if (!detail_)
        return;
    const bool in_trash = detail_->summary.in_trash;
    if (!confirm_dialog(this, &controller_, logic::strings::kConfirmTitle,
                        in_trash ? logic::strings::kDeletePermanentConfirm
                                 : logic::strings::kDeleteToTrashConfirm,
                        in_trash ? logic::strings::kBtnDeletePermanent
                                 : logic::strings::kBtnDeleteEntry,
                        in_trash)) {
        return;
    }
    const std::string id = detail_->id();
    controller_.run_async([this, id]() { return controller_.vault_api().remove(id); },
                          [this, in_trash](std::expected<bool, core::CoreError> res) {
                              if (!res) {
                                  controller_.show_status(logic::error_for_vault(res.error().code),
                                                          StatusKind::Error);
                                  return;
                              }
                              controller_.show_status(in_trash ? logic::strings::kEntryDeleted
                                                               : logic::strings::kEntryMovedToTrash,
                                                      StatusKind::Success);
                              clear_entry();
                              if (callbacks_.on_changed)
                                  callbacks_.on_changed();
                          });
}

void EntryDetailPane::on_restore_from_trash() {
    if (!detail_)
        return;
    const std::string id = detail_->id();
    controller_.run_async([this, id]() { return controller_.vault_api().restore_entry(id); },
                          [this](std::expected<void, core::CoreError> res) {
                              if (!res) {
                                  controller_.show_status(logic::error_for_vault(res.error().code),
                                                          StatusKind::Error);
                                  return;
                              }
                              controller_.show_status(logic::strings::kEntryRestored,
                                                      StatusKind::Success);
                              if (callbacks_.on_changed)
                                  callbacks_.on_changed();
                          });
}

void EntryDetailPane::on_normalize_ssh() {
    auto pass = prompt_text_dialog(
        this, &controller_, logic::strings::kSshNormalizeTitle, logic::strings::kSshNormalizeText,
        "", logic::strings::kBtnConfirm,
        [](std::string_view v) -> std::optional<std::string> { return std::string(v); }, "");
    if (!pass)
        return;
    controller_.run_async(
        [this, pass = *pass]() { return controller_.ssh_api().normalize(entry_id_, pass); },
        [this](std::expected<std::string, core::CoreError> res) {
            if (!res) {
                controller_.show_status(
                    logic::error_for_ssh(res.error().code, res.error().message,
                                         res.error().code == "SSH_WRONG_PASSPHRASE"),
                    StatusKind::Error);
                return;
            }
            controller_.show_status(logic::strings::kSshNormalizeDone, StatusKind::Success);
            controller_.refresh_ssh_status();
            load_entry(entry_id_);
        });
}

void EntryDetailPane::on_write_pub() {
    if (!detail_ || !detail_->ssh)
        return;
    std::string suggested = detail_->ssh->title + ".pub";
    wxFileDialog fd(this, wx_str(logic::strings::kSshBtnWritePub), wxEmptyString, wx_str(suggested),
                    "Public key (*.pub)|*.pub|All (*.*)|*.*", wxFD_SAVE);
    if (fd.ShowModal() != wxID_OK)
        return;
    const std::string path = utf8_str(fd.GetPath());
    controller_.run_async(
        [this, path]() { return controller_.ssh_api().write_pub(path, entry_id_); },
        [this, path](std::expected<std::string, core::CoreError> res) {
            if (!res) {
                controller_.show_status(logic::error_for_ssh(res.error().code), StatusKind::Error);
                return;
            }
            if (*res == "same") {
                controller_.show_status(logic::strings::kSshPubSame, StatusKind::Info);
            } else if (*res == "exists") {
                controller_.show_status(logic::strings::kSshPubExists, StatusKind::Warning);
            } else {
                controller_.show_status(logic::strings::ssh_pub_written(path), StatusKind::Success);
            }
        });
}

void EntryDetailPane::on_add_attachment() {
    if (!detail_)
        return;
    wxFileDialog fd(this, wx_str(logic::strings::kBtnAddAttachment), wxEmptyString, wxEmptyString,
                    "*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fd.ShowModal() != wxID_OK)
        return;
    const std::filesystem::path p(utf8_str(fd.GetPath()));
    std::error_code ec;
    const auto sz = static_cast<std::int64_t>(std::filesystem::file_size(p, ec));
    if (ec || sz > logic::kMaxAttachmentBytes) {
        controller_.show_status(logic::strings::kAttachTooBig, StatusKind::Error);
        return;
    }
    const std::string name = p.filename().string();
    controller_.run_async(
        [this, id = detail_->id(), name, path = p.string()]() {
            return controller_.vault_api().attach_add(id, name, path);
        },
        [this](std::expected<void, core::CoreError> res) {
            if (!res) {
                controller_.show_status(logic::error_for_vault(res.error().code),
                                        StatusKind::Error);
                return;
            }
            load_entry(entry_id_);
        });
}

void EntryDetailPane::on_save_attachment(const std::string& name) {
    if (!detail_)
        return;
    wxFileDialog fd(this, wx_str(logic::strings::kBtnSaveAttachment), wxEmptyString, wx_str(name),
                    "*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (fd.ShowModal() != wxID_OK)
        return;
    const std::string path = utf8_str(fd.GetPath());
    controller_.run_async([this, id = detail_->id(), name,
                           path]() { return controller_.vault_api().attach_save(id, name, path); },
                          [this](std::expected<std::int64_t, core::CoreError> res) {
                              if (!res) {
                                  controller_.show_status(logic::error_for_vault(res.error().code),
                                                          StatusKind::Error);
                                  return;
                              }
                              controller_.show_status(logic::strings::kAttachSaved,
                                                      StatusKind::Success);
                          });
}

void EntryDetailPane::on_remove_attachment(const std::string& name) {
    if (!detail_)
        return;
    if (!confirm_dialog(this, &controller_, logic::strings::kConfirmTitle,
                        logic::strings::kAttachRemoveConfirm, logic::strings::kBtnRemove, true)) {
        return;
    }
    controller_.run_async([this, id = detail_->id(),
                           name]() { return controller_.vault_api().attach_remove(id, name); },
                          [this](std::expected<void, core::CoreError> res) {
                              if (!res) {
                                  controller_.show_status(logic::error_for_vault(res.error().code),
                                                          StatusKind::Error);
                                  return;
                              }
                              load_entry(entry_id_);
                          });
}

void EntryDetailPane::on_restore_version(int index) {
    if (!detail_)
        return;
    if (!confirm_dialog(this, &controller_, logic::strings::kConfirmTitle,
                        logic::strings::kHistoryRestoreConfirm, logic::strings::kBtnRestoreVersion,
                        false)) {
        return;
    }
    controller_.run_async([this, id = detail_->id(),
                           index]() { return controller_.vault_api().history_restore(id, index); },
                          [this](std::expected<void, core::CoreError> res) {
                              if (!res) {
                                  controller_.show_status(logic::error_for_vault(res.error().code),
                                                          StatusKind::Error);
                                  return;
                              }
                              controller_.show_status(logic::strings::kHistoryRestored,
                                                      StatusKind::Success);
                              load_entry(entry_id_);
                              if (callbacks_.on_changed)
                                  callbacks_.on_changed();
                          });
}

void EntryDetailPane::refresh_theme() {
    const auto& pal = theme();
    SetBackgroundColour(pal.bg_window);
    empty_panel_->SetBackgroundColour(pal.bg_window);
    if (empty_icon_)
        empty_icon_->SetBitmap(icons::bundle("vault", 36, pal.text_muted));
    if (detail_container_)
        detail_container_->SetBackgroundColour(pal.bg_window);
    if (detail_header_)
        detail_header_->SetBackgroundColour(pal.bg_card);
    if (title_lbl_)
        title_lbl_->SetForegroundColour(pal.text_primary);
    if (badge_lbl_)
        badge_lbl_->SetForegroundColour(pal.text_muted);
    scroll_->SetBackgroundColour(pal.bg_window);
    totp_card_->refresh_theme();
    totp_ring_->refresh_theme();
    ssh_card_->refresh_theme();
    notes_card_->refresh_theme();
    attach_card_->refresh_theme();
    pw_hist_card_->refresh_theme();
    ver_hist_card_->refresh_theme();
    meta_card_->refresh_theme();
    if (detail_)
        render_detail();
    Refresh();
}

} // namespace moonpassword::ui
