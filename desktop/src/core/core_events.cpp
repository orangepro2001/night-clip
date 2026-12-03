#include "moonpassword/core/core_events.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace moonpassword::core {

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

std::string strip_exe(std::string s) {
    if (s.size() >= 4 && iequals(std::string_view(s).substr(s.size() - 4), ".exe")) {
        s.resize(s.size() - 4);
    }
    return s;
}

bool is_ssh_client(std::string_view name) {
    return iequals(name, "ssh.exe") || iequals(name, "ssh") || iequals(name, "ssh-add.exe") ||
           iequals(name, "ssh-keygen.exe") || iequals(name, "scp.exe") || iequals(name, "sftp.exe");
}

bool is_shell_proc(std::string_view name) {
    return iequals(name, "cmd.exe") || iequals(name, "powershell.exe") ||
           iequals(name, "pwsh.exe") || iequals(name, "bash.exe") || iequals(name, "sh.exe") ||
           iequals(name, "conhost.exe") || iequals(name, "WindowsTerminal.exe") ||
           iequals(name, "OpenConsole.exe") || iequals(name, "wsl.exe");
}

std::vector<SshProc> parse_procs(const nlohmann::json& j) {
    std::vector<SshProc> out;
    if (!j.is_object()) {
        return out;
    }
    auto it = j.find("client");
    if (it == j.end() || !it->is_array()) {
        return out;
    }
    for (const auto& item : *it) {
        if (!item.is_object()) {
            continue;
        }
        SshProc proc;
        proc.pid = static_cast<std::uint32_t>(std::max<std::int64_t>(0, j_i64(item, "pid")));
        proc.name = j_str(item, "name");
        proc.path = j_str(item, "path");
        out.push_back(std::move(proc));
    }
    return out;
}
} // namespace

std::string SshUse::program_name() const {
    for (const auto& p : client) {
        if (!p.name.empty() && !is_ssh_client(p.name) && !is_shell_proc(p.name)) {
            return strip_exe(p.name);
        }
    }
    if (!client.empty() && !client[0].name.empty()) {
        return strip_exe(client[0].name);
    }
    return {};
}

SshUse SshUse::from_json(const nlohmann::json& j) {
    SshUse u;
    u.at = j_i64(j, "at");
    u.fingerprint = j_str(j, "fingerprint");
    u.title = j_str(j, "title");
    u.entry_id = j_str(j, "entry_id");
    u.client = parse_procs(j);
    u.host = j_str(j, "host");
    u.host_key_fp = j_str(j, "host_key_fp");
    u.user = j_str(j, "user");
    u.kind = j_str(j, "kind");
    u.ns = j_str(j, "namespace");
    u.forwarded = j_bool(j, "forwarded");
    u.result = j_str(j, "result");
    u.reason = j_str(j, "reason");
    return u;
}

CoreEvent parse_core_event(const nlohmann::json& raw) {
    if (!raw.is_object()) {
        return CoreEvent{.type = {}, .payload = UnknownEvent{}};
    }
    const std::string type = j_str(raw, "type");
    CoreEvent ev{.type = type, .payload = UnknownEvent{.type = type}};
    if (type == "core.started") {
        ev.payload = CoreStartedEvent{};
    } else if (type == "vault.changed") {
        ev.payload = VaultChangedEvent{.reason = j_str(raw, "reason")};
    } else if (type == "vault.locked") {
        ev.payload = VaultLockedEvent{.reason = j_str(raw, "reason")};
    } else if (type == "ssh.used" || type == "ssh.refused") {
        ev.payload = SshUsedEvent{
            .type = type,
            .use = SshUse::from_json(raw),
            .suppressed = static_cast<int>(j_i64(raw, "suppressed")),
        };
    } else if (type == "ssh.keys") {
        ev.payload = SshKeysEvent{
            .state = j_str(raw, "state"),
            .count = static_cast<int>(j_i64(raw, "count")),
            .keys_state = j_str(raw, "keys_state"),
            .reason = j_str(raw, "reason"),
            .expires_at = j_i64(raw, "expires_at"),
        };
    } else if (type == "ssh.keys_needed") {
        ev.payload = SshKeysNeededEvent{.client = parse_procs(raw)};
    } else if (type == "ssh.agent") {
        ev.payload = SshAgentEvent{
            .state = j_str(raw, "state"),
            .pipe = j_str(raw, "pipe"),
            .error = j_str(raw, "error"),
        };
    } else if (type == "account.changed") {
        ev.payload = AccountChangedEvent{};
    } else if (type == "sync.changed") {
        ev.payload = SyncChangedEvent{};
    } else if (type.starts_with("update.")) {
        ev.payload = UpdateEvent{
            .type = type,
            .version_name = j_str(raw, "version_name"),
            .mandatory = j_bool(raw, "mandatory"),
            .code = j_str(raw, "code"),
        };
    }
    return ev;
}

CoreEvent parse_core_event_text(std::string_view json_text) {
    auto doc = nlohmann::json::parse(json_text, nullptr, false);
    if (doc.is_discarded()) {
        return CoreEvent{.type = {}, .payload = UnknownEvent{}};
    }
    return parse_core_event(doc);
}

} // namespace moonpassword::core
