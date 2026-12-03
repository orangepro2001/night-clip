#include "moonpassword/core/core_api.hpp"

namespace moonpassword::core {

std::expected<nlohmann::json, CoreError> CoreApi::status() { return caller_.call("status"); }

std::expected<nlohmann::json, CoreError> CoreApi::diagnostics() {
    return caller_.call("diagnostics.get");
}

std::expected<nlohmann::json, CoreError> CoreApi::settings_get() {
    return caller_.call("settings.get");
}

std::expected<void, CoreError> CoreApi::settings_set(std::string_view key, std::string_view value) {
    auto r = caller_.call("settings.set", nlohmann::json{{"key", key}, {"value", value}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<nlohmann::json, CoreError> CoreApi::update_status() {
    return caller_.call("update.status");
}

std::expected<void, CoreError> CoreApi::update_check() {
    auto r = caller_.call("update.check");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> CoreApi::update_download() {
    auto r = caller_.call("update.download");
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

std::expected<void, CoreError> CoreApi::update_config_auto(bool auto_download) {
    auto r = caller_.call("update.config", nlohmann::json{{"auto", auto_download}});
    if (!r) {
        return std::unexpected(std::move(r.error()));
    }
    return {};
}

} // namespace moonpassword::core
