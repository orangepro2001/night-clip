#pragma once

#include <chrono>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "moonpassword/logic/key_store.hpp"
#include "moonpassword/logic/ssh_logic.hpp"
#include "moonpassword/logic/vault_logic.hpp"

namespace moonpassword::platform {

class ISecureClipboard {
  public:
    virtual ~ISecureClipboard() = default;
    [[nodiscard]] virtual std::uint32_t sequence_number() const noexcept = 0;
    [[nodiscard]] virtual bool write_text(std::string_view utf8_text, bool sensitive) = 0;
    [[nodiscard]] virtual bool clear() = 0;
};

class ISingleInstance {
  public:
    virtual ~ISingleInstance() = default;
    virtual void set_activation_callback(std::function<void()> cb) = 0;
    [[nodiscard]] virtual bool try_acquire(std::string_view suffix) = 0;
    virtual void release() noexcept = 0;
};

class ISessionWatcher {
  public:
    virtual ~ISessionWatcher() = default;
    virtual void start(std::function<void(logic::LockTrigger)> on_trigger) = 0;
    virtual void stop() noexcept = 0;
};

class IAutoStart {
  public:
    virtual ~IAutoStart() = default;
    [[nodiscard]] virtual bool is_enabled(const std::filesystem::path& exe_path) const = 0;
    [[nodiscard]] virtual bool set_enabled(const std::filesystem::path& exe_path, bool enabled) = 0;
};

class IDisplayPrivacy {
  public:
    virtual ~IDisplayPrivacy() = default;
    [[nodiscard]] virtual bool set_exclude_from_capture(void* native_window_handle,
                                                        bool exclude) = 0;
};

class ISshEnvProbe {
  public:
    virtual ~ISshEnvProbe() = default;
    [[nodiscard]] virtual logic::SshEnvFacts probe() const = 0;
    [[nodiscard]] virtual std::pair<int, std::string>
    run_git(const std::vector<std::string>& args) const = 0;
    [[nodiscard]] virtual bool disable_windows_ssh_agent_service() const = 0;
};

class IRecycleBin {
  public:
    virtual ~IRecycleBin() = default;
    [[nodiscard]] virtual bool move_to_trash(const std::filesystem::path& path) const = 0;
};

class ISystemServices {
  public:
    virtual ~ISystemServices() = default;
    [[nodiscard]] virtual std::filesystem::path current_executable_path() const = 0;
    [[nodiscard]] virtual std::string device_name() const = 0;
    [[nodiscard]] virtual std::filesystem::path user_ssh_dir() const = 0;
    [[nodiscard]] virtual bool open_url(std::string_view url) const = 0;
    [[nodiscard]] virtual bool open_folder(const std::filesystem::path& dir) const = 0;
    [[nodiscard]] virtual bool launch_process(const std::filesystem::path& exe,
                                              const std::vector<std::string>& args,
                                              const std::filesystem::path& working_dir) const = 0;
    [[nodiscard]] virtual bool wait_for_pid(int pid, std::chrono::milliseconds timeout) const = 0;
    virtual void flash_taskbar(void* native_window_handle) const = 0;
    virtual void show_fatal_dialog(std::string_view title, std::string_view text) const = 0;
};

struct PlatformBundle {
    std::unique_ptr<logic::IKeyProtector> key_protector;
    std::unique_ptr<ISecureClipboard> clipboard;
    std::unique_ptr<ISingleInstance> single_instance;
    std::unique_ptr<ISessionWatcher> session_watcher;
    std::unique_ptr<IAutoStart> auto_start;
    std::unique_ptr<IDisplayPrivacy> display_privacy;
    std::unique_ptr<ISshEnvProbe> ssh_probe;
    std::unique_ptr<IRecycleBin> recycle_bin;
    std::unique_ptr<ISystemServices> system;
};

[[nodiscard]] PlatformBundle create_platform_bundle();

} // namespace moonpassword::platform
