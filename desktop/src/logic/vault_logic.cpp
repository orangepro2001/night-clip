#include "moonpassword/logic/vault_logic.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>

#include "moonpassword/logic/strings.hpp"

namespace moonpassword::logic {

namespace {
bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

std::string trim_copy(std::string_view s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
        --b;
    }
    return std::string(s.substr(a, b - a));
}

std::string to_lower_copy(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string format_tm(std::int64_t unix_sec, const char* fmt) {
    if (unix_sec <= 0) {
        return {};
    }
    const std::time_t tt = static_cast<std::time_t>(unix_sec);
    std::tm tm_local{};
#ifdef _WIN32
    localtime_s(&tm_local, &tt);
#else
    localtime_r(&tt, &tm_local);
#endif
    char buf[64]{};
    if (std::strftime(buf, sizeof(buf), fmt, &tm_local) == 0) {
        return {};
    }
    return std::string(buf);
}

std::optional<int> parse_nonneg_int(std::string_view text) {
    const std::string s = trim_copy(text);
    if (s.empty()) {
        return std::nullopt;
    }
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return std::nullopt;
        }
    }
    try {
        std::size_t idx = 0;
        const int v = std::stoi(s, &idx);
        if (idx != s.size()) {
            return std::nullopt;
        }
        return v;
    } catch (...) {
        return std::nullopt;
    }
}
} // namespace

std::optional<std::string> key_file_rules::check_size(std::int64_t length) {
    if (length <= 0)
        return std::string(strings::kKeyFileEmpty);
    if (length > kMaxKeyFileBytes)
        return std::string(strings::kKeyFileTooBig);
    return std::nullopt;
}

std::string strength_display::normalize(std::string_view label) {
    if (label == "very_weak" || label == "weak" || label == "fair" || label == "good" ||
        label == "strong") {
        return std::string(label);
    }
    return "very_weak";
}

std::string strength_display::text(std::string_view label) {
    const auto n = normalize(label);
    if (n == "weak")
        return std::string(strings::kStrengthWeak);
    if (n == "fair")
        return std::string(strings::kStrengthFair);
    if (n == "good")
        return std::string(strings::kStrengthGood);
    if (n == "strong")
        return std::string(strings::kStrengthStrong);
    return std::string(strings::kStrengthVeryWeak);
}

std::uint32_t strength_display::color_rgb(std::string_view label) {
    const auto n = normalize(label);
    if (n == "weak")
        return 0xE8710Au;
    if (n == "fair")
        return 0xF2B600u;
    if (n == "good")
        return 0x7CB342u;
    if (n == "strong")
        return 0x1E8E3Eu;
    return 0xD93025u;
}

int strength_display::segments(std::string_view label) {
    const auto n = normalize(label);
    if (n == "weak")
        return 2;
    if (n == "fair")
        return 3;
    if (n == "good")
        return 4;
    if (n == "strong")
        return 5;
    return 1;
}

bool strength_display::is_weak(std::string_view label) {
    const auto n = normalize(label);
    return n == "very_weak" || n == "weak";
}

std::string strength_display::bits_text(double bits) {
    if (bits <= 0.0)
        return {};
    return strings::strength_bits(static_cast<int>(std::llround(bits)));
}

void RateLimitCountdown::start(int seconds, Clock::time_point now) {
    until_ = (seconds > 0) ? (now + std::chrono::seconds(seconds)) : Clock::time_point{};
}

void RateLimitCountdown::clear() noexcept { until_ = Clock::time_point{}; }

