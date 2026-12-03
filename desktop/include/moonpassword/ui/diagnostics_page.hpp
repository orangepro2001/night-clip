#pragma once

#include "moonpassword/ui/app_controller.hpp"
#include "moonpassword/ui/widgets.hpp"

namespace moonpassword::ui {

[[nodiscard]] AppPagePanel* create_diagnostics_page(wxWindow* parent, AppController& controller);

} // namespace moonpassword::ui
