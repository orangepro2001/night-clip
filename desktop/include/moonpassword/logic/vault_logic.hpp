#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "moonpassword/core/vault_api.hpp"
#include "moonpassword/logic/models.hpp"

namespace moonpassword::logic {

inline constexpr std::int64_t kMaxKeyFileBytes = 1 << 20;
inline constexpr std::int64_t kMaxAttachmentBytes = 5LL << 20;
inline constexpr int kSearchDebounceMs = 250;
inline constexpr int kSearchMaxChars = 200;

namespace key_file_rules {
[[nodiscard]] std::optional<std::string> check_size(std::int64_t length);
}

namespace strength_display {
[[nodiscard]] std::string normalize(std::string_view label);
[[nodiscard]] std::string text(std::string_view label);
[[nodiscard]] std::uint32_t color_rgb(std::string_view label);
[[nodiscard]] int segments(std::string_view label);
[[nodiscard]] bool is_weak(std::string_view label);
[[nodiscard]] std::string bits_text(double bits);
} // namespace strength_display

class RateLimitCountdown {
  public:
    using Clock = std::chrono::steady_clock;

    void start(int seconds, Clock::time_point now = Clock::now());
    void clear() noexcept;
    [[nodiscard]] int seconds_left(Clock::time_point now = Clock::now()) const;
    [[nodiscard]] bool is_blocked(Clock::time_point now = Clock::now()) const {
        return seconds_left(now) > 0;
    }

  private:
    Clock::time_point until_{};
};

enum class VaultScreen : std::uint8_t { Loading, Create, Locked, Unlocked };

namespace vault_screens {
[[nodiscard]] VaultScreen from_status(const VaultStatus& s) noexcept;
[[nodiscard]] std::string locked_note(std::string_view reason);
} // namespace vault_screens

namespace forms {
[[nodiscard]] std::vector<std::string_view> kdf_choices();
[[nodiscard]] std::string kdf_label(std::string_view kdf);
[[nodiscard]] std::pair<std::optional<std::string>, bool>
check_create(std::string_view password, std::string_view confirm, std::string_view strength_label);
[[nodiscard]] std::optional<std::string>
check_change_master(std::string_view current, std::string_view next, std::string_view confirm);
[[nodiscard]] std::optional<std::string>
check_export_kdbx(std::string_view master, std::string_view file_pw, std::string_view confirm);
[[nodiscard]] std::optional<std::string> check_export_csv(std::string_view master);
[[nodiscard]] bool csv_confirmed(std::string_view typed);
[[nodiscard]] std::string default_export_name(std::string_view kind, std::int64_t unix_now);
[[nodiscard]] std::pair<std::optional<int>, std::optional<std::string>>
parse_autolock(std::string_view text);
[[nodiscard]] std::pair<std::optional<int>, std::optional<std::string>>
parse_clip_clear(std::string_view text);
} // namespace forms

[[nodiscard]] std::string next_free_path(const std::string& path);

// ---- Filter & Group tree --------------------------------------------------------
enum class QuickFilterKind : std::uint8_t { All, Favorites, Category, Expiring, Trash };

struct QuickFilter {
    QuickFilterKind kind{QuickFilterKind::All};
    std::string entry_kind; // non-empty when kind == Category
};

enum class ExpiryState : std::uint8_t { None, Ok, Soon, Expired };

[[nodiscard]] ExpiryState compute_expiry_state(std::int64_t expires_at, std::int64_t unix_now);
[[nodiscard]] VaultQuery to_vault_query(const QuickFilter& filter, std::string_view search);
[[nodiscard]] std::vector<EntrySummary>
apply_client_filter(const std::vector<EntrySummary>& entries, const QuickFilter& filter,
                    const std::set<std::string>* group_ids, std::string_view search,
                    std::int64_t unix_now);

struct GroupNode {
    std::string id;
    std::string name;
    int depth{0};
    int entries{0};
};

[[nodiscard]] std::vector<GroupNode> flatten_groups(const std::vector<GroupInfo>& groups);
[[nodiscard]] std::set<std::string> group_with_descendants(const std::vector<GroupInfo>& groups,
                                                           std::string_view id);
[[nodiscard]] std::vector<GroupNode> group_choices(const std::vector<GroupInfo>& groups);
[[nodiscard]] std::optional<std::string> normalize_group_name(std::string_view name);

// ---- Detail & Reveal & TOTP -----------------------------------------------------
enum class DetailKind : std::uint8_t { Text, Link, Secret, Notes };

struct DetailRow {
    std::string key;
    std::string label;
    DetailKind kind{DetailKind::Text};
    std::string reveal_field;
    std::string known_value;
    bool concealed{false};
    bool can_copy{false};
};

[[nodiscard]] std::vector<DetailRow> build_detail_rows(const EntryDetail& d,
                                                       const CategorySpec* spec = nullptr);
[[nodiscard]] std::string display_detail_row(const DetailRow& row,
                                             const std::optional<std::string>& revealed);
[[nodiscard]] bool detail_row_needs_fetch(const DetailRow& row) noexcept;

class RevealState {
  public:
    using Clock = std::chrono::steady_clock;
    static constexpr int kSeconds = 15;

    void select_entry(std::string_view entry_id);
    void reveal(std::string_view key, Clock::time_point now = Clock::now());
    void hide(std::string_view key);
    [[nodiscard]] bool is_revealed(std::string_view key,
                                   Clock::time_point now = Clock::now()) const;
    [[nodiscard]] std::vector<std::string> take_expired(Clock::time_point now = Clock::now());
    void clear() noexcept;

