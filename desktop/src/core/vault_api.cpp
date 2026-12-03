#include "moonpassword/core/vault_api.hpp"

#include <algorithm>
#include <cctype>
#include <set>

#include "moonpassword/logic/key_store.hpp"

namespace moonpassword::core {

namespace {
nlohmann::json creds_json(const logic::VaultCreds& creds) {
    nlohmann::json j{{"password", creds.password}};
    if (!creds.key_file.empty()) {
        j["key_file_b64"] = logic::base64_encode(creds.key_file);
    }
    return j;
}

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
} // namespace

GeneratorOptions GeneratorOptions::clamped() const {
    GeneratorOptions o = *this;
    o.length = std::clamp(o.length, 8, 64);
    o.words = std::clamp(o.words, 3, 20);
    o.lower = o.lower || !(o.upper || o.digits || o.symbols);
    if (o.separator.size() > 8) {
        o.separator.resize(8);
    }
    return o;
}

nlohmann::json GeneratorOptions::to_params() const {
    const auto o = clamped();
    if (o.passphrase) {
        return nlohmann::json{
            {"type", "passphrase"},
            {"words", o.words},
            {"separator", o.separator.empty() ? std::string("-") : o.separator},
            {"capitalize", o.capitalize},
            {"number", o.number},
        };
    }
    return nlohmann::json{
        {"type", "password"},
        {"length", o.length},
        {"lower", o.lower},
        {"upper", o.upper},
        {"digits", o.digits},
        {"symbols", o.symbols},
        {"exclude_ambiguous", o.exclude_ambiguous},
    };
}

std::vector<std::string> EntryDraft::tags() const {
    std::vector<std::string> out;
    std::vector<std::string> seen_lower;
    std::string cur;
    auto flush = [&]() {
        std::string t = trim_copy(cur);
        cur.clear();
        if (t.empty()) {
            return;
        }
        for (const auto& s : seen_lower) {
            if (iequals(s, t)) {
                return;
            }
        }
        seen_lower.push_back(t);
        out.push_back(std::move(t));
    };
    for (std::size_t i = 0; i < tags_text.size();) {
        const unsigned char c = static_cast<unsigned char>(tags_text[i]);
        if (c == ',' || c == ';') {
            flush();
            ++i;
            continue;
        }
        // UTF-8 fullwidth comma U+FF0C (EF BC 8C) or semicolon U+FF1B (EF BC 9B)
        if (i + 2 < tags_text.size() && static_cast<unsigned char>(tags_text[i]) == 0xEF &&
            static_cast<unsigned char>(tags_text[i + 1]) == 0xBC &&
            (static_cast<unsigned char>(tags_text[i + 2]) == 0x8C ||
             static_cast<unsigned char>(tags_text[i + 2]) == 0x9B)) {
            flush();
            i += 3;
            continue;
        }
        cur.push_back(tags_text[i]);
        ++i;
    }
    flush();
    return out;
}

bool EntryDraft::same_content_as(const EntryDraft& other) const {
    if (kind != other.kind || title != other.title || username != other.username ||
        password != other.password || url != other.url || notes != other.notes ||
        totp != other.totp || expires_at != other.expires_at) {
        return false;
    }
    if (tags() != other.tags()) {
        return false;
    }
    if (fields.size() != other.fields.size()) {
        return false;
    }
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (fields[i].name != other.fields[i].name || fields[i].value != other.fields[i].value ||
            fields[i].is_protected != other.fields[i].is_protected) {
            return false;
        }
    }
    return true;
}

nlohmann::json EntryDraft::to_params(bool include_group) const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& f : fields) {
        const std::string name = trim_copy(f.name);
        if (name.empty() && f.value.empty()) {
            continue;
        }
        arr.push_back(nlohmann::json{
            {"name", name},
            {"value", f.value},
            {"protected", f.is_protected},
        });
    }
    nlohmann::json entry{
        {"kind", kind},
        {"title", trim_copy(title)},
        {"username", username},
        {"password", password},
        {"url", trim_copy(url)},
        {"notes", notes},
        {"tags", tags()},
        {"fields", std::move(arr)},
        {"totp", trim_copy(totp)},
        {"expires_at", expires_at},
    };
    if (include_group && !group_id.empty()) {
        entry["group_id"] = group_id;
    }
    return entry;
}

