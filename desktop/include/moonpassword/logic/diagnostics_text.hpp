#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace moonpassword::logic {

[[nodiscard]] std::string build_diagnostics_text(const nlohmann::json& diag,
                                                 std::string_view app_version,
                                                 std::int64_t now_unix_sec);

} // namespace moonpassword::logic
