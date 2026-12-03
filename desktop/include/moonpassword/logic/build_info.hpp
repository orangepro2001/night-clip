#pragma once

#include <cstdint>
#include <string_view>

namespace moonpassword::logic::build_info {

#ifndef CB_VERSION_CODE
#define CB_VERSION_CODE 0
#endif

#ifndef CB_VERSION_NAME
#define CB_VERSION_NAME "0.0.0-dev"
#endif

#ifndef CB_UPDATE_URL
#define CB_UPDATE_URL ""
#endif

inline constexpr std::int64_t kVersionCode = CB_VERSION_CODE;
inline constexpr std::string_view kVersionName = CB_VERSION_NAME;
inline constexpr std::string_view kUpdateUrl = CB_UPDATE_URL;

} // namespace moonpassword::logic::build_info
