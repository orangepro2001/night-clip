#pragma once

#include <expected>
#include <string_view>

#include <nlohmann/json.hpp>

#include "moonpassword/core/core_client.hpp"

namespace moonpassword::core {

class CoreApi {
  public:
    explicit CoreApi(ICoreCaller& caller) noexcept : caller_(caller) {}

    [[nodiscard]] std::expected<nlohmann::json, CoreError> status();
    [[nodiscard]] std::expected<nlohmann::json, CoreError> diagnostics();
    [[nodiscard]] std::expected<nlohmann::json, CoreError> settings_get();
    [[nodiscard]] std::expected<void, CoreError> settings_set(std::string_view key,
                                                              std::string_view value);

    [[nodiscard]] std::expected<nlohmann::json, CoreError> update_status();
    [[nodiscard]] std::expected<void, CoreError> update_check();
    [[nodiscard]] std::expected<void, CoreError> update_download();
    [[nodiscard]] std::expected<void, CoreError> update_config_auto(bool auto_download);

  private:
    ICoreCaller& caller_;
};

} // namespace moonpassword::core
