#pragma once

#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "moonpassword/core/core_client.hpp"
#include "moonpassword/logic/models.hpp"

namespace moonpassword::core {

struct SshSource {
    std::string path;
    std::string data_b64;

    static SshSource from_file(std::string p) {
        return SshSource{.path = std::move(p), .data_b64 = {}};
    }
    static SshSource from_pasted(std::string_view utf8_text);
};

class SshApi {
  public:
    explicit SshApi(ICoreCaller& caller) noexcept : caller_(caller) {}

    [[nodiscard]] std::expected<logic::SshStatus, CoreError> status();
    [[nodiscard]] std::expected<logic::SshKeyList, CoreError> keys();
    [[nodiscard]] std::expected<std::vector<SshUse>, CoreError> recent(int limit = 20);
    [[nodiscard]] std::expected<logic::SshSelfTest, CoreError> self_test();
    [[nodiscard]] std::expected<logic::SshScan, CoreError> scan(std::string_view dir = {});
    [[nodiscard]] std::expected<logic::SshConfigTargets, CoreError>
    config_targets(std::string_view path = {});
    [[nodiscard]] std::expected<logic::SshInspect, CoreError>
    inspect(const SshSource& src, std::string_view passphrase = {});
    [[nodiscard]] std::expected<logic::SshStored, CoreError>
    import_key(const SshSource& src, std::string_view passphrase, std::string_view title,
               std::string_view group_id, bool agent, std::string_view attachment_name = {},
               bool allow_duplicate = false);
    [[nodiscard]] std::expected<logic::SshStored, CoreError>
    generate(std::string_view type, int bits, std::string_view title, std::string_view comment,
             std::string_view group_id, bool agent);
    [[nodiscard]] std::expected<std::string, CoreError> write_pub(std::string_view path,
                                                                  std::string_view id);
    [[nodiscard]] std::expected<bool, CoreError> set_agent(std::string_view id, bool enabled);
    [[nodiscard]] std::expected<std::string, CoreError> normalize(std::string_view id,
                                                                  std::string_view passphrase = {});
    [[nodiscard]] std::expected<std::vector<std::string>, CoreError>
    set_hosts(std::string_view id, std::span<const std::string> hosts);
    [[nodiscard]] std::expected<std::int64_t, CoreError>
    export_key(std::string_view id, std::string_view format, std::string_view passphrase,
               std::string_view path, const logic::VaultCreds& master);

  private:
    ICoreCaller& caller_;
};

} // namespace moonpassword::core
