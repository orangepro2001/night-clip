#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "moonpassword/core/core_events.hpp"

namespace moonpassword::logic {

struct VaultCreds {
    std::string password;
    std::vector<std::uint8_t> key_file;

    void wipe() noexcept;
};

struct VaultStatus {
    bool exists{false};
    bool unlocked{false};
    int autolock_s{300};
    int clip_clear_s{20};
    int retry_after_s{0};
    int entries{0};
    int backups{0};
    std::int64_t last_manual_backup_at{0};
    std::string kdf;
    bool key_file{false};

    static VaultStatus from_json(const nlohmann::json& j);
};

struct PasswordStrength {
    double bits{0.0};
    std::string label{"very_weak"};

    static PasswordStrength from_json(const nlohmann::json& j);
};

struct TemplateField {
    std::string key;
    std::string label;
    std::string
        type; // text, multiline, password, pin, url, email, phone, date, month_year, totp, number
    bool is_protected{false};
    std::string section;

    static TemplateField from_json(const nlohmann::json& j);
};

struct CategorySpec {
    std::string kind;
    std::string label;
    std::string icon;
    std::vector<TemplateField> fields;
    std::string subtitle;
    bool notes{true};

    static CategorySpec from_json(const nlohmann::json& j);
    static std::vector<CategorySpec> list_from_json(const nlohmann::json& j);
};

struct TagCount {
    std::string name;
    int count{0};
};

struct VaultOverview {
    int total{0};
    int favorites{0};
    std::vector<std::pair<std::string, int>> by_kind;
    std::vector<TagCount> tags;
    int trash{0};

    [[nodiscard]] int count_for_kind(std::string_view kind) const;
    static VaultOverview from_json(const nlohmann::json& j);
};

struct PasswordChange {
    std::string password;
    std::int64_t used_until{0};

    void wipe() noexcept;
    static std::vector<PasswordChange> list_from_json(const nlohmann::json& j);
};

struct EntrySummary {
    std::string id;
    std::string group_id;
    std::string kind{"login"};
    std::string title;
    std::string username;
    std::string url;
    std::string subtitle;
    std::vector<std::string> tags;
    bool has_password{false};
    bool has_totp{false};
    bool has_attachments{false};
    bool favorite{false};
    std::int64_t modified_at{0};
    std::int64_t expires_at{0};
    bool in_trash{false};

    static EntrySummary from_json(const nlohmann::json& j);
    static std::vector<EntrySummary> list_from_json(const nlohmann::json& j);
};

struct EntryFieldInfo {
    std::string name;
    std::string value;
    bool is_protected{false};
    bool has_value{false};
};

struct AttachmentInfo {
    std::string name;
    std::int64_t size{0};
};

struct SshKeyInfo {
    std::string entry_id;
    std::string title;
    std::string group_path;
    std::string key_attachment;
    std::string algo;
    int bits{0};
    std::string fingerprint;
    std::string comment;
    std::string public_key;
    bool agent{false};
    bool loaded{false};
    std::string source_format;
    bool encrypted{false};
    std::string problem;
    std::string reason;
    std::int64_t last_used_at{0};
    std::int64_t expires_at{0};
    std::vector<std::string> hosts;

    [[nodiscard]] bool usable() const noexcept {
        return problem.empty() || problem == "missing_settings";
    }
    [[nodiscard]] std::string type_text() const;
    static SshKeyInfo from_json(const nlohmann::json& j);
};

struct EntryDetail {
    EntrySummary summary;
    std::string notes;
    std::vector<EntryFieldInfo> fields;
    bool has_password{false};
    std::vector<AttachmentInfo> attachments;
    int history{0};
    std::int64_t created_at{0};
    PasswordStrength strength;
    std::optional<SshKeyInfo> ssh;

    [[nodiscard]] const std::string& id() const noexcept { return summary.id; }
    [[nodiscard]] std::vector<AttachmentInfo> other_attachments() const;
    static EntryDetail from_json(const nlohmann::json& j);
};

struct GroupInfo {
    std::string id;
    std::string parent_id;
    std::string name;
    std::string path;
    int entries{0};
    bool is_trash{false};

    static std::vector<GroupInfo> list_from_json(const nlohmann::json& j);
};

struct VersionInfo {
    int index{0};
    std::int64_t modified_at{0};
    std::string title;
    std::string username;
    std::string url;

    static std::vector<VersionInfo> list_from_json(const nlohmann::json& j);
};

struct TotpCode {
    std::string code;
    int seconds_left{0};
};

struct BackupInfo {
    std::string name;
    std::int64_t time{0};
    std::int64_t size{0};
    std::string reason;

    static BackupInfo from_json(const nlohmann::json& j);
    static std::vector<BackupInfo> list_from_json(const nlohmann::json& j);
};

struct BackupCheck {
    int entries{0};
    int groups{0};
    int in_trash{0};
    std::int64_t modified_at{0};

    static BackupCheck from_json(const nlohmann::json& j);
};

struct DiffItem {
    std::string id;
    std::string title;
    std::int64_t modified_at{0};
};

struct RestorePreview {
    std::vector<DiffItem> only_in_backup;
    std::vector<DiffItem> only_in_current;
    std::vector<DiffItem> changed;
    int same{0};

    static RestorePreview from_json(const nlohmann::json& j);
};

struct MergeStats {
    int entries_added{0};
    int entries_updated{0};
    int entries_removed{0};
    int entries_moved{0};
    int groups_added{0};
    int groups_removed{0};

