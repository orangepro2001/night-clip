#include "moonpassword/core/core_client.hpp"

namespace moonpassword::core {

CoreHost::~CoreHost() { shutdown(); }

void CoreHost::set_event_callback(EventCallback cb) {
    std::scoped_lock lk(cb_mu_);
    event_cb_ = std::move(cb);
}

std::expected<void, CoreError> CoreHost::start(const nlohmann::json& config,
                                               std::string_view library_path) {
    shutdown();
    std::string load_err;
    if (!lib_.load(library_path, load_err)) {
        return std::unexpected(
            CoreError{.code = "DLL_LOAD_FAILED", .message = std::move(load_err)});
    }
    std::string init_err;
    const std::string cfg_str = config.dump();
    const int rc = lib_.init(cfg_str.c_str(), init_err);
    if (rc != 0) {
        lib_.unload();
        return std::unexpected(
            CoreError{.code = "INIT_FAILED",
                      .message = init_err.empty() ? "cb_init failed" : std::move(init_err)});
    }
    running_.store(true);
    pump_thread_ = std::jthread([this](const std::stop_token& stop) { pump_loop(stop); });
    return {};
}

void CoreHost::shutdown() noexcept {
    const bool was_running = running_.exchange(false);
    if (pump_thread_.joinable()) {
        pump_thread_.request_stop();
    }
    if (was_running) {
        lib_.shutdown();
    }
    if (pump_thread_.joinable()) {
        pump_thread_.join();
    }
    lib_.unload();
}

void CoreHost::pump_loop(const std::stop_token& stop) {
    while (!stop.stop_requested() && running_.load()) {
        CoreOwnedString raw = lib_.next_event(250);
        if (!raw.valid() || raw.view().empty()) {
            continue;
        }
        auto parsed = nlohmann::json::parse(raw.view(), nullptr, false);
        if (parsed.is_discarded() || !parsed.is_object()) {
            continue;
        }
        EventCallback cb_copy;
        {
            std::scoped_lock lk(cb_mu_);
            cb_copy = event_cb_;
        }
        if (cb_copy) {
            cb_copy(parsed);
        }
    }
}

std::expected<nlohmann::json, CoreError> CoreHost::call(std::string_view method,
                                                        const nlohmann::json& params) {
    std::scoped_lock lk(call_mu_);
    if (!running_.load() || !lib_.is_loaded()) {
        return std::unexpected(
            CoreError{.code = "NOT_INITIALIZED", .message = "core is not running"});
    }
    const std::string method_str(method);
    const std::string params_str = params.is_null() ? "{}" : params.dump();
    CoreOwnedString reply = lib_.call(method_str.c_str(), params_str.c_str());
    if (!reply.valid()) {
        return std::unexpected(CoreError{.code = "INTERNAL", .message = "null reply from core"});
    }
    auto doc = nlohmann::json::parse(reply.view(), nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return std::unexpected(
            CoreError{.code = "INTERNAL", .message = "malformed JSON reply from core"});
    }
    if (doc.value("ok", false)) {
        if (doc.contains("result")) {
            return doc.at("result");
        }
        return nlohmann::json::object();
    }
    CoreError err;
    err.code = "INTERNAL";
    if (doc.contains("error") && doc.at("error").is_object()) {
        const auto& e = doc.at("error");
        err.code = e.value("code", std::string("INTERNAL"));
        err.message = e.value("message", std::string{});
        err.retryable = e.value("retryable", false);
        if (e.contains("details") && e.at("details").is_object()) {
            err.details = e.at("details");
            if (err.details.contains("retry_after_s") &&
                err.details.at("retry_after_s").is_number_integer()) {
                err.retry_after_s = err.details.at("retry_after_s").get<int>();
            }
        }
    }
    return std::unexpected(std::move(err));
}

} // namespace moonpassword::core