  private:
    std::string entry_id_;
    std::unordered_map<std::string, Clock::time_point> until_;
};

class TotpCountdown {
  public:
    using Clock = std::chrono::steady_clock;

    void update(const TotpCode& code, Clock::time_point now = Clock::now());
    void clear() noexcept;
    [[nodiscard]] const std::string& code() const noexcept { return code_; }
    [[nodiscard]] bool has_code() const noexcept { return !code_.empty(); }
    [[nodiscard]] int seconds_left(Clock::time_point now = Clock::now()) const;
    [[nodiscard]] double fraction(Clock::time_point now = Clock::now()) const;
    [[nodiscard]] bool needs_refresh(Clock::time_point now = Clock::now()) const;

    [[nodiscard]] static std::string group_digits(std::string_view code);
    [[nodiscard]] static std::uint32_t color_rgb(int seconds_left) noexcept;

  private:
    std::string code_;
    Clock::time_point expires_{};
    int period_{30};
};

// ---- Clipboard / Session lock / KeepAlive ---------------------------------------
enum class ClearDecision : std::uint8_t { Clear, SkipChanged, SkipDisabled, SkipUnknown };

class ClipboardClearGuard {
  public:
    [[nodiscard]] bool armed() const noexcept { return seq_ != 0; }
    [[nodiscard]] std::uint32_t sequence() const noexcept { return seq_; }
    [[nodiscard]] int after_seconds() const noexcept { return after_s_; }

    void arm(std::uint32_t seq, int clear_after_s) noexcept;
    void disarm() noexcept;
    [[nodiscard]] ClearDecision on_timer(std::uint32_t current_seq) const noexcept;
    [[nodiscard]] ClearDecision on_lock(std::uint32_t current_seq) const noexcept;

  private:
    std::uint32_t seq_{0};
    int after_s_{0};
};

enum class LockTrigger : std::uint8_t {
    SessionLock,
    SessionLogoff,
    UserSwitch,
    RemoteDisconnect,
    Suspend,
    SessionUnlock,
    Resume,
    Other
};

namespace lock_policy {
[[nodiscard]] bool should_lock(LockTrigger t) noexcept;
[[nodiscard]] std::string_view reason(LockTrigger t) noexcept;
} // namespace lock_policy

namespace idle_keepalive {
[[nodiscard]] bool should_ping(std::chrono::steady_clock::time_point last_activity,
                               std::chrono::steady_clock::time_point last_ping,
                               std::chrono::steady_clock::time_point now, int autolock_s) noexcept;
[[nodiscard]] bool should_poll_totp(std::chrono::steady_clock::time_point last_activity,
                                    std::chrono::steady_clock::time_point now,
                                    int autolock_s) noexcept;
} // namespace idle_keepalive

// ---- Restore / Health / Validation / Formatting ---------------------------------
enum class RestoreMode : std::uint8_t { Entries, Merge, Replace };
[[nodiscard]] std::string_view restore_mode_wire(RestoreMode m) noexcept;
[[nodiscard]] std::string restore_mode_label(RestoreMode m);
[[nodiscard]] std::string restore_mode_describe(RestoreMode m);
[[nodiscard]] bool restore_replace_confirmed(std::string_view typed);

struct HealthRow {
    std::string id;
    std::string title;
    std::string info;
};

struct HealthGroup {
    std::string title;
    std::string hint;
    std::vector<HealthRow> items;
};

[[nodiscard]] std::vector<HealthGroup> build_health_groups(const HealthReport& r);
[[nodiscard]] std::string health_summary_text(const HealthReport& r);

struct ValidationIssue {
    std::string field;
    std::string message;
    bool is_error{false};
};

[[nodiscard]] std::vector<ValidationIssue> validate_entry_draft(const core::EntryDraft& d);
[[nodiscard]] bool has_validation_errors(const std::vector<ValidationIssue>& issues);
[[nodiscard]] bool looks_like_totp(std::string_view text);
[[nodiscard]] bool is_safe_web_url(std::string_view text);
[[nodiscard]] bool is_safe_moon_sso_url(std::string_view text);
[[nodiscard]] std::string short_url_host(std::string_view url, std::size_t max_len = 48);

[[nodiscard]] std::string normalize_entry_kind(std::string_view kind);
[[nodiscard]] bool is_creatable_kind(std::string_view kind);
[[nodiscard]] std::string kind_display_label(std::string_view kind,
                                             const std::vector<CategorySpec>& cats = {});
[[nodiscard]] std::string kind_icon_name(std::string_view kind,
                                         const std::vector<CategorySpec>& cats = {});

[[nodiscard]] std::string to_clipboard_crlf(std::string_view text);
[[nodiscard]] std::string format_bytes(std::int64_t bytes);
[[nodiscard]] std::string format_local_datetime(std::int64_t unix_sec);
[[nodiscard]] std::string format_local_date(std::int64_t unix_sec);
[[nodiscard]] std::string format_local_hhmm(std::int64_t unix_sec);
[[nodiscard]] std::string backup_reason_label(std::string_view reason);
[[nodiscard]] std::string merge_stats_text(const MergeStats& s);
[[nodiscard]] std::string normalize_search_text(std::string_view text);
[[nodiscard]] std::int64_t parse_local_date_end_unix(std::string_view yyyy_mm_dd);

} // namespace moonpassword::logic