int RateLimitCountdown::seconds_left(Clock::time_point now) const {
    if (until_ == Clock::time_point{} || until_ <= now) {
        return 0;
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(until_ - now).count();
    return static_cast<int>((ms + 999) / 1000);
}

VaultScreen vault_screens::from_status(const VaultStatus& s) noexcept {
    if (!s.exists)
        return VaultScreen::Create;
    return s.unlocked ? VaultScreen::Unlocked : VaultScreen::Locked;
}

std::string vault_screens::locked_note(std::string_view reason) {
    if (reason == "idle")
        return std::string(strings::kLockedIdle);
    if (reason == "session" || reason == "suspend")
        return std::string(strings::kLockedSession);
    if (reason == "user" || reason.empty())
        return {};
    return std::string(strings::kLockedOther);
}

std::vector<std::string_view> forms::kdf_choices() { return {"low", "standard", "high"}; }

std::string forms::kdf_label(std::string_view kdf) {
    if (kdf == "low")
        return std::string(strings::kKdfLow);
    if (kdf == "high")
        return std::string(strings::kKdfHigh);
    return std::string(strings::kKdfStandard);
}

std::pair<std::optional<std::string>, bool> forms::check_create(std::string_view password,
                                                                std::string_view confirm,
                                                                std::string_view strength_label) {
    if (password.empty())
        return {std::string(strings::kCreateEmptyPassword), false};
    if (password != confirm)
        return {std::string(strings::kCreateMismatch), false};
    return {std::nullopt, strength_display::is_weak(strength_label)};
}

std::optional<std::string> forms::check_change_master(std::string_view current,
                                                      std::string_view next,
                                                      std::string_view confirm) {
    if (current.empty())
        return std::string(strings::kChangeNeedCurrent);
    if (next.empty())
        return std::string(strings::kCreateEmptyPassword);
    if (next != confirm)
        return std::string(strings::kCreateMismatch);
    return std::nullopt;
}

std::optional<std::string> forms::check_export_kdbx(std::string_view master,
                                                    std::string_view file_pw,
                                                    std::string_view confirm) {
    if (master.empty())
        return std::string(strings::kExportNeedMaster);
    if (file_pw.empty())
        return std::string(strings::kCreateEmptyPassword);
    if (file_pw != confirm)
        return std::string(strings::kCreateMismatch);
    return std::nullopt;
}

std::optional<std::string> forms::check_export_csv(std::string_view master) {
    if (master.empty())
        return std::string(strings::kExportNeedMaster);
    return std::nullopt;
}

bool forms::csv_confirmed(std::string_view typed) {
    return trim_copy(typed) == strings::kExportCsvConfirmWord;
}

std::string forms::default_export_name(std::string_view kind, std::int64_t unix_now) {
    const std::string stamp = format_tm(unix_now, "%Y%m%d-%H%M");
    return "moonpassword-vault-" + (stamp.empty() ? "backup" : stamp) +
           (kind == "csv" ? ".csv" : ".kdbx");
}

std::pair<std::optional<int>, std::optional<std::string>>
forms::parse_autolock(std::string_view text) {
    auto v = parse_nonneg_int(text);
    if (v && (*v == 0 || (*v >= 30 && *v <= 86400))) {
        return {v, std::nullopt};
    }
    return {std::nullopt, strings::vault_autolock_invalid(0, 86400)};
}

std::pair<std::optional<int>, std::optional<std::string>>
forms::parse_clip_clear(std::string_view text) {
    auto v = parse_nonneg_int(text);
    if (v && (*v == 0 || (*v >= 5 && *v <= 300))) {
        return {v, std::nullopt};
    }
    return {std::nullopt, strings::vault_clip_clear_invalid(5, 300)};
}

std::string next_free_path(const std::string& path) {
    std::error_code ec;
    const std::filesystem::path p(path);
    if (!std::filesystem::exists(p, ec)) {
        return path;
    }
    const auto dir = p.parent_path();
    const auto stem = p.stem().string();
    const auto ext = p.extension().string();
    for (int i = 1; i < 1000; ++i) {
        std::string name = stem;
        name += " (";
        name += std::to_string(i);
        name += ')';
        name += ext;
        const auto cand = dir / name;
        if (!std::filesystem::exists(cand, ec)) {
            return cand.string();
        }
    }
    return path;
}

ExpiryState compute_expiry_state(std::int64_t expires_at, std::int64_t unix_now) {
    if (expires_at <= 0)
        return ExpiryState::None;
    if (expires_at < unix_now)
        return ExpiryState::Expired;
    return (expires_at - unix_now <= 30LL * 86400LL) ? ExpiryState::Soon : ExpiryState::Ok;
}

VaultQuery to_vault_query(const QuickFilter& filter, std::string_view search) {
    VaultQuery q;
    q.query = normalize_search_text(search);
    if (filter.kind == QuickFilterKind::Favorites) {
        q.favorite = true;
    } else if (filter.kind == QuickFilterKind::Category) {
        q.kind = filter.entry_kind;
    } else if (filter.kind == QuickFilterKind::Trash) {
        q.only_trash = true;
    }
    return q;
}

std::vector<EntrySummary> apply_client_filter(const std::vector<EntrySummary>& entries,
                                              const QuickFilter& filter,
                                              const std::set<std::string>* group_ids,
                                              std::string_view search, std::int64_t unix_now) {
    const std::string normalized_search = normalize_search_text(search);
    const std::string needle = to_lower_copy(normalized_search);
    std::vector<EntrySummary> out;
    out.reserve(entries.size());
    for (const auto& e : entries) {
        if (filter.kind == QuickFilterKind::Trash) {
            if (!e.in_trash)
                continue;
        } else {
            if (e.in_trash)
                continue;
            if (filter.kind == QuickFilterKind::Favorites && !e.favorite)
                continue;
            if (filter.kind == QuickFilterKind::Category && !filter.entry_kind.empty() &&
                normalize_entry_kind(e.kind) != normalize_entry_kind(filter.entry_kind)) {
                continue;
            }
            if (filter.kind == QuickFilterKind::Expiring) {
                const auto st = compute_expiry_state(e.expires_at, unix_now);
                if (st != ExpiryState::Soon && st != ExpiryState::Expired) {
                    continue;
                }
            }
            if (group_ids != nullptr && normalized_search.empty()) {
                if (!group_ids->contains(e.group_id)) {
                    continue;
                }
            }
        }
        if (!needle.empty()) {
            const bool match = to_lower_copy(e.title).find(needle) != std::string::npos ||
                               to_lower_copy(e.username).find(needle) != std::string::npos ||
                               to_lower_copy(e.url).find(needle) != std::string::npos ||
                               to_lower_copy(e.subtitle).find(needle) != std::string::npos;
            if (!match)
                continue;
        }
        out.push_back(e);
    }
    if (filter.kind == QuickFilterKind::Expiring) {
        std::sort(out.begin(), out.end(), [](const EntrySummary& a, const EntrySummary& b) {
            if (a.expires_at != b.expires_at)
                return a.expires_at < b.expires_at;
            return to_lower_copy(a.title) < to_lower_copy(b.title);
        });
    }
    return out;
}

std::vector<GroupNode> flatten_groups(const std::vector<GroupInfo>& groups) {
    const GroupInfo* root = nullptr;
    std::set<std::string> known;
    for (const auto& g : groups) {
        known.insert(g.id);
        if (root == nullptr && g.parent_id.empty() && !g.is_trash) {
            root = &g;
        }
    }
    const std::string root_id = root ? root->id : std::string{};

    std::unordered_map<std::string, std::vector<const GroupInfo*>> by_parent;
    for (const auto& g : groups) {
        if (!g.is_trash && g.id != root_id) {
            by_parent[g.parent_id].push_back(&g);
        }
    }
    for (auto& [_, kids] : by_parent) {
        std::sort(kids.begin(), kids.end(), [](const GroupInfo* a, const GroupInfo* b) {
            return to_lower_copy(a->name) < to_lower_copy(b->name);
        });
    }

    std::vector<GroupNode> result;
    std::set<std::string> visited;
    auto walk = [&](auto& self, const std::string& parent_id, int depth) -> void {
        auto it = by_parent.find(parent_id);
        if (it == by_parent.end())
            return;
        for (const GroupInfo* g : it->second) {
            if (!visited.insert(g->id).second)
                continue;
            result.push_back(GroupNode{
                .id = g->id,
                .name = g->name,
                .depth = depth,
                .entries = g->entries,
            });
            self(self, g->id, depth + 1);
        }
    };
    walk(walk, root_id, 0);
    for (const auto& [parent_id, _] : by_parent) {
        if (parent_id != root_id && !known.contains(parent_id)) {
            walk(walk, parent_id, 0);
        }
    }
    return result;
}

std::set<std::string> group_with_descendants(const std::vector<GroupInfo>& groups,
                                             std::string_view id) {
    std::set<std::string> set{std::string(id)};
    bool grew = true;
    while (grew) {
        grew = false;
        for (const auto& g : groups) {
            if (!set.contains(g.id) && set.contains(g.parent_id)) {
                set.insert(g.id);
                grew = true;
            }
        }
    }
    return set;
}

std::vector<GroupNode> group_choices(const std::vector<GroupInfo>& groups) {
    std::vector<GroupNode> out;
    for (const auto& g : groups) {
        if (g.parent_id.empty() && !g.is_trash) {
            out.push_back(GroupNode{
                .id = g.id,
                .name = std::string(strings::kGroupRoot),
                .depth = 0,
                .entries = g.entries,
            });
            break;
        }
    }
    for (auto n : flatten_groups(groups)) {
        n.depth += 1;
        out.push_back(std::move(n));
    }
    return out;
}

std::optional<std::string> normalize_group_name(std::string_view name) {
    std::string n = trim_copy(name);
    if (n.empty() || n.size() > 128) {
        return std::nullopt;
    }
    for (char c : n) {
        if (c == '\0' || c == '\r' || c == '\n') {
            return std::nullopt;
        }
    }
    return n;
}

std::vector<DetailRow> build_detail_rows(const EntryDetail& d, const CategorySpec* spec) {
    std::vector<DetailRow> rows;
    std::string pwd_label = std::string(strings::kLabelPassword);
    std::string url_label = std::string(strings::kLabelUrl);
    std::string user_label = std::string(strings::kLabelUsername);

    if (spec != nullptr) {
        for (const auto& tf : spec->fields) {
            if (tf.key == "username")
                user_label = tf.label;
            else if (tf.key == "password")
                pwd_label = tf.label;
            else if (tf.key == "url")
                url_label = tf.label;
        }
    } else if (d.summary.kind == "apikey") {
        pwd_label = std::string(strings::kLabelApiKeyValue);
        url_label = std::string(strings::kLabelServiceUrl);
    } else if (d.summary.kind == "secret") {
        pwd_label = std::string(strings::kLabelSecretValue);
    }

    if (!d.summary.username.empty()) {
        rows.push_back(DetailRow{
            .key = "username",
            .label = user_label,
            .kind = DetailKind::Text,
            .reveal_field = "username",
            .known_value = d.summary.username,
            .concealed = false,
            .can_copy = true,
        });
    }
    if (d.has_password) {
        rows.push_back(DetailRow{
            .key = "password",
            .label = pwd_label,
            .kind = DetailKind::Secret,
            .reveal_field = "password",
            .known_value = {},
            .concealed = true,
            .can_copy = true,
        });
    }
    if (!d.summary.url.empty()) {
        rows.push_back(DetailRow{
            .key = "url",
            .label = url_label,
            .kind = DetailKind::Link,
            .reveal_field = "url",
            .known_value = d.summary.url,
            .concealed = false,
            .can_copy = true,
        });
    }
    for (const auto& f : d.fields) {
        const std::string fkey = "field:" + f.name;
        if (f.is_protected) {
            rows.push_back(DetailRow{
                .key = fkey,
                .label = f.name,
                .kind = f.has_value ? DetailKind::Secret : DetailKind::Text,
                .reveal_field = fkey,
                .known_value = {},
                .concealed = f.has_value,
                .can_copy = f.has_value,
            });
        } else {
            rows.push_back(DetailRow{
                .key = fkey,
                .label = f.name,
                .kind = DetailKind::Text,
                .reveal_field = fkey,
                .known_value = f.value,
                .concealed = false,
                .can_copy = !f.value.empty(),
            });
        }
    }
    if (!d.notes.empty()) {
        const bool concealed = (d.summary.kind == "note" || d.summary.kind == "secret");
        rows.push_back(DetailRow{
            .key = "notes",
            .label = std::string(strings::kLabelNotes),
            .kind = DetailKind::Notes,
            .reveal_field = "notes",
            .known_value = d.notes,
            .concealed = concealed,
            .can_copy = true,
        });
    }
    return rows;
}

std::string display_detail_row(const DetailRow& row, const std::optional<std::string>& revealed) {
    if (!row.concealed) {
        return (!row.known_value.empty() || row.can_copy) ? row.known_value
                                                          : std::string(strings::kDash);
    }
    if (!revealed.has_value()) {
        return "••••••••";
    }
    return !revealed->empty() ? *revealed : row.known_value;
}

bool detail_row_needs_fetch(const DetailRow& row) noexcept {
    return row.concealed && row.known_value.empty();
}

void RevealState::select_entry(std::string_view entry_id) {
    if (entry_id != entry_id_) {
        until_.clear();
    }
    entry_id_ = std::string(entry_id);
}

void RevealState::reveal(std::string_view key, Clock::time_point now) {
    until_[std::string(key)] = now + std::chrono::seconds(kSeconds);
}

void RevealState::hide(std::string_view key) { until_.erase(std::string(key)); }

bool RevealState::is_revealed(std::string_view key, Clock::time_point now) const {
    auto it = until_.find(std::string(key));
    return it != until_.end() && it->second > now;
}

std::vector<std::string> RevealState::take_expired(Clock::time_point now) {
    std::vector<std::string> due;
    for (auto it = until_.begin(); it != until_.end();) {
        if (it->second <= now) {
            due.push_back(it->first);
            it = until_.erase(it);
        } else {
            ++it;
        }
    }
    return due;
}

void RevealState::clear() noexcept {
    until_.clear();
    entry_id_.clear();
}

void TotpCountdown::update(const TotpCode& code, Clock::time_point now) {
    code_ = code.code;
    const int left = std::max(0, code.seconds_left);
    expires_ = now + std::chrono::seconds(left);
    if (left > period_) {
        period_ = ((left + 29) / 30) * 30;
    }
}

void TotpCountdown::clear() noexcept {
    code_.clear();
    expires_ = Clock::time_point{};
    period_ = 30;
}

int TotpCountdown::seconds_left(Clock::time_point now) const {
    if (expires_ == Clock::time_point{} || expires_ <= now) {
        return 0;
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(expires_ - now).count();
    return static_cast<int>((ms + 999) / 1000);
}

double TotpCountdown::fraction(Clock::time_point now) const {
    if (period_ <= 0)
        return 0.0;
    return std::clamp(static_cast<double>(seconds_left(now)) / static_cast<double>(period_), 0.0,
                      1.0);
}

bool TotpCountdown::needs_refresh(Clock::time_point now) const {
    return !has_code() || seconds_left(now) <= 0;
}

std::string TotpCountdown::group_digits(std::string_view code) {
    if (code.size() == 6) {
        return std::string(code.substr(0, 3)) + " " + std::string(code.substr(3));
    }
    if (code.size() == 8) {
        return std::string(code.substr(0, 4)) + " " + std::string(code.substr(4));
    }
    if (code.size() == 7) {
        return std::string(code.substr(0, 3)) + " " + std::string(code.substr(3));
    }
    return std::string(code);
}

std::uint32_t TotpCountdown::color_rgb(int seconds_left) noexcept {
    return seconds_left <= 5 ? 0xD93025u : 0x1A73E8u;
}

void ClipboardClearGuard::arm(std::uint32_t seq, int clear_after_s) noexcept {
    seq_ = seq;
    after_s_ = clear_after_s;
}

void ClipboardClearGuard::disarm() noexcept {
    seq_ = 0;
    after_s_ = 0;
}

ClearDecision ClipboardClearGuard::on_timer(std::uint32_t current_seq) const noexcept {
    if (seq_ == 0)
        return ClearDecision::SkipUnknown;
    if (after_s_ <= 0)
        return ClearDecision::SkipDisabled;
    return on_lock(current_seq);
}

ClearDecision ClipboardClearGuard::on_lock(std::uint32_t current_seq) const noexcept {
    if (seq_ == 0 || current_seq == 0)
        return ClearDecision::SkipUnknown;
    return (seq_ == current_seq) ? ClearDecision::Clear : ClearDecision::SkipChanged;
}

bool lock_policy::should_lock(LockTrigger t) noexcept {
    return t == LockTrigger::SessionLock || t == LockTrigger::SessionLogoff ||
           t == LockTrigger::UserSwitch || t == LockTrigger::RemoteDisconnect ||
           t == LockTrigger::Suspend;
}

std::string_view lock_policy::reason(LockTrigger t) noexcept {
    return t == LockTrigger::Suspend ? "suspend" : "session";
}

bool idle_keepalive::should_ping(std::chrono::steady_clock::time_point last_activity,
                                 std::chrono::steady_clock::time_point last_ping,
                                 std::chrono::steady_clock::time_point now,
                                 int autolock_s) noexcept {
    const int interval_s = std::clamp(autolock_s / 3, 10, 120);
    return last_activity > last_ping && (now - last_ping >= std::chrono::seconds(interval_s));
}

bool idle_keepalive::should_poll_totp(std::chrono::steady_clock::time_point last_activity,
                                      std::chrono::steady_clock::time_point now,
                                      int autolock_s) noexcept {
    const int window_s = std::clamp(autolock_s / 3, 10, 60);
    return now - last_activity <= std::chrono::seconds(window_s);
}

std::string_view restore_mode_wire(RestoreMode m) noexcept {
    switch (m) {
    case RestoreMode::Merge:
        return "merge";
    case RestoreMode::Replace:
        return "replace";
    case RestoreMode::Entries:
    default:
        return "entries";
    }
}

std::string restore_mode_label(RestoreMode m) {
    switch (m) {
    case RestoreMode::Merge:
        return std::string(strings::kRestoreModeMerge);
    case RestoreMode::Replace:
        return std::string(strings::kRestoreModeReplace);
    case RestoreMode::Entries:
    default:
        return std::string(strings::kRestoreModeEntries);
    }
}

std::string restore_mode_describe(RestoreMode m) {
    switch (m) {
    case RestoreMode::Merge:
        return std::string(strings::kRestoreMergeHint);
    case RestoreMode::Replace:
        return std::string(strings::kRestoreReplaceHint);
    case RestoreMode::Entries:
    default:
        return std::string(strings::kRestoreEntriesHint);
    }
}

bool restore_replace_confirmed(std::string_view typed) {
    return trim_copy(typed) == strings::kRestoreReplaceWord;
}

std::vector<HealthGroup> build_health_groups(const HealthReport& r) {
    std::vector<HealthGroup> list;
    auto add = [&](std::string_view title, std::string_view hint,
                   const std::vector<HealthIssue>& items, auto&& fmt_info) {
        if (items.empty())
            return;
        HealthGroup g{.title = std::string(title), .hint = std::string(hint), .items = {}};
        for (const auto& i : items) {
            g.items.push_back(HealthRow{
                .id = i.id,
                .title = i.title.empty() ? std::string(strings::kUntitled) : i.title,
                .info = fmt_info(i.info),
            });
        }
        list.push_back(std::move(g));
    };

    add(strings::kHealthWeak, strings::kHealthWeakHint, r.weak,
        [](const std::string& info) { return strength_display::text(info); });
    add(strings::kHealthReused, strings::kHealthReusedHint, r.reused, [](const std::string& info) {
        auto n = parse_nonneg_int(info);
        return n ? strings::health_shared_by(*n) : std::string{};
    });
    add(strings::kHealthOld, strings::kHealthOldHint, r.old_entries,
        [](const std::string&) { return std::string{}; });
    add(strings::kHealthExpired, strings::kHealthExpiredHint, r.expired,
        [](const std::string&) { return std::string{}; });
    add(strings::kHealthExpiring, strings::kHealthExpiringHint, r.expiring,
        [](const std::string& info) { return strings::health_days_left(info); });
    add(strings::kHealthInsecure, strings::kHealthInsecureHint, r.insecure,
        [](const std::string&) { return std::string{}; });
    return list;
}

std::string health_summary_text(const HealthReport& r) {
    if (r.issue_count() == 0 && r.expiring.empty()) {
        return strings::health_all_good(r.total, r.score);
    }
    return strings::health_summary(
        r.total, r.score, static_cast<int>(r.weak.size()), static_cast<int>(r.reused.size()),
        static_cast<int>(r.old_entries.size()), static_cast<int>(r.expired.size()),
        static_cast<int>(r.insecure.size()));
}

std::vector<ValidationIssue> validate_entry_draft(const core::EntryDraft& d) {
    constexpr std::size_t kMaxFieldBytes = 256ULL * 1024ULL;
    constexpr std::size_t kMaxFieldNameBytes = 128;
    constexpr std::size_t kMaxCount = 100;

    std::vector<ValidationIssue> issues;
    if (trim_copy(d.title).empty()) {
        issues.push_back({"title", std::string(strings::kValTitleRequired), true});
    }
    auto check_size = [&](std::string_view field, std::string_view label, std::string_view value) {
        if (value.size() > kMaxFieldBytes) {
            issues.push_back({std::string(field), strings::val_too_large(label), true});
        }
    };
    check_size("title", strings::kLabelTitle, d.title);
    check_size("username", strings::kLabelUsername, d.username);
    check_size("password", strings::kLabelPassword, d.password);
    check_size("url", strings::kLabelUrl, d.url);
    check_size("notes", strings::kLabelNotes, d.notes);
    check_size("totp", strings::kLabelTotp, d.totp);

    if (d.fields.size() > kMaxCount || d.tags().size() > kMaxCount) {
        issues.push_back({"fields", std::string(strings::kValTooMany), true});
    }

    std::vector<std::string> seen;
    for (const auto& f : d.fields) {
        const std::string name = trim_copy(f.name);
        if (name.empty() && f.value.empty()) {
            continue;
        }
        const std::string lower = to_lower_copy(name);
        const bool reserved =
            (lower == "title" || lower == "username" || lower == "password" || lower == "url" ||
             lower == "notes" || lower == "otp" || lower.starts_with("kph:"));
        if (name.empty() || name.size() > kMaxFieldNameBytes || reserved) {
            issues.push_back({"fields", strings::val_field_name(f.name), true});
        } else {
            if (std::find(seen.begin(), seen.end(), lower) != seen.end()) {
                issues.push_back({"fields", strings::val_field_duplicate(name), true});
            } else {
                seen.push_back(lower);
            }
        }
        if (f.value.size() > kMaxFieldBytes) {
            issues.push_back({"fields", strings::val_too_large(name), true});
        }
    }

    const std::string url = trim_copy(d.url);
    if (!url.empty() && !is_safe_web_url(url)) {
        issues.push_back({"url", std::string(strings::kValUrlNotWeb), false});
    }
    if (!trim_copy(d.totp).empty() && !looks_like_totp(d.totp)) {
        issues.push_back({"totp", std::string(strings::kValTotpFormat), false});
    }
    return issues;
}

bool has_validation_errors(const std::vector<ValidationIssue>& issues) {
    return std::any_of(issues.begin(), issues.end(),
                       [](const ValidationIssue& i) { return i.is_error; });
}

bool looks_like_totp(std::string_view text) {
    const std::string t = trim_copy(text);
    if (t.empty())
        return false;
    if (to_lower_copy(t).starts_with("otpauth://")) {
        return t.size() > 10;
    }
    std::string compact;
    for (char c : t) {
        if (c != ' ' && c != '-') {
            compact.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
    }
    while (!compact.empty() && compact.back() == '=') {
        compact.pop_back();
    }
    if (compact.size() < 8)
        return false;
    return std::all_of(compact.begin(), compact.end(),
                       [](char c) { return (c >= 'A' && c <= 'Z') || (c >= '2' && c <= '7'); });
}

bool is_safe_web_url(std::string_view text) {
    const std::string t = trim_copy(text);
    if (t.empty())
        return false;
    for (unsigned char c : t) {
        if (c < 0x20 || c == 0x7F)
            return false;
    }
    const std::string lower = to_lower_copy(t);
    std::size_t host_start = 0;
    if (lower.starts_with("http://"))
        host_start = 7;
    else if (lower.starts_with("https://"))
        host_start = 8;
    else
        return false;

    const auto end = t.find_first_of("/?#", host_start);
    const std::string authority = t.substr(host_start, end - host_start);
    return !authority.empty();
}

bool is_safe_moon_sso_url(std::string_view text) {
    const std::string t = trim_copy(text);
    for (unsigned char c : t) {
        if (c < 0x20 || c == 0x7F)
            return false;
    }
    const std::string lower = to_lower_copy(t);
    if (!lower.starts_with("https://"))
        return false;
    const auto end = lower.find_first_of("/?#", 8);
    const std::string authority = lower.substr(8, end - 8);
    if (authority.find('@') != std::string::npos)
        return false;
    return authority == "sso.moonl.cloud";
}

std::string short_url_host(std::string_view url, std::size_t max_len) {
    std::string s = trim_copy(url);
    if (is_safe_web_url(s)) {
        const auto scheme_end = s.find("://");
        if (scheme_end != std::string::npos) {
            s = s.substr(scheme_end + 3);
            const auto slash = s.find_first_of("/?#");
            if (slash != std::string::npos) {
                s = s.substr(0, slash);
            }
            const auto at = s.rfind('@');
            if (at != std::string::npos) {
                s = s.substr(at + 1);
            }
            if (const auto colon = s.rfind(':'); colon != std::string::npos) {
                if (s.find(']') == std::string::npos || colon > s.find(']')) {
                    s = s.substr(0, colon);
                }
            }
        }
    }
    if (s.size() > max_len && max_len > 3) {
        return s.substr(0, max_len - 1) + "…";
    }
    return s;
}

std::string normalize_entry_kind(std::string_view kind) {
    const std::string k = trim_copy(kind);
    return k.empty() ? std::string("login") : k;
}

bool is_creatable_kind(std::string_view kind) {
    const auto k = normalize_entry_kind(kind);
    return k != "ssh" && (k == "login" || k == "apikey" || k == "secret" || k == "note" ||
                          k == "card" || k == "identity" || k == "bank" || k == "license" ||
                          k == "wifi" || k == "database" || k == "server");
}

std::string kind_display_label(std::string_view kind, const std::vector<CategorySpec>& cats) {
    std::string k = normalize_entry_kind(kind);
    for (const auto& c : cats) {
        if (c.kind == k && !c.label.empty()) {
            return c.label;
        }
    }
    if (k == "login")
        return std::string(strings::kKindLogin);
    if (k == "apikey")
        return std::string(strings::kKindApiKey);
    if (k == "secret")
        return std::string(strings::kKindSecret);
    if (k == "note")
        return std::string(strings::kKindNote);
    if (k == "ssh")
        return std::string(strings::kKindSsh);
    if (k == "card")
        return std::string(strings::kKindCard);
    if (k == "identity")
        return std::string(strings::kKindIdentity);
    if (k == "bank")
        return std::string(strings::kKindBank);
    if (k == "license")
        return std::string(strings::kKindLicense);
    if (k == "wifi")
        return std::string(strings::kKindWifi);
    if (k == "database")
        return std::string(strings::kKindDatabase);
    if (k == "server")
        return std::string(strings::kKindServer);
    return k;
}

std::string kind_icon_name(std::string_view kind, const std::vector<CategorySpec>& cats) {
    std::string k = normalize_entry_kind(kind);
    for (const auto& c : cats) {
        if (c.kind == k && !c.icon.empty()) {
            return c.icon;
        }
    }
    if (k == "apikey")
        return "apikey";
    if (k == "secret")
        return "password";
    if (k == "note")
        return "note";
    if (k == "ssh")
        return "ssh";
    return k;
}

std::string to_clipboard_crlf(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 16);
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            out.append("\r\n");
            if (i + 1 < text.size() && text[i + 1] == '\n') {
                ++i;
            }
        } else if (text[i] == '\n') {
            out.append("\r\n");
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

std::string format_bytes(std::int64_t bytes) {
    static constexpr const char* kUnits[] = {"B", "KB", "MB", "GB", "TB"};
    if (bytes < 0)
        bytes = 0;
    if (bytes < 1024)
        return std::to_string(bytes) + " B";
    double v = static_cast<double>(bytes);
    int u = 0;
    while (v >= 1024.0 && u < 4) {
        v /= 1024.0;
        ++u;
    }
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    if (v < 100.0) {
        oss << std::fixed << std::setprecision(1) << v << ' ' << kUnits[u];
    } else {
        oss << std::fixed << std::setprecision(0) << v << ' ' << kUnits[u];
    }
    return oss.str();
}

std::string format_local_datetime(std::int64_t unix_sec) {
    return format_tm(unix_sec, "%Y-%m-%d %H:%M");
}

std::string format_local_date(std::int64_t unix_sec) { return format_tm(unix_sec, "%Y-%m-%d"); }

std::string format_local_hhmm(std::int64_t unix_sec) { return format_tm(unix_sec, "%H:%M"); }

std::string backup_reason_label(std::string_view reason) {
    if (reason == "save")
        return std::string(strings::kReasonSave);
    if (reason == "delete")
        return std::string(strings::kReasonDelete);
    if (reason == "import")
        return std::string(strings::kReasonImport);
    if (reason == "restore")
        return std::string(strings::kReasonRestore);
    if (reason == "rekey")
        return std::string(strings::kReasonRekey);
    if (reason == "merge")
        return std::string(strings::kReasonMerge);
    if (reason == "create")
        return std::string(strings::kReasonCreate);
    if (reason == "upgrade")
        return std::string(strings::kReasonUpgrade);
    if (reason == "manual")
        return std::string(strings::kReasonManual);
    if (reason == "previous")
        return std::string(strings::kReasonPrevious);
    if (reason == "export")
        return std::string(strings::kReasonExport);
    if (reason.empty())
        return std::string(strings::kDash);
    return std::string(reason);
}

std::string merge_stats_text(const MergeStats& s) {
    return strings::stats_line(s.entries_added, s.entries_updated, s.entries_removed,
                               s.entries_moved, s.groups_added, s.groups_removed);
}

std::string normalize_search_text(std::string_view text) {
    std::string t = trim_copy(text);
    if (t.size() > static_cast<std::size_t>(kSearchMaxChars)) {
        t.resize(static_cast<std::size_t>(kSearchMaxChars));
    }
    return t;
}

std::int64_t parse_local_date_end_unix(std::string_view yyyy_mm_dd) {
    const std::string s = trim_copy(yyyy_mm_dd);
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') {
        return 0;
    }
    int y = 0;
    int m = 0;
    int d = 0;
    try {
        y = std::stoi(s.substr(0, 4));
        m = std::stoi(s.substr(5, 2));
        d = std::stoi(s.substr(8, 2));
    } catch (...) {
        return 0;
    }
    if (y < 1970 || m < 1 || m > 12 || d < 1 || d > 31) {
        return 0;
    }
    std::tm tm_local{};
    tm_local.tm_year = y - 1900;
    tm_local.tm_mon = m - 1;
    tm_local.tm_mday = d;
    tm_local.tm_hour = 23;
    tm_local.tm_min = 59;
    tm_local.tm_sec = 59;
    tm_local.tm_isdst = -1;
    const std::time_t tt = std::mktime(&tm_local);
    return tt > 0 ? static_cast<std::int64_t>(tt) : 0;
}

} // namespace moonpassword::logic
