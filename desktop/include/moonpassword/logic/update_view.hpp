#pragma once

#include <string>

#include "moonpassword/logic/models.hpp"

namespace moonpassword::logic::update_view {

[[nodiscard]] std::string text(const UpdateInfo& u);
[[nodiscard]] std::string button_text(const UpdateInfo& u);
[[nodiscard]] bool is_actionable(const UpdateInfo& u) noexcept;

} // namespace moonpassword::logic::update_view
