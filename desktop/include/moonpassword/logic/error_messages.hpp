#pragma once

#include <string>
#include <string_view>

namespace moonpassword::logic {

[[nodiscard]] std::string error_for_code(std::string_view code);
[[nodiscard]] std::string error_for_vault(std::string_view code, int retry_after_s = 0);
[[nodiscard]] std::string error_for_ssh(std::string_view code, std::string_view reason = {},
                                        bool wrong = false);
[[nodiscard]] std::string error_for_sync(std::string_view code);

} // namespace moonpassword::logic
