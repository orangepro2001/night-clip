#pragma once

#include <expected>
#include <string>
#include <string_view>

#include "moonpassword/core/core_client.hpp"
#include "moonpassword/logic/models.hpp"

namespace moonpassword::core {

class AccountSyncApi {
  public:
    explicit AccountSyncApi(ICoreCaller& caller) noexcept : caller_(caller) {}

    [[nodiscard]] std::expected<logic::AccountStatus, CoreError> account_status();
    [[nodiscard]] std::expected<std::string, CoreError> account_login();
    [[nodiscard]] std::expected<void, CoreError> account_cancel();
    [[nodiscard]] std::expected<void, CoreError> account_logout();

    [[nodiscard]] std::expected<logic::SyncStatus, CoreError> sync_status();
    [[nodiscard]] std::expected<std::string, CoreError> sync_enable(std::string_view mode,
                                                                    std::string_view key = {});
    [[nodiscard]] std::expected<void, CoreError> sync_now();
    [[nodiscard]] std::expected<void, CoreError> sync_disconnect();
    [[nodiscard]] std::expected<std::string, CoreError> sync_recovery_key();

    [[nodiscard]] std::expected<logic::PairStatus, CoreError> sync_pair_start();
    [[nodiscard]] std::expected<logic::PairStatus, CoreError> sync_pair_prepare();
    [[nodiscard]] std::expected<logic::PairStatus, CoreError> sync_pair_status();
    [[nodiscard]] std::expected<logic::PairStatus, CoreError>
    sync_pair_approve(std::string_view code);
    [[nodiscard]] std::expected<void, CoreError> sync_pair_cancel();

  private:
    ICoreCaller& caller_;
};

} // namespace moonpassword::core
