#pragma once

#include <atomic>
#include <expected>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

#include <nlohmann/json.hpp>

#include "moonpassword/core/core_abi.hpp"

namespace moonpassword::core {

struct CoreError {
    std::string code;
    std::string message;
    bool retryable{false};
    int retry_after_s{0};
    nlohmann::json details{nlohmann::json::object()};
};

class ICoreCaller {
  public:
    virtual ~ICoreCaller() = default;

    [[nodiscard]] virtual std::expected<nlohmann::json, CoreError>
    call(std::string_view method, const nlohmann::json& params = nlohmann::json::object()) = 0;
};

/// Owns the loaded Go core lifecycle and background event pump thread.
class CoreHost final : public ICoreCaller {
  public:
    using EventCallback = std::function<void(const nlohmann::json&)>;

    CoreHost() = default;
    ~CoreHost() override;

    CoreHost(const CoreHost&) = delete;
    CoreHost& operator=(const CoreHost&) = delete;

    void set_event_callback(EventCallback cb);

    /// Loads moonpassword_core.dll and calls cb_init. Starts the event pump thread on success.
    [[nodiscard]] std::expected<void, CoreError> start(const nlohmann::json& config,
                                                       std::string_view library_path = {});

    void shutdown() noexcept;
    [[nodiscard]] bool is_running() const noexcept { return running_.load(); }

    [[nodiscard]] std::expected<nlohmann::json, CoreError>
    call(std::string_view method, const nlohmann::json& params = nlohmann::json::object()) override;

  private:
    void pump_loop(const std::stop_token& stop);

    CoreLibrary lib_;
    std::mutex call_mu_;
    std::mutex cb_mu_;
    EventCallback event_cb_;
    std::jthread pump_thread_;
    std::atomic<bool> running_{false};
};

} // namespace moonpassword::core