    static MergeStats from_json(const nlohmann::json& j);
};

struct HealthIssue {
    std::string id;
    std::string title;
    std::string info;
};

struct HealthReport {
    std::vector<HealthIssue> weak;
    std::vector<HealthIssue> reused;
    std::vector<HealthIssue> old_entries;
    std::vector<HealthIssue> expired;
    std::vector<HealthIssue> expiring;
    std::vector<HealthIssue> insecure;
    int without_totp{0};
    int total{0};
    int score{100};

    [[nodiscard]] int issue_count() const noexcept {
        return static_cast<int>(weak.size() + reused.size() + old_entries.size() + expired.size() +
                                insecure.size());
    }
    static HealthReport from_json(const nlohmann::json& j);
};

struct GeneratedSecret {
    std::string value;
    PasswordStrength strength;
};

struct CopyResult {
    std::string value;
    int clear_after_s{0};

    void wipe() noexcept;
};

struct VaultQuery {
    std::string query;
    std::string group_id;
    std::string kind;
    std::string tag;
    bool favorite{false};
    bool only_trash{false};
    bool include_trash{false};
};

struct SshKeyList {
    bool vault_unlocked{false};
    std::vector<SshKeyInfo> keys;

    static SshKeyList from_json(const nlohmann::json& j);
};

struct SshInspect {
    std::string format;
    bool encrypted{false};
    std::string cipher;
    std::string kdf;
    bool needs_passphrase{false};
    bool wrong_passphrase{false};
    std::string algo;
    int bits{0};
    std::string fingerprint;
    std::string comment;
    std::string public_key;
    std::vector<std::pair<std::string, std::string>> in_vault;

    [[nodiscard]] std::string type_text() const;
    static SshInspect from_json(const nlohmann::json& j);
};

struct SshStored {
    std::string id;
    std::string fingerprint;
    std::string public_key;
    std::string algo;
    int bits{0};
    std::string attachment_name;

    static SshStored from_json(const nlohmann::json& j);
};

struct SshRef {
    std::string file;
    int line{0};
};

struct SshScanItem {
    std::string path;
    std::string format;
    bool encrypted{false};
    std::string algo;
    int bits{0};
    std::string fingerprint;
    std::string comment;
    std::string pub_path;
    std::string pub_state;
    std::vector<std::string> config_hosts;
    std::vector<SshRef> referenced_by;
    std::string problem;
    std::vector<std::pair<std::string, std::string>> in_vault;

    [[nodiscard]] std::string file_name() const;
    [[nodiscard]] bool in_vault_already() const noexcept { return !in_vault.empty(); }
    [[nodiscard]] std::string type_text() const;
    static SshScanItem from_json(const nlohmann::json& j);
};

struct SshConfigHost {
    std::vector<std::string> aliases;
    std::string host_name;
    std::string user;
    std::string port;
    std::vector<std::string> identity_files;

    static SshConfigHost from_json(const nlohmann::json& j);
};

struct SshConfigTarget {
    std::string alias;
    std::string host_name;
    int port{0};
    std::string known_host;

    [[nodiscard]] std::string binding() const;
    static SshConfigTarget from_json(const nlohmann::json& j);
};

struct SshConfigTargets {
    std::vector<SshConfigTarget> targets;
    bool partial{false};

    static SshConfigTargets from_json(const nlohmann::json& j);
};

struct SshScan {
    std::string dir;
    std::vector<SshScanItem> items;
    int skipped{0};
    bool vault_unlocked{false};
    std::vector<SshConfigHost> config_hosts;
    bool config_partial{false};

    static SshScan from_json(const nlohmann::json& j);
};

struct SshStatus {
    bool supported{true};
    bool enabled{false};
    std::string state{"stopped"};
    std::string pipe;
    std::string error;
    int keys_loaded{0};
    std::string keys_state{"empty"};
    std::int64_t expires_at{0};
    bool vault_unlocked{false};
    int ttl_s{14400};
    bool allow_forwarding{false};
    int connections{0};

    [[nodiscard]] bool listening() const noexcept { return state == "listening"; }
    [[nodiscard]] bool in_grace() const noexcept { return keys_state == "grace"; }
    static SshStatus from_json(const nlohmann::json& j);
};

struct SshSelfTest {
    bool ok{false};
    int listed{0};
    std::vector<std::string> fingerprints;
    std::string error;

    static SshSelfTest from_json(const nlohmann::json& j);
};

struct UpdateInfo {
    bool enabled{false};
    bool auto_download{false};
    std::string state;
    std::int64_t current_code{0};
    std::string current_name;
    std::int64_t latest_code{0};
    std::string latest_name;
    std::string notes;
    bool mandatory{false};
    std::int64_t received{0};
    std::int64_t total{0};
    std::string ready_path;
    std::string error_code;
    std::string error_message;

    enum class Action : std::uint8_t { None, Check, Download, Install };

    [[nodiscard]] Action button_action() const noexcept;
    [[nodiscard]] double progress_fraction() const noexcept;
    static UpdateInfo from_json(const nlohmann::json& j);
};

struct AccountStatus {
    std::string state; // signed_out, authorizing, signed_in, unavailable
    std::string name;
    std::string username;
    std::string error;

    static AccountStatus from_json(const nlohmann::json& j);
};

struct SyncStatus {
    bool enabled{false};
    std::int64_t last_sync{0};
    std::string error;

    static SyncStatus from_json(const nlohmann::json& j);
};

struct PairStatus {
    std::string state;
    std::string code;
    std::string device;

    static PairStatus from_json(const nlohmann::json& j);
};

} // namespace moonpassword::logic
