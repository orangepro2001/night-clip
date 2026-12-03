#include "moonpassword/platform/platform_services.hpp"

#ifndef _WIN32
#include <cstdlib>

namespace moonpassword::platform {

namespace {
class StubProtector final : public logic::IKeyProtector {
  public:
    std::expected<std::vector<std::uint8_t>, std::string>
    protect(const std::vector<std::uint8_t>& plain) override {
        return plain;
    }
    std::expected<std::vector<std::uint8_t>, std::string>
    unprotect(const std::vector<std::uint8_t>& cipher) override {
        return cipher;
    }
};

class StubClipboard final : public ISecureClipboard {
  public:
    std::uint32_t sequence_number() const noexcept override { return 0; }
    bool write_text(std::string_view, bool) override { return false; }
    bool clear() override { return false; }
};

class StubSingleInstance final : public ISingleInstance {
  public:
    void set_activation_callback(std::function<void()>) override {}
    bool try_acquire(std::string_view) override { return true; }
    void release() noexcept override {}
};

class StubSessionWatcher final : public ISessionWatcher {
  public:
    void start(std::function<void(logic::LockTrigger)>) override {}
    void stop() noexcept override {}
};

class StubAutoStart final : public IAutoStart {
  public:
    bool is_enabled(const std::filesystem::path&) const override { return false; }
    bool set_enabled(const std::filesystem::path&, bool) override { return false; }
};

class StubDisplayPrivacy final : public IDisplayPrivacy {
  public:
    bool set_exclude_from_capture(void*, bool) override { return false; }
};

class StubSshEnvProbe final : public ISshEnvProbe {
  public:
    logic::SshEnvFacts probe() const override { return {}; }
    std::pair<int, std::string> run_git(const std::vector<std::string>&) const override {
        return {-1, {}};
    }
    bool disable_windows_ssh_agent_service() const override { return false; }
};

class StubRecycleBin final : public IRecycleBin {
  public:
    bool move_to_trash(const std::filesystem::path&) const override { return false; }
};

class StubSystemServices final : public ISystemServices {
  public:
    std::filesystem::path current_executable_path() const override { return {}; }
    std::string device_name() const override { return "Desktop"; }
    std::filesystem::path user_ssh_dir() const override {
        const char* home = std::getenv("HOME");
        return std::filesystem::path(home ? home : "/tmp") / ".ssh";
    }
    bool open_url(std::string_view) const override { return false; }
    bool open_folder(const std::filesystem::path&) const override { return false; }
    bool launch_process(const std::filesystem::path&, const std::vector<std::string>&,
                        const std::filesystem::path&) const override {
        return false;
    }
    bool wait_for_pid(int, std::chrono::milliseconds) const override { return true; }
    void flash_taskbar(void*) const override {}
    void show_fatal_dialog(std::string_view, std::string_view) const override {}
};
} // namespace

PlatformBundle create_platform_bundle() {
    return PlatformBundle{
        .key_protector = std::make_unique<StubProtector>(),
        .clipboard = std::make_unique<StubClipboard>(),
        .single_instance = std::make_unique<StubSingleInstance>(),
        .session_watcher = std::make_unique<StubSessionWatcher>(),
        .auto_start = std::make_unique<StubAutoStart>(),
        .display_privacy = std::make_unique<StubDisplayPrivacy>(),
        .ssh_probe = std::make_unique<StubSshEnvProbe>(),
        .recycle_bin = std::make_unique<StubRecycleBin>(),
        .system = std::make_unique<StubSystemServices>(),
    };
}

} // namespace moonpassword::platform
#endif
