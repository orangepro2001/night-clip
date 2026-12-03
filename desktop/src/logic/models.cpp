#include "moonpassword/logic/models.hpp"

#include <algorithm>
#include <filesystem>

#include "moonpassword/logic/key_store.hpp"
#include "moonpassword/logic/ssh_logic.hpp"

namespace moonpassword::logic {

namespace {
std::string j_str(const nlohmann::json& j, std::string_view key, std::string_view def = {}) {
    if (!j.is_object()) {
        return std::string(def);
    }
    auto it = j.find(key);
    if (it != j.end() && it->is_string()) {
        return it->get<std::string>();
    }
    return std::string(def);
}

std::int64_t j_i64(const nlohmann::json& j, std::string_view key, std::int64_t def = 0) {
    if (!j.is_object()) {
        return def;
    }
    auto it = j.find(key);
    if (it != j.end() && it->is_number_integer()) {
        return it->get<std::int64_t>();
    }
    return def;
}

double j_f64(const nlohmann::json& j, std::string_view key, double def = 0.0) {
    if (!j.is_object()) {
        return def;
    }
    auto it = j.find(key);
    if (it != j.end() && it->is_number()) {
        return it->get<double>();
    }
    return def;
}

bool j_bool(const nlohmann::json& j, std::string_view key, bool def = false) {
    if (!j.is_object()) {
        return def;
    }
    auto it = j.find(key);
    if (it != j.end() && it->is_boolean()) {
        return it->get<bool>();
    }
    return def;
}

std::vector<std::string> j_str_arr(const nlohmann::json& j, std::string_view key) {
    std::vector<std::string> out;
    if (!j.is_object()) {
        return out;
    }
    auto it = j.find(key);
    if (it == j.end() || !it->is_array()) {
        return out;
    }
    for (const auto& item : *it) {
        if (item.is_string()) {
            out.push_back(item.get<std::string>());
        }
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> j_vault_refs(const nlohmann::json& j) {
    std::vector<std::pair<std::string, std::string>> out;
    if (!j.is_object()) {
        return out;
    }
    auto it = j.find("in_vault");
    if (it == j.end() || !it->is_array()) {
        return out;
    }
    for (const auto& item : *it) {
        if (item.is_object()) {
            out.emplace_back(j_str(item, "entry_id"), j_str(item, "title"));
        }
    }
    return out;
}

std::vector<DiffItem> j_diff_items(const nlohmann::json& j, std::string_view key) {
    std::vector<DiffItem> out;
    if (!j.is_object()) {
        return out;
    }
    auto it = j.find(key);
    if (it == j.end() || !it->is_array()) {
        return out;
    }
    for (const auto& item : *it) {
        if (item.is_object()) {
            out.push_back(DiffItem{
                .id = j_str(item, "id"),
                .title = j_str(item, "title"),
                .modified_at = j_i64(item, "modified_at"),
            });
        }
    }
    return out;
}

std::vector<HealthIssue> j_health_issues(const nlohmann::json& j, std::string_view key) {
    std::vector<HealthIssue> out;
    if (!j.is_object()) {
        return out;
    }
    auto it = j.find(key);
    if (it == j.end() || !it->is_array()) {
        return out;
    }
    for (const auto& item : *it) {
        if (item.is_object()) {
            out.push_back(HealthIssue{
                .id = j_str(item, "id"),
                .title = j_str(item, "title"),
                .info = j_str(item, "info"),
            });
        }
    }
    return out;
}
} // namespace

void VaultCreds::wipe() noexcept {
    secure_zero_string(password);
    if (!key_file.empty()) {
        secure_zero(key_file.data(), key_file.size());
        key_file.clear();
    }
}

void PasswordChange::wipe() noexcept { secure_zero_string(password); }
void CopyResult::wipe() noexcept { secure_zero_string(value); }

VaultStatus VaultStatus::from_json(const nlohmann::json& j) {
    VaultStatus s;
    s.exists = j_bool(j, "exists");
    s.unlocked = j_bool(j, "unlocked");
    s.autolock_s = static_cast<int>(j_i64(j, "autolock_s", 300));
    s.clip_clear_s = static_cast<int>(j_i64(j, "clip_clear_s", 20));
    s.retry_after_s = static_cast<int>(j_i64(j, "retry_after_s", 0));
    s.entries = static_cast<int>(j_i64(j, "entries", 0));
    s.backups = static_cast<int>(j_i64(j, "backups", 0));
    s.last_manual_backup_at = j_i64(j, "last_manual_backup_at", 0);
    s.key_file = j_bool(j, "key_file");
    if (j.is_object() && j.contains("kdf") && j.at("kdf").is_object()) {
        const auto& kdf_obj = j.at("kdf");
        const auto mem = j_i64(kdf_obj, "memory_mib", j_i64(kdf_obj, "MemoryMiB", 0));
        const auto iter = j_i64(kdf_obj, "iterations", j_i64(kdf_obj, "Iterations", 0));
        if (mem > 0 || iter > 0) {
            s.kdf = "Argon2d " + std::to_string(mem) + " MiB × " + std::to_string(iter);
        }
    }
    return s;
}

PasswordStrength PasswordStrength::from_json(const nlohmann::json& j) {
    return PasswordStrength{
        .bits = j_f64(j, "bits", 0.0),
        .label = j_str(j, "label", "very_weak"),
    };
}

TemplateField TemplateField::from_json(const nlohmann::json& j) {
    return TemplateField{
        .key = j_str(j, "key"),
        .label = j_str(j, "label"),
        .type = j_str(j, "type", "text"),
        .is_protected = j_bool(j, "protected"),
        .section = j_str(j, "section"),
    };
}

CategorySpec CategorySpec::from_json(const nlohmann::json& j) {
    CategorySpec c;
    c.kind = j_str(j, "kind");
    c.label = j_str(j, "label");
    c.icon = j_str(j, "icon");
    c.subtitle = j_str(j, "subtitle");
    c.notes = j_bool(j, "notes", true);
    if (j.is_object() && j.contains("fields") && j.at("fields").is_array()) {
        for (const auto& f : j.at("fields")) {
            c.fields.push_back(TemplateField::from_json(f));
        }
    }
    return c;
}

std::vector<CategorySpec> CategorySpec::list_from_json(const nlohmann::json& j) {
    std::vector<CategorySpec> out;
    if (j.is_object() && j.contains("categories") && j.at("categories").is_array()) {
        for (const auto& c : j.at("categories")) {
            out.push_back(CategorySpec::from_json(c));
        }
    }
    return out;
}

int VaultOverview::count_for_kind(std::string_view kind) const {
    for (const auto& [k, cnt] : by_kind) {
        if (k == kind) {
            return cnt;
        }
    }
    return 0;
}

VaultOverview VaultOverview::from_json(const nlohmann::json& j) {
    VaultOverview o;
    o.total = static_cast<int>(j_i64(j, "total"));
    o.favorites = static_cast<int>(j_i64(j, "favorites"));
    o.trash = static_cast<int>(j_i64(j, "trash"));
    if (j.is_object() && j.contains("by_kind") && j.at("by_kind").is_object()) {
        for (const auto& [k, v] : j.at("by_kind").items()) {
            if (v.is_number_integer()) {
                o.by_kind.emplace_back(k, v.get<int>());
            }
        }
    }
    if (j.is_object() && j.contains("tags") && j.at("tags").is_array()) {
        for (const auto& t : j.at("tags")) {
            if (t.is_object()) {
                o.tags.push_back(TagCount{
                    .name = j_str(t, "name"),
                    .count = static_cast<int>(j_i64(t, "count")),
                });
            }
        }
    }
    return o;
}

std::vector<PasswordChange> PasswordChange::list_from_json(const nlohmann::json& j) {
    std::vector<PasswordChange> out;
    if (j.is_object() && j.contains("passwords") && j.at("passwords").is_array()) {
        for (const auto& item : j.at("passwords")) {
            if (item.is_object()) {
                out.push_back(PasswordChange{
                    .password = j_str(item, "password"),
                    .used_until = j_i64(item, "used_until"),
                });
            }
        }
    }
    return out;
}

EntrySummary EntrySummary::from_json(const nlohmann::json& j) {
    EntrySummary e;
    e.id = j_str(j, "id");
    e.group_id = j_str(j, "group_id");
    e.kind = j_str(j, "kind", "login");
    e.title = j_str(j, "title");
    e.username = j_str(j, "username");
    e.url = j_str(j, "url");
    e.subtitle = j_str(j, "subtitle");
    e.tags = j_str_arr(j, "tags");
    e.has_password = j_bool(j, "has_password");
    e.has_totp = j_bool(j, "has_totp");
    e.has_attachments = j_bool(j, "has_attachments");
    e.favorite = j_bool(j, "favorite");
    e.modified_at = j_i64(j, "modified_at");
    e.expires_at = j_i64(j, "expires_at");
    e.in_trash = j_bool(j, "in_trash");
    return e;
}

std::vector<EntrySummary> EntrySummary::list_from_json(const nlohmann::json& j) {
    std::vector<EntrySummary> out;
    if (j.is_object() && j.contains("entries") && j.at("entries").is_array()) {
        for (const auto& item : j.at("entries")) {
            out.push_back(EntrySummary::from_json(item));
        }
    }
    return out;
}

std::string SshKeyInfo::type_text() const { return ssh_text::algo(algo, bits); }

SshKeyInfo SshKeyInfo::from_json(const nlohmann::json& j) {
    SshKeyInfo k;
    k.entry_id = j_str(j, "entry_id");
    k.title = j_str(j, "title");
    k.group_path = j_str(j, "group_path");
    k.key_attachment = j_str(j, "key_attachment");
    k.algo = j_str(j, "algo");
    k.bits = static_cast<int>(j_i64(j, "bits"));
    k.fingerprint = j_str(j, "fingerprint");
    k.comment = j_str(j, "comment");
    k.public_key = j_str(j, "public_key");
    k.agent = j_bool(j, "agent");
    k.loaded = j_bool(j, "loaded");
    k.source_format = j_str(j, "source_format");
    k.encrypted = j_bool(j, "encrypted");
    k.problem = j_str(j, "problem");
    k.reason = j_str(j, "reason");
    k.last_used_at = j_i64(j, "last_used_at");
    k.expires_at = j_i64(j, "expires_at");
    k.hosts = j_str_arr(j, "hosts");
    return k;
}

std::vector<AttachmentInfo> EntryDetail::other_attachments() const {
    if (!ssh.has_value()) {
        return attachments;
    }
    std::vector<AttachmentInfo> out;
    for (const auto& a : attachments) {
        if (a.name != "KeeAgent.settings" && a.name != ssh->key_attachment) {
            out.push_back(a);
        }
    }
    return out;
}

EntryDetail EntryDetail::from_json(const nlohmann::json& j) {
    EntryDetail d;
    d.summary = EntrySummary::from_json(j);
    d.notes = j_str(j, "notes");
    d.has_password = j_bool(j, "has_password");
    d.history = static_cast<int>(j_i64(j, "history"));
    d.created_at = j_i64(j, "created_at");
    if (j.is_object() && j.contains("fields") && j.at("fields").is_array()) {
        for (const auto& f : j.at("fields")) {
            d.fields.push_back(EntryFieldInfo{
                .name = j_str(f, "name"),
                .value = j_str(f, "value"),
                .is_protected = j_bool(f, "protected"),
                .has_value = j_bool(f, "has_value"),
            });
        }
    }
    if (j.is_object() && j.contains("attachments") && j.at("attachments").is_array()) {
        for (const auto& a : j.at("attachments")) {
            d.attachments.push_back(AttachmentInfo{
                .name = j_str(a, "name"),
                .size = j_i64(a, "size"),
            });
        }
    }
    if (j.is_object() && j.contains("password_strength")) {
        d.strength = PasswordStrength::from_json(j.at("password_strength"));
    }
    if (j.is_object() && j.contains("ssh") && j.at("ssh").is_object()) {
        d.ssh = SshKeyInfo::from_json(j.at("ssh"));
    }
    return d;
}

std::vector<GroupInfo> GroupInfo::list_from_json(const nlohmann::json& j) {
    std::vector<GroupInfo> out;
    if (j.is_object() && j.contains("groups") && j.at("groups").is_array()) {
        for (const auto& g : j.at("groups")) {
            out.push_back(GroupInfo{
                .id = j_str(g, "id"),
                .parent_id = j_str(g, "parent_id"),
                .name = j_str(g, "name"),
                .path = j_str(g, "path"),
                .entries = static_cast<int>(j_i64(g, "entries")),
                .is_trash = j_bool(g, "is_trash"),
            });
        }
    }
    return out;
}

std::vector<VersionInfo> VersionInfo::list_from_json(const nlohmann::json& j) {
    std::vector<VersionInfo> out;
    if (j.is_object() && j.contains("versions") && j.at("versions").is_array()) {
        for (const auto& v : j.at("versions")) {
            out.push_back(VersionInfo{
                .index = static_cast<int>(j_i64(v, "index")),
                .modified_at = j_i64(v, "modified_at"),
                .title = j_str(v, "title"),
                .username = j_str(v, "username"),
                .url = j_str(v, "url"),
            });
        }
    }
    return out;
}

BackupInfo BackupInfo::from_json(const nlohmann::json& j) {
    return BackupInfo{
        .name = j_str(j, "name"),
        .time = j_i64(j, "time"),
        .size = j_i64(j, "size"),
        .reason = j_str(j, "reason"),
    };
}

std::vector<BackupInfo> BackupInfo::list_from_json(const nlohmann::json& j) {
    std::vector<BackupInfo> out;
    if (j.is_object() && j.contains("backups") && j.at("backups").is_array()) {
        for (const auto& b : j.at("backups")) {
            out.push_back(BackupInfo::from_json(b));
        }
    }
    return out;
}

BackupCheck BackupCheck::from_json(const nlohmann::json& j) {
    return BackupCheck{
        .entries = static_cast<int>(j_i64(j, "entries")),
        .groups = static_cast<int>(j_i64(j, "groups")),
        .in_trash = static_cast<int>(j_i64(j, "in_trash")),
        .modified_at = j_i64(j, "modified_at"),
    };
}

RestorePreview RestorePreview::from_json(const nlohmann::json& j) {
    return RestorePreview{
        .only_in_backup = j_diff_items(j, "only_in_backup"),
        .only_in_current = j_diff_items(j, "only_in_current"),
        .changed = j_diff_items(j, "changed"),
        .same = static_cast<int>(j_i64(j, "same")),
    };
}

MergeStats MergeStats::from_json(const nlohmann::json& j) {
    const nlohmann::json s =
        (j.is_object() && j.contains("stats") && j.at("stats").is_object()) ? j.at("stats") : j;
    return MergeStats{
        .entries_added = static_cast<int>(j_i64(s, "entries_added")),
        .entries_updated = static_cast<int>(j_i64(s, "entries_updated")),
        .entries_removed = static_cast<int>(j_i64(s, "entries_removed")),
        .entries_moved = static_cast<int>(j_i64(s, "entries_moved")),
        .groups_added = static_cast<int>(j_i64(s, "groups_added")),
        .groups_removed = static_cast<int>(j_i64(s, "groups_removed")),
    };
}

HealthReport HealthReport::from_json(const nlohmann::json& j) {
    HealthReport r;
    r.weak = j_health_issues(j, "weak");
    r.reused = j_health_issues(j, "reused");
    r.old_entries = j_health_issues(j, "old");
    r.expired = j_health_issues(j, "expired");
    r.expiring = j_health_issues(j, "expiring");
    r.insecure = j_health_issues(j, "insecure");
    r.without_totp = static_cast<int>(j_i64(j, "without_totp"));
    r.total = static_cast<int>(j_i64(j, "total"));
    r.score = static_cast<int>(j_i64(j, "score", 100));
    return r;
}

SshKeyList SshKeyList::from_json(const nlohmann::json& j) {
    SshKeyList out;
    out.vault_unlocked = j_bool(j, "vault_unlocked");
    if (j.is_object() && j.contains("keys") && j.at("keys").is_array()) {
        for (const auto& k : j.at("keys")) {
            out.keys.push_back(SshKeyInfo::from_json(k));
        }
    }
    return out;
}

std::string SshInspect::type_text() const { return ssh_text::algo(algo, bits); }

SshInspect SshInspect::from_json(const nlohmann::json& j) {
    SshInspect out;
    out.format = j_str(j, "format");
    out.encrypted = j_bool(j, "encrypted");
    out.cipher = j_str(j, "cipher");
    out.kdf = j_str(j, "kdf");
    out.needs_passphrase = j_bool(j, "needs_passphrase");
    out.wrong_passphrase = j_bool(j, "wrong_passphrase");
    out.algo = j_str(j, "algo");
    out.bits = static_cast<int>(j_i64(j, "bits"));
    out.fingerprint = j_str(j, "fingerprint");
    out.comment = j_str(j, "comment");
    out.public_key = j_str(j, "public_key");
    out.in_vault = j_vault_refs(j);
    return out;
}

SshStored SshStored::from_json(const nlohmann::json& j) {
    return SshStored{
        .id = j_str(j, "id"),
        .fingerprint = j_str(j, "fingerprint"),
        .public_key = j_str(j, "public_key"),
        .algo = j_str(j, "algo"),
        .bits = static_cast<int>(j_i64(j, "bits")),
        .attachment_name = j_str(j, "attachment_name"),
    };
}

std::string SshScanItem::file_name() const {
    return std::filesystem::path(path).filename().string();
}

std::string SshScanItem::type_text() const { return ssh_text::algo(algo, bits); }

SshScanItem SshScanItem::from_json(const nlohmann::json& j) {
    SshScanItem item;
    item.path = j_str(j, "path");
    item.format = j_str(j, "format");
    item.encrypted = j_bool(j, "encrypted");
    item.algo = j_str(j, "algo");
    item.bits = static_cast<int>(j_i64(j, "bits"));
    item.fingerprint = j_str(j, "fingerprint");
    item.comment = j_str(j, "comment");
    item.pub_path = j_str(j, "pub_path");
    item.pub_state = j_str(j, "pub_state");
    item.config_hosts = j_str_arr(j, "config_hosts");
    item.problem = j_str(j, "problem");
    item.in_vault = j_vault_refs(j);
    if (j.is_object() && j.contains("referenced_by") && j.at("referenced_by").is_array()) {
        for (const auto& r : j.at("referenced_by")) {
            if (r.is_object()) {
                item.referenced_by.push_back(SshRef{
                    .file = j_str(r, "file"),
                    .line = static_cast<int>(j_i64(r, "line")),
                });
            }
        }
    }
    return item;
}

SshConfigHost SshConfigHost::from_json(const nlohmann::json& j) {
    return SshConfigHost{
        .aliases = j_str_arr(j, "aliases"),
        .host_name = j_str(j, "host_name"),
        .user = j_str(j, "user"),
        .port = j_str(j, "port"),
        .identity_files = j_str_arr(j, "identity_files"),
    };
}

std::string SshConfigTarget::binding() const {
    if (known_host.empty()) {
        return {};
    }
    return std::string(ssh_hosts::kExactPrefix) + known_host;
}

SshConfigTarget SshConfigTarget::from_json(const nlohmann::json& j) {
    return SshConfigTarget{
        .alias = j_str(j, "alias"),
        .host_name = j_str(j, "host_name"),
        .port = static_cast<int>(j_i64(j, "port")),
        .known_host = j_str(j, "known_host"),
    };
}

SshConfigTargets SshConfigTargets::from_json(const nlohmann::json& j) {
    SshConfigTargets out;
    out.partial = j_bool(j, "partial");
    if (j.is_object() && j.contains("targets") && j.at("targets").is_array()) {
        for (const auto& t : j.at("targets")) {
            out.targets.push_back(SshConfigTarget::from_json(t));
        }
    }
    return out;
}

SshScan SshScan::from_json(const nlohmann::json& j) {
    SshScan out;
    out.dir = j_str(j, "dir");
    out.skipped = static_cast<int>(j_i64(j, "skipped"));
    out.vault_unlocked = j_bool(j, "vault_unlocked");
    out.config_partial = j_bool(j, "config_partial");
    if (j.is_object() && j.contains("items") && j.at("items").is_array()) {
        for (const auto& it : j.at("items")) {
            out.items.push_back(SshScanItem::from_json(it));
        }
    }
    if (j.is_object() && j.contains("config_hosts") && j.at("config_hosts").is_array()) {
        for (const auto& h : j.at("config_hosts")) {
            out.config_hosts.push_back(SshConfigHost::from_json(h));
        }
    }
    return out;
}

SshStatus SshStatus::from_json(const nlohmann::json& j) {
    SshStatus s;
    s.supported = j_bool(j, "supported", true);
    s.enabled = j_bool(j, "enabled");
    s.state = j_str(j, "state", "stopped");
    s.pipe = j_str(j, "pipe");
    s.error = j_str(j, "error");
    s.keys_loaded = static_cast<int>(j_i64(j, "keys_loaded"));
    s.keys_state = j_str(j, "keys_state", "empty");
    s.expires_at = j_i64(j, "expires_at");
    s.vault_unlocked = j_bool(j, "vault_unlocked");
    s.ttl_s = static_cast<int>(j_i64(j, "ttl_s", 14400));
    s.allow_forwarding = j_bool(j, "allow_forwarding");
    s.connections = static_cast<int>(j_i64(j, "connections"));
    return s;
}

SshSelfTest SshSelfTest::from_json(const nlohmann::json& j) {
    return SshSelfTest{
        .ok = j_bool(j, "ok"),
        .listed = static_cast<int>(j_i64(j, "listed")),
        .fingerprints = j_str_arr(j, "fingerprints"),
        .error = j_str(j, "error"),
    };
}

UpdateInfo::Action UpdateInfo::button_action() const noexcept {
    if (!enabled) {
        return Action::None;
    }
    if (state == "available") {
        return Action::Download;
    }
    if (state == "ready") {
        return Action::Install;
    }
    if (state == "checking" || state == "downloading") {
        return Action::None;
    }
    return Action::Check;
}

double UpdateInfo::progress_fraction() const noexcept {
    if (total <= 0) {
        return 0.0;
    }
    return std::clamp(static_cast<double>(received) / static_cast<double>(total), 0.0, 1.0);
}

UpdateInfo UpdateInfo::from_json(const nlohmann::json& j) {
    UpdateInfo u;
    u.enabled = j_bool(j, "enabled");
    u.auto_download = j_bool(j, "auto");
    u.state = j_str(j, "state");
    u.current_code = j_i64(j, "current_code");
    u.current_name = j_str(j, "current_name");
    u.mandatory = j_bool(j, "mandatory");
    u.received = j_i64(j, "received");
    u.total = j_i64(j, "total");
    u.ready_path = j_str(j, "ready_path");
    if (j.is_object() && j.contains("latest") && j.at("latest").is_object()) {
        const auto& l = j.at("latest");
        u.latest_code = j_i64(l, "version_code");
        u.latest_name = j_str(l, "version_name");
        u.notes = j_str(l, "notes");
    }
    if (j.is_object() && j.contains("error") && j.at("error").is_object()) {
        const auto& e = j.at("error");
        u.error_code = j_str(e, "code");
        u.error_message = j_str(e, "message");
    }
    return u;
}

AccountStatus AccountStatus::from_json(const nlohmann::json& j) {
    return AccountStatus{
        .state = j_str(j, "state", "signed_out"),
        .name = j_str(j, "name"),
        .username = j_str(j, "username"),
        .error = j_str(j, "error"),
    };
}

SyncStatus SyncStatus::from_json(const nlohmann::json& j) {
    return SyncStatus{
        .enabled = j_bool(j, "enabled"),
        .last_sync = j_i64(j, "last_sync"),
        .error = j_str(j, "error"),
    };
}

PairStatus PairStatus::from_json(const nlohmann::json& j) {
    return PairStatus{
        .state = j_str(j, "state"),
        .code = j_str(j, "code"),
        .device = j_str(j, "device"),
    };
}

} // namespace moonpassword::logic
