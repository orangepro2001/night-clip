#pragma once

#include <chrono>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "moonpassword/core/core_events.hpp"
#include "moonpassword/logic/models.hpp"

namespace moonpassword::logic {

namespace ssh_text {
[[nodiscard]] std::string algo(std::string_view algo, int bits);
[[nodiscard]] std::string short_fingerprint(std::string_view fp);
[[nodiscard]] std::string problem(std::string_view prob, std::string_view reason);
} // namespace ssh_text

namespace ssh_hosts {
inline constexpr int kMaxHosts = 32;
inline constexpr std::string_view kExactPrefix = "known_hosts:";

[[nodiscard]] std::vector<std::string> parse(std::string_view text);
[[nodiscard]] bool valid(std::string_view pattern);
[[nodiscard]] std::optional<std::string> first_invalid(const std::vector<std::string>& patterns);
[[nodiscard]] std::vector<std::string> suggestions(const std::vector<core::SshUse>& recent,
                                                   std::string_view fingerprint);
[[nodiscard]] std::string display(std::string_view pattern);
} // namespace ssh_hosts

class SshNotifier {
  public:
    using Clock = std::chrono::steady_clock;

    void set_mode(std::string mode) { mode_ = std::move(mode); }
    [[nodiscard]] const std::string& mode() const noexcept { return mode_; }

    [[nodiscard]] std::optional<std::pair<std::string, std::string>>
    on_use(const core::SshUse& u, Clock::time_point now = Clock::now());
    [[nodiscard]] std::optional<std::pair<std::string, std::string>>
    on_keys_needed(const std::vector<core::SshProc>& client, Clock::time_point now = Clock::now());

  private:
    std::string mode_{"first"};
    std::unordered_map<std::string, Clock::time_point> last_use_;
    Clock::time_point last_refusal_{};
    Clock::time_point last_needed_{};
};

struct RecycleDecision {
    bool allowed{false};
    std::vector<std::string> blockers;
};

namespace ssh_migration {
[[nodiscard]] bool can_import(const SshScanItem& item) noexcept;
[[nodiscard]] bool select_by_default(const SshScanItem& item) noexcept;
[[nodiscard]] RecycleDecision can_recycle(const SshScanItem& item,
                                          std::string_view imported_fingerprint,
                                          std::string_view pub_state,
                                          const std::set<std::string>& agent_fingerprints);
[[nodiscard]] std::vector<std::string> notes(const SshScanItem& item);
} // namespace ssh_migration

struct SshEnvFacts {
    bool git_found{false};
    std::optional<std::string> git_ssh_command;
    bool windows_ssh_found{true};
    std::string windows_ssh_version;
    std::string agent_service{"unknown"};
    std::optional<std::string> ssh_auth_sock_process;
    std::optional<std::string> ssh_auth_sock_user;
};

struct SshEnvIssue {
    std::string id;
    bool is_warning{false};
    std::string title;
    std::string text;
    std::string fix;
};

namespace ssh_env {
inline constexpr std::string_view kWindowsSshCommand = "C:/Windows/System32/OpenSSH/ssh.exe";
inline constexpr std::string_view kFixGitSsh = "git_ssh";

[[nodiscard]] bool is_windows_ssh(std::string_view command);
[[nodiscard]] std::vector<SshEnvIssue> check(const SshEnvFacts& facts, const SshStatus& status);
} // namespace ssh_env

} // namespace moonpassword::logic
