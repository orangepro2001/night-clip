#include "moonpassword/core/ssh_api.hpp"

#include "moonpassword/logic/key_store.hpp"

namespace moonpassword::core {

SshSource SshSource::from_pasted(std::string_view utf8_text) {
    std::vector<std::uint8_t> bytes(utf8_text.begin(), utf8_text.end());
    SshSource s;
    s.data_b64 = logic::base64_encode(bytes);
    if (!bytes.empty()) {
        logic::secure_zero(bytes.data(), bytes.size());
    }
    return s;
}

std::expected<logic::SshStatus, CoreError> SshApi::status() {
    auto r = caller_.call("ssh.status");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SshStatus::from_json(*r);
}

std::expected<logic::SshKeyList, CoreError> SshApi::keys() {
    auto r = caller_.call("ssh.keys");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SshKeyList::from_json(*r);
}

std::expected<std::vector<SshUse>, CoreError> SshApi::recent(int limit) {
    auto r = caller_.call("ssh.recent", nlohmann::json{{"limit", limit}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    std::vector<SshUse> out;
    if (r->contains("uses") && r->at("uses").is_array()) {
        for (const auto& u : r->at("uses")) {
            out.push_back(SshUse::from_json(u));
        }
    }
    return out;
}

std::expected<logic::SshSelfTest, CoreError> SshApi::self_test() {
    auto r = caller_.call("ssh.selftest");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SshSelfTest::from_json(*r);
}

std::expected<logic::SshScan, CoreError> SshApi::scan(std::string_view dir) {
    nlohmann::json p = nlohmann::json::object();
    if (!dir.empty()) {
        p["dir"] = dir;
    }
    auto r = caller_.call("ssh.scan", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SshScan::from_json(*r);
}

std::expected<logic::SshConfigTargets, CoreError> SshApi::config_targets(std::string_view path) {
    nlohmann::json p = nlohmann::json::object();
    if (!path.empty()) {
        p["path"] = path;
    }
    auto r = caller_.call("ssh.config_targets", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SshConfigTargets::from_json(*r);
}

std::expected<logic::SshInspect, CoreError> SshApi::inspect(const SshSource& src,
                                                            std::string_view passphrase) {
    nlohmann::json p = nlohmann::json::object();
    if (!src.path.empty()) {
        p["path"] = src.path;
    } else {
        p["data_b64"] = src.data_b64;
    }
    if (!passphrase.empty()) {
        p["passphrase"] = passphrase;
    }
    auto r = caller_.call("ssh.inspect", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SshInspect::from_json(*r);
}

std::expected<logic::SshStored, CoreError>
SshApi::import_key(const SshSource& src, std::string_view passphrase, std::string_view title,
                   std::string_view group_id, bool agent, std::string_view attachment_name,
                   bool allow_duplicate) {
    nlohmann::json p{{"agent", agent}, {"allow_duplicate", allow_duplicate}};
    if (!src.path.empty()) {
        p["path"] = src.path;
    } else {
        p["data_b64"] = src.data_b64;
    }
    if (!passphrase.empty()) {
        p["passphrase"] = passphrase;
    }
    if (!title.empty()) {
        p["title"] = title;
    }
    if (!group_id.empty()) {
        p["group_id"] = group_id;
    }
    if (!attachment_name.empty()) {
        p["attachment_name"] = attachment_name;
    }
    auto r = caller_.call("ssh.import", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SshStored::from_json(*r);
}

std::expected<logic::SshStored, CoreError> SshApi::generate(std::string_view type, int bits,
                                                            std::string_view title,
                                                            std::string_view comment,
                                                            std::string_view group_id, bool agent) {
    nlohmann::json p{{"type", type}, {"title", title}, {"agent", agent}};
    if (bits > 0) {
        p["bits"] = bits;
    }
    if (!comment.empty()) {
        p["comment"] = comment;
    }
    if (!group_id.empty()) {
        p["group_id"] = group_id;
    }
    auto r = caller_.call("ssh.generate", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SshStored::from_json(*r);
}

std::expected<std::string, CoreError> SshApi::write_pub(std::string_view path,
                                                        std::string_view id) {
    auto r = caller_.call("ssh.write_pub", nlohmann::json{{"path", path}, {"id", id}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("state", std::string{});
}

std::expected<bool, CoreError> SshApi::set_agent(std::string_view id, bool enabled) {
    auto r = caller_.call("ssh.set_agent", nlohmann::json{{"id", id}, {"enabled", enabled}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("agent", false);
}

std::expected<std::string, CoreError> SshApi::normalize(std::string_view id,
                                                        std::string_view passphrase) {
    nlohmann::json p{{"id", id}};
    if (!passphrase.empty()) {
        p["passphrase"] = passphrase;
    }
    auto r = caller_.call("ssh.normalize", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("fingerprint", std::string{});
}

std::expected<std::vector<std::string>, CoreError>
SshApi::set_hosts(std::string_view id, std::span<const std::string> hosts) {
    auto r = caller_.call("ssh.set_hosts", nlohmann::json{{"id", id}, {"hosts", hosts}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    std::vector<std::string> out;
    if (r->contains("hosts") && r->at("hosts").is_array()) {
        for (const auto& h : r->at("hosts")) {
            if (h.is_string()) {
                out.push_back(h.get<std::string>());
            }
        }
    }
    return out;
}

std::expected<std::int64_t, CoreError>
SshApi::export_key(std::string_view id, std::string_view format, std::string_view passphrase,
                   std::string_view path, const logic::VaultCreds& master) {
    nlohmann::json p{
        {"id", id},
        {"format", format},
        {"path", path},
        {"password", master.password},
    };
    if (!master.key_file.empty()) {
        p["key_file_b64"] = logic::base64_encode(master.key_file);
    }
    if (!passphrase.empty()) {
        p["passphrase"] = passphrase;
    }
    auto r = caller_.call("ssh.export", p);
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("size", std::int64_t{0});
}

} // namespace moonpassword::core