void EntryDraft::wipe() noexcept {
    logic::secure_zero_string(password);
    logic::secure_zero_string(totp);
    logic::secure_zero_string(notes);
    for (auto& f : fields) {
        logic::secure_zero_string(f.value);
    }
}

std::expected<logic::VaultStatus, CoreError> VaultApi::status() {
    auto r = caller_.call("vault.status");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::VaultStatus::from_json(*r);
}

std::expected<std::vector<logic::CategorySpec>, CoreError> VaultApi::categories() {
    auto r = caller_.call("vault.categories");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::CategorySpec::list_from_json(*r);
}

std::expected<logic::VaultOverview, CoreError> VaultApi::overview() {
    auto r = caller_.call("vault.overview");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::VaultOverview::from_json(*r);
}

std::expected<int, CoreError> VaultApi::create(const logic::VaultCreds& creds,
                                               std::string_view kdf) {
    nlohmann::json p = creds_json(creds);
    p["kdf"] = kdf;
    auto r = caller_.call("vault.create", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("create_ms", 0);
}

std::expected<int, CoreError> VaultApi::unlock(const logic::VaultCreds& creds) {
    auto r = caller_.call("vault.unlock", creds_json(creds));
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("unlock_ms", 0);
}

std::expected<void, CoreError> VaultApi::lock(std::string_view reason) {
    auto r = caller_.call("vault.lock", nlohmann::json{{"reason", reason}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> VaultApi::verify_master(const logic::VaultCreds& creds) {
    auto r = caller_.call("vault.verify_master", creds_json(creds));
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<int, CoreError> VaultApi::change_master(const logic::VaultCreds& current,
                                                      const logic::VaultCreds& next,
                                                      std::string_view kdf, bool purge_backups) {
    nlohmann::json p = creds_json(current);
    p["new"] = creds_json(next);
    if (!kdf.empty()) {
        p["kdf"] = kdf;
    }
    if (purge_backups) {
        p["purge_backups"] = true;
    }
    auto r = caller_.call("vault.change_master", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("purged", 0);
}

std::expected<void, CoreError> VaultApi::touch() {
    auto r = caller_.call("vault.touch");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<std::vector<logic::EntrySummary>, CoreError>
VaultApi::list(const logic::VaultQuery& query) {
    nlohmann::json p = nlohmann::json::object();
    if (!query.query.empty()) {
        p["query"] = query.query;
    }
    if (!query.group_id.empty()) {
        p["group_id"] = query.group_id;
    }
    if (!query.kind.empty()) {
        p["kind"] = query.kind;
    }
    if (!query.tag.empty()) {
        p["tag"] = query.tag;
    }
    if (query.favorite) {
        p["favorite"] = true;
    }
    if (query.only_trash) {
        p["trash"] = true;
    }
    if (query.include_trash) {
        p["include_trash"] = true;
    }
    auto r = caller_.call("vault.list", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::EntrySummary::list_from_json(*r);
}

std::expected<logic::EntryDetail, CoreError> VaultApi::get(std::string_view id) {
    auto r = caller_.call("vault.get", nlohmann::json{{"id", id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::EntryDetail::from_json(*r);
}

std::expected<std::string, CoreError> VaultApi::reveal(std::string_view id,
                                                       std::string_view field) {
    auto r = caller_.call("vault.reveal", nlohmann::json{{"id", id}, {"field", field}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("value", std::string{});
}

std::expected<logic::CopyResult, CoreError> VaultApi::copy(std::string_view id,
                                                           std::string_view field) {
    auto r = caller_.call("vault.copy", nlohmann::json{{"id", id}, {"field", field}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::CopyResult{
        .value = r->value("value", std::string{}),
        .clear_after_s = r->value("clear_after_s", 0),
    };
}

std::expected<logic::TotpCode, CoreError> VaultApi::totp(std::string_view id) {
    auto r = caller_.call("vault.totp", nlohmann::json{{"id", id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::TotpCode{
        .code = r->value("code", std::string{}),
        .seconds_left = r->value("seconds_left", 0),
    };
}

std::expected<std::string, CoreError> VaultApi::add(const EntryDraft& draft) {
    auto r = caller_.call("vault.add", nlohmann::json{{"entry", draft.to_params(true)}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("id", std::string{});
}

std::expected<void, CoreError> VaultApi::update(std::string_view id, const EntryDraft& draft) {
    auto r =
        caller_.call("vault.update", nlohmann::json{{"id", id}, {"entry", draft.to_params(false)}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> VaultApi::set_favorite(std::string_view id, bool favorite) {
    auto r = caller_.call("vault.set_favorite", nlohmann::json{{"id", id}, {"favorite", favorite}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<std::vector<logic::PasswordChange>, CoreError>
VaultApi::password_history(std::string_view id) {
    auto r = caller_.call("vault.password_history", nlohmann::json{{"id", id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::PasswordChange::list_from_json(*r);
}

std::expected<bool, CoreError> VaultApi::remove(std::string_view id) {
    auto r = caller_.call("vault.delete", nlohmann::json{{"id", id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("permanent", false);
}

std::expected<void, CoreError> VaultApi::restore_entry(std::string_view id) {
    auto r = caller_.call("vault.restore_entry", nlohmann::json{{"id", id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<int, CoreError> VaultApi::empty_trash() {
    auto r = caller_.call("vault.empty_trash");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("removed", 0);
}

std::expected<void, CoreError> VaultApi::move(std::string_view id, std::string_view group_id) {
    auto r = caller_.call("vault.move", nlohmann::json{{"id", id}, {"group_id", group_id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<std::vector<logic::VersionInfo>, CoreError> VaultApi::history(std::string_view id) {
    auto r = caller_.call("vault.history", nlohmann::json{{"id", id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::VersionInfo::list_from_json(*r);
}

std::expected<void, CoreError> VaultApi::history_restore(std::string_view id, int index) {
    auto r = caller_.call("vault.history_restore", nlohmann::json{{"id", id}, {"index", index}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<std::vector<logic::GroupInfo>, CoreError> VaultApi::groups() {
    auto r = caller_.call("vault.groups");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::GroupInfo::list_from_json(*r);
}

std::expected<std::string, CoreError> VaultApi::group_add(std::string_view parent_id,
                                                          std::string_view name) {
    auto r =
        caller_.call("vault.group_add", nlohmann::json{{"parent_id", parent_id}, {"name", name}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("id", std::string{});
}

std::expected<void, CoreError> VaultApi::group_rename(std::string_view id, std::string_view name) {
    auto r = caller_.call("vault.group_rename", nlohmann::json{{"id", id}, {"name", name}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> VaultApi::group_delete(std::string_view id) {
    auto r = caller_.call("vault.group_delete", nlohmann::json{{"id", id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> VaultApi::attach_add(std::string_view id, std::string_view name,
                                                    std::string_view path) {
    auto r = caller_.call("vault.attach_add",
                          nlohmann::json{{"id", id}, {"name", name}, {"path", path}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<std::int64_t, CoreError>
VaultApi::attach_save(std::string_view id, std::string_view name, std::string_view path) {
    auto r = caller_.call("vault.attach_get",
                          nlohmann::json{{"id", id}, {"name", name}, {"path", path}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("size", std::int64_t{0});
}

std::expected<void, CoreError> VaultApi::attach_remove(std::string_view id, std::string_view name) {
    auto r = caller_.call("vault.attach_remove", nlohmann::json{{"id", id}, {"name", name}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<logic::GeneratedSecret, CoreError>
VaultApi::generate(const GeneratorOptions& options) {
    auto r = caller_.call("vault.generate", options.to_params());
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    logic::PasswordStrength st;
    if (r->contains("strength")) {
        st = logic::PasswordStrength::from_json(r->at("strength"));
    }
    return logic::GeneratedSecret{
        .value = r->value("value", std::string{}),
        .strength = std::move(st),
    };
}

std::expected<logic::PasswordStrength, CoreError> VaultApi::strength(std::string_view password) {
    auto r = caller_.call("vault.strength", nlohmann::json{{"password", password}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::PasswordStrength::from_json(*r);
}

std::expected<logic::HealthReport, CoreError> VaultApi::health() {
    auto r = caller_.call("vault.health");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::HealthReport::from_json(*r);
}

std::expected<std::vector<logic::BackupInfo>, CoreError> VaultApi::backup_list() {
    auto r = caller_.call("vault.backup_list");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::BackupInfo::list_from_json(*r);
}

std::expected<logic::BackupInfo, CoreError> VaultApi::backup_now() {
    auto r = caller_.call("vault.backup_now");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::BackupInfo::from_json(*r);
}

std::expected<logic::BackupCheck, CoreError>
VaultApi::backup_verify(std::string_view name, const logic::VaultCreds& creds) {
    nlohmann::json p = creds_json(creds);
    p["name"] = name;
    auto r = caller_.call("vault.backup_verify", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::BackupCheck::from_json(*r);
}

std::expected<logic::RestorePreview, CoreError>
VaultApi::restore_preview(std::string_view name, const std::optional<logic::VaultCreds>& creds) {
    nlohmann::json p{{"name", name}};
    if (creds.has_value() && !creds->password.empty()) {
        nlohmann::json c = creds_json(*creds);
        p.update(c);
    }
    auto r = caller_.call("vault.restore_preview", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::RestorePreview::from_json(*r);
}

std::expected<logic::MergeStats, CoreError>
VaultApi::restore(std::string_view name, std::string_view mode, std::span<const std::string> ids,
                  const std::optional<logic::VaultCreds>& creds) {
    nlohmann::json p{{"name", name}, {"mode", mode}};
    if (!ids.empty()) {
        p["ids"] = ids;
    }
    if (creds.has_value() && !creds->password.empty()) {
        nlohmann::json c = creds_json(*creds);
        p.update(c);
    }
    auto r = caller_.call("vault.restore", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::MergeStats::from_json(*r);
}

std::expected<logic::MergeStats, CoreError> VaultApi::import_file(std::string_view path,
                                                                  const logic::VaultCreds& creds) {
    nlohmann::json p = creds_json(creds);
    p["path"] = path;
    auto r = caller_.call("vault.import_file", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::MergeStats::from_json(*r);
}

std::expected<std::pair<int, int>, CoreError> VaultApi::import_csv(std::string_view path) {
    auto r = caller_.call("vault.import_csv", nlohmann::json{{"path", path}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return std::pair<int, int>{r->value("added", 0), r->value("skipped", 0)};
}

std::expected<void, CoreError> VaultApi::export_file(std::string_view path,
                                                     const logic::VaultCreds& master,
                                                     const logic::VaultCreds& file_creds) {
    nlohmann::json p{
        {"path", path},
        {"confirm_password", master.password},
        {"password", file_creds.password},
    };
    if (!master.key_file.empty()) {
        p["confirm_key_file_b64"] = logic::base64_encode(master.key_file);
    }
    if (!file_creds.key_file.empty()) {
        p["key_file_b64"] = logic::base64_encode(file_creds.key_file);
    }
    auto r = caller_.call("vault.export_file", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> VaultApi::export_csv(std::string_view path,
                                                    const logic::VaultCreds& master) {
    nlohmann::json p{{"path", path}, {"confirm_password", master.password}};
    if (!master.key_file.empty()) {
        p["confirm_key_file_b64"] = logic::base64_encode(master.key_file);
    }
    auto r = caller_.call("vault.export_csv", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<EntryDraft, CoreError> load_entry_draft(VaultApi& api, std::string_view id) {
    auto detail_res = api.get(id);
    if (!detail_res) {
        return std::unexpected(std::move(detail_res.error()));
    }
    const auto& d = *detail_res;
    EntryDraft draft;
    draft.id = d.summary.id;
    draft.group_id = d.summary.group_id;
    draft.kind = d.summary.kind.empty() ? std::string("login") : d.summary.kind;
    draft.title = d.summary.title;
    draft.username = d.summary.username;
    draft.url = d.summary.url;
    draft.notes = d.notes;
    draft.expires_at = d.summary.expires_at;
    for (std::size_t i = 0; i < d.summary.tags.size(); ++i) {
        if (i > 0) {
            draft.tags_text += ", ";
        }
        draft.tags_text += d.summary.tags[i];
    }
    if (d.has_password) {
        auto pw = api.reveal(id, "password");
        if (!pw) {
            return std::unexpected(std::move(pw.error()));
        }
        draft.password = std::move(*pw);
    }
    if (d.summary.has_totp) {
        auto tp = api.reveal(id, "totp_secret");
        if (!tp) {
            return std::unexpected(std::move(tp.error()));
        }
        draft.totp = std::move(*tp);
    }
    for (const auto& f : d.fields) {
        std::string val = f.value;
        if (f.is_protected) {
            if (f.has_value) {
                auto fv = api.reveal(id, "field:" + f.name);
                if (!fv) {
                    return std::unexpected(std::move(fv.error()));
                }
                val = std::move(*fv);
            } else {
                val.clear();
            }
        }
        draft.fields.push_back(DraftField{
            .name = f.name,
            .value = std::move(val),
            .is_protected = f.is_protected,
        });
    }
    return draft;
}

} // namespace moonpassword::core
