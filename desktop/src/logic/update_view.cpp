#include "moonpassword/logic/update_view.hpp"

#include <algorithm>
#include <cmath>

#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/strings.hpp"

namespace moonpassword::logic::update_view {

std::string text(const UpdateInfo& u) {
    if (!u.enabled) {
        return u.current_code == 0 ? std::string(strings::kUpdateDevBuild)
                                   : std::string(strings::kUpdateNotConfigured);
    }
    if (u.state == "checking") {
        return std::string(strings::kUpdateChecking);
    }
    if (u.state == "up_to_date") {
        return strings::update_up_to_date(u.current_name);
    }
    if (u.state == "available") {
        return strings::update_available(u.latest_name, u.mandatory);
    }
    if (u.state == "downloading") {
        const int pct =
            static_cast<int>(std::llround(std::clamp(u.progress_fraction(), 0.0, 1.0) * 100.0));
        return strings::update_downloading(u.latest_name, std::to_string(pct) + "%");
    }
    if (u.state == "ready") {
        return strings::update_ready(u.latest_name, u.mandatory);
    }
    if (u.state == "error") {
        const std::string detail =
            !u.error_code.empty() ? error_for_code(u.error_code) : u.error_message;
        return strings::update_error(detail);
    }
    return strings::update_current(u.current_name);
}

std::string button_text(const UpdateInfo& u) {
    switch (u.button_action()) {
    case UpdateInfo::Action::Check:
        return std::string(strings::kUpdateButtonCheck);
    case UpdateInfo::Action::Download:
        return std::string(strings::kUpdateButtonDownload);
    case UpdateInfo::Action::Install:
        return std::string(strings::kUpdateButtonInstall);
    case UpdateInfo::Action::None:
    default:
        return {};
    }
}

bool is_actionable(const UpdateInfo& u) noexcept {
    return u.state == "available" || u.state == "ready";
}

} // namespace moonpassword::logic::update_view
