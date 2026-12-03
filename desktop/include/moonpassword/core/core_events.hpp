#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

namespace moonpassword::core {

struct SshProc {
    std::uint32_t pid{0};
    std::string name;
    std::string path;
};

struct SshUse {
    std::int64_t at{0};
    std::string fingerprint;
    std::string title;
    std::string entry_id;
    std::vector<SshProc> client;
    std::string host;
    std::string host_key_fp;
    std::string user;
    std::string kind;
    std::string ns;
    bool forwarded{false};
    std::string result;
    std::string reason;

    [[nodiscard]] bool signed_ok() const noexcept { return result == "signed"; }
    [[nodiscard]] std::string program_name() const;
    static SshUse from_json(const nlohmann::json& j);
};

struct CoreStartedEvent {
    std::string type{"core.started"};
};

struct UpdateEvent {
    std::string type;
    std::string version_name;
    bool mandatory{false};
    std::string code;
};

struct VaultLockedEvent {
    std::string type{"vault.locked"};
    std::string reason;
};

struct VaultChangedEvent {
    std::string type{"vault.changed"};
    std::string reason;
};

struct SshUsedEvent {
    std::string type; // "ssh.used" or "ssh.refused"
    SshUse use;
    int suppressed{0};
};

struct SshKeysEvent {
    std::string type{"ssh.keys"};
    std::string state;
    int count{0};
    std::string keys_state;
    std::string reason;
    std::int64_t expires_at{0};
};

struct SshKeysNeededEvent {
    std::string type{"ssh.keys_needed"};
    std::vector<SshProc> client;
};

struct SshAgentEvent {
    std::string type{"ssh.agent"};
    std::string state;
    std::string pipe;
    std::string error;
};

struct AccountChangedEvent {
    std::string type{"account.changed"};
};

struct SyncChangedEvent {
    std::string type{"sync.changed"};
};

struct UnknownEvent {
    std::string type;
};

using CoreEventVariant =
    std::variant<CoreStartedEvent, UpdateEvent, VaultLockedEvent, VaultChangedEvent, SshUsedEvent,
                 SshKeysEvent, SshKeysNeededEvent, SshAgentEvent, AccountChangedEvent,
                 SyncChangedEvent, UnknownEvent>;

struct CoreEvent {
    std::string type;
    CoreEventVariant payload;

    [[nodiscard]] std::string log_line() const { return type; }
};

[[nodiscard]] CoreEvent parse_core_event(const nlohmann::json& raw);
[[nodiscard]] CoreEvent parse_core_event_text(std::string_view json_text);

} // namespace moonpassword::core
