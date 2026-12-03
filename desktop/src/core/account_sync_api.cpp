#include "moonpassword/core/account_sync_api.hpp"

namespace moonpassword::core {

std::expected<logic::AccountStatus, CoreError> AccountSyncApi::account_status() {
    auto r = caller_.call("account.status");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::AccountStatus::from_json(*r);
}

std::expected<std::string, CoreError> AccountSyncApi::account_login() {
    auto r = caller_.call("account.login");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("authorization_url", std::string{});
}

std::expected<void, CoreError> AccountSyncApi::account_cancel() {
    auto r = caller_.call("account.cancel");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> AccountSyncApi::account_logout() {
    auto r = caller_.call("account.logout");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<logic::SyncStatus, CoreError> AccountSyncApi::sync_status() {
    auto r = caller_.call("sync.status");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::SyncStatus::from_json(*r);
}

std::expected<std::string, CoreError> AccountSyncApi::sync_enable(std::string_view mode,
                                                                  std::string_view key) {
    auto r = caller_.call("sync.enable", nlohmann::json{{"mode", mode}, {"key", key}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("error", std::string{});
}

std::expected<void, CoreError> AccountSyncApi::sync_now() {
    auto r = caller_.call("sync.now");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> AccountSyncApi::sync_disconnect() {
    auto r = caller_.call("sync.disconnect");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<std::string, CoreError> AccountSyncApi::sync_recovery_key() {
    auto r = caller_.call("sync.recovery_key");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return r->value("key", std::string{});
}

std::expected<logic::PairStatus, CoreError> AccountSyncApi::sync_pair_start() {
    auto r = caller_.call("sync.pair_start");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::PairStatus::from_json(*r);
}

std::expected<logic::PairStatus, CoreError> AccountSyncApi::sync_pair_prepare() {
    auto r = caller_.call("sync.pair_prepare");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::PairStatus::from_json(*r);
}

std::expected<logic::PairStatus, CoreError> AccountSyncApi::sync_pair_status() {
    auto r = caller_.call("sync.pair_status");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::PairStatus::from_json(*r);
}

std::expected<logic::PairStatus, CoreError>
AccountSyncApi::sync_pair_approve(std::string_view code) {
    auto r = caller_.call("sync.pair_approve", nlohmann::json{{"code", code}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return logic::PairStatus::from_json(*r);
}

std::expected<void, CoreError> AccountSyncApi::sync_pair_cancel() {
    auto r = caller_.call("sync.pair_cancel");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

} // namespace moonpassword::core
