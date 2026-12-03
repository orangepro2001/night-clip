#include "moonpassword/logic/diagnostics_text.hpp"

#include <ctime>
#include <sstream>

#include "moonpassword/logic/strings.hpp"

namespace moonpassword::logic {

namespace {
std::string j_str(const nlohmann::json& j, std::string_view key, std::string_view def = {}) {
    if (!j.is_object()) {
        return std::string(def);
    }
    auto it = j.find(key);
    if (it != j.end() && it->is_string()) {
        return it->get<std::string>();
    }
    return std::string(def);
}

std::int64_t j_i64(const nlohmann::json& j, std::string_view key, std::int64_t def = 0) {
    if (!j.is_object()) {
        return def;
    }
    auto it = j.find(key);
    if (it != j.end() && it->is_number_integer()) {
        return it->get<std::int64_t>();
    }
    return def;
}

bool j_bool(const nlohmann::json& j, std::string_view key, bool def = false) {
    if (!j.is_object()) {
        return def;
    }
    auto it = j.find(key);
    if (it != j.end() && it->is_boolean()) {
        return it->get<bool>();
    }
    return def;
}
} // namespace

std::string build_diagnostics_text(const nlohmann::json& diag, std::string_view app_version,
                                   std::int64_t now_unix_sec) {
    const std::time_t tt = static_cast<std::time_t>(now_unix_sec);
    std::tm tm_local{};
#ifdef _WIN32
    localtime_s(&tm_local, &tt);
#else
    localtime_r(&tt, &tm_local);
#endif
    char stamp[32]{};
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tm_local);

    std::ostringstream oss;
    oss << strings::kAppName << " 诊断信息\n";
    oss << "时间: " << stamp << "\n";
    oss << "应用版本: " << app_version << "\n";
    oss << "核心版本: " << j_str(diag, "core", "?") << "\n";
    oss << "平台: " << j_str(diag, "platform", "?") << "\n";
    oss << "丢弃的事件数: " << j_i64(diag, "events_dropped") << "\n";

    if (diag.is_object() && diag.contains("ssh") && diag.at("ssh").is_object()) {
        const auto& ssh = diag.at("ssh");
        const auto err = j_str(ssh, "error");
        oss << "SSH 代理: " << (j_bool(ssh, "enabled") ? "开" : "关") << "，状态 "
            << j_str(ssh, "state") << "，管道 " << j_str(ssh, "pipe") << "，已加载 "
            << j_i64(ssh, "keys_loaded") << " 把（" << j_str(ssh, "keys_state") << "）";
        if (!err.empty()) {
            oss << "，错误: " << err;
        }
        oss << "\n";
    }

    if (diag.is_object() && diag.contains("update") && diag.at("update").is_object()) {
        const auto& upd = diag.at("update");
        oss << "更新: 状态 " << j_str(upd, "state") << "，当前 " << j_str(upd, "current_name")
            << "（" << j_i64(upd, "current_code") << "），"
            << (j_bool(upd, "enabled") ? "已启用" : "未启用") << "\n";
    }
    return oss.str();
}

} // namespace moonpassword::logic
