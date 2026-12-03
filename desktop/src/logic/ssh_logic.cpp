#include "moonpassword/logic/ssh_logic.hpp"

#include <algorithm>
#include <cctype>

#include "moonpassword/logic/key_store.hpp"
#include "moonpassword/logic/strings.hpp"

namespace moonpassword::logic {

namespace {
bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

std::string to_lower_copy(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string trim_copy(std::string_view s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
        --b;
    }
    return std::string(s.substr(a, b - a));
}
} // namespace

std::string ssh_text::algo(std::string_view algo_name, int bits) {
    if (algo_name == "ssh-ed25519")
        return "Ed25519";
    if (algo_name == "ssh-rsa")
        return bits > 0 ? ("RSA " + std::to_string(bits)) : "RSA";
    if (algo_name == "ecdsa-sha2-nistp256")
        return "ECDSA P-256";
    if (algo_name == "ecdsa-sha2-nistp384")
        return "ECDSA P-384";
    if (algo_name == "ecdsa-sha2-nistp521")
        return "ECDSA P-521";
    return std::string(algo_name);
}

std::string ssh_text::short_fingerprint(std::string_view fp) {
    if (fp.size() > 22) {
        return std::string(fp.substr(0, 15)) + "…" + std::string(fp.substr(fp.size() - 6));
    }
    return std::string(fp);
}

std::string ssh_text::problem(std::string_view prob, std::string_view reason) {
    if (prob.empty() || prob == "missing_settings")
        return {};
    if (prob == "needs_passphrase")
        return std::string(strings::kSshProblemPassphrase);
    if (prob == "external_file")
        return std::string(strings::kSshProblemExternal);
    if (prob == "missing_key")
        return std::string(strings::kSshProblemMissing);
    if (prob == "too_large")
        return std::string(strings::kSshProblemTooLarge);
    if (prob == "unsupported")
        return strings::ssh_unsupported(reason);
    return std::string(strings::kSshProblemCorrupt);
}

std::vector<std::string> ssh_hosts::parse(std::string_view text) {
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&]() {
        std::string h = trim_copy(cur);
        cur.clear();
        if (!h.empty() && std::find(out.begin(), out.end(), h) == out.end()) {
            out.push_back(std::move(h));
        }
    };
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\n' || c == '\r' || c == ',' || c == ' ' || c == '\t') {
            flush();
            ++i;
            continue;
        }
        // Fullwidth comma U+FF0C (EF BC 8C) or ideographic comma U+3001 (E3 80 81)
        if (i + 2 < text.size() && ((static_cast<unsigned char>(text[i]) == 0xEF &&
                                     static_cast<unsigned char>(text[i + 1]) == 0xBC &&
                                     static_cast<unsigned char>(text[i + 2]) == 0x8C) ||
                                    (static_cast<unsigned char>(text[i]) == 0xE3 &&
                                     static_cast<unsigned char>(text[i + 1]) == 0x80 &&
                                     static_cast<unsigned char>(text[i + 2]) == 0x81))) {
            flush();
            i += 3;
            continue;
        }
        cur.push_back(text[i]);
        ++i;
    }
    flush();
    return out;
}

bool ssh_hosts::valid(std::string_view pattern) {
    if (pattern.empty() || pattern.size() > 255) {
        return false;
    }
    if (pattern.starts_with("SHA256:")) {
        const auto b64 = pattern.substr(7);
        if (b64.size() != 43) {
            return false;
        }
        auto decoded = base64_decode(std::string(b64) + "=");
        return decoded.has_value() && decoded->size() == 32;
    }
    if (pattern.starts_with(kExactPrefix)) {
        pattern = pattern.substr(kExactPrefix.size());
        if (pattern.empty() || pattern.find('*') != std::string_view::npos ||
            pattern.find('?') != std::string_view::npos) {
            return false;
        }
    }
    for (char c : pattern) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (std::isalnum(uc) || std::string_view(".-_*?:[]").find(c) != std::string_view::npos) {
            continue;
        }
        return false;
    }
    return true;
}

std::optional<std::string> ssh_hosts::first_invalid(const std::vector<std::string>& patterns) {
    for (const auto& p : patterns) {
        if (!valid(p)) {
            return p;
        }
    }
    return std::nullopt;
}

std::vector<std::string> ssh_hosts::suggestions(const std::vector<core::SshUse>& recent,
                                                std::string_view fingerprint) {
    std::vector<std::string> out;
    for (const auto& u : recent) {
        if (u.fingerprint != fingerprint || !u.signed_ok() || u.kind != "userauth") {
            continue;
        }
        const std::string& h = !u.host.empty() ? u.host : u.host_key_fp;
        if (h.empty()) {
            continue;
        }
        const bool exists = std::any_of(out.begin(), out.end(),
                                        [&](const std::string& x) { return iequals(x, h); });
        if (!exists) {
            out.push_back(h);
        }
    }
    return out;
}

std::string ssh_hosts::display(std::string_view pattern) {
    if (pattern.starts_with(kExactPrefix)) {
        return std::string(pattern.substr(kExactPrefix.size()));
    }
    if (pattern.starts_with("SHA256:")) {
        return ssh_text::short_fingerprint(pattern);
    }
    return std::string(pattern);
}

std::optional<std::pair<std::string, std::string>> SshNotifier::on_use(const core::SshUse& u,
                                                                       Clock::time_point now) {
    if (mode_ == "off") {
        return std::nullopt;
    }
    if (!u.signed_ok()) {
        if (last_refusal_ != Clock::time_point{} && now - last_refusal_ < std::chrono::minutes(1)) {
            return std::nullopt;
        }
        last_refusal_ = now;
        return std::pair{std::string(strings::kSshRefusedTitle), strings::ssh_refused_text(u)};
    }
    const std::string key = u.fingerprint + "|" + to_lower_copy(u.program_name());
    auto it = last_use_.find(key);
    const bool seen = (it != last_use_.end()) && (now - it->second < std::chrono::minutes(30));
    last_use_[key] = now;
    if (last_use_.size() > 512) {
        for (auto iter = last_use_.begin(); iter != last_use_.end();) {
            if (now - iter->second >= std::chrono::minutes(30)) {
                iter = last_use_.erase(iter);
            } else {
                ++iter;
            }
        }
    }
    if (mode_ == "first" && seen) {
        return std::nullopt;
    }
    return std::pair{strings::ssh_used_title(u), strings::ssh_used_text(u)};
}

std::optional<std::pair<std::string, std::string>>
SshNotifier::on_keys_needed(const std::vector<core::SshProc>& client, Clock::time_point now) {
    if (mode_ == "off" ||
        (last_needed_ != Clock::time_point{} && now - last_needed_ < std::chrono::minutes(5))) {
        return std::nullopt;
    }
    last_needed_ = now;
    core::SshUse dummy;
    dummy.client = client;
    return std::pair{std::string(strings::kSshKeysNeededTitle),
                     strings::ssh_keys_needed_text(dummy.program_name())};
}

bool ssh_migration::can_import(const SshScanItem& item) noexcept { return item.problem.empty(); }

bool ssh_migration::select_by_default(const SshScanItem& item) noexcept {
    return can_import(item) && !item.in_vault_already();
}

RecycleDecision ssh_migration::can_recycle(const SshScanItem& item,
                                           std::string_view imported_fingerprint,
                                           std::string_view pub_state,
                                           const std::set<std::string>& agent_fingerprints) {
    RecycleDecision d;
    if (imported_fingerprint.empty() ||
        (!item.fingerprint.empty() && item.fingerprint != imported_fingerprint)) {
        d.blockers.emplace_back(strings::kSshBlockFingerprint);
    }
    if (pub_state != "ok" && pub_state != "created" && pub_state != "same") {
        d.blockers.emplace_back(strings::kSshBlockPub);
    }
    if (!imported_fingerprint.empty() &&
        !agent_fingerprints.contains(std::string(imported_fingerprint))) {
        d.blockers.emplace_back(strings::kSshBlockAgent);
    }
    if (!item.referenced_by.empty()) {
        std::vector<std::string> files;
        for (const auto& r : item.referenced_by) {
            const std::string fname = std::filesystem::path(r.file).filename().string();
            if (std::find(files.begin(), files.end(), fname) == files.end()) {
                files.push_back(fname);
            }
        }
        d.blockers.push_back(strings::ssh_block_referenced(files));
    }
    d.allowed = d.blockers.empty();
    return d;
}

std::vector<std::string> ssh_migration::notes(const SshScanItem& item) {
    std::vector<std::string> out;
    if (!item.config_hosts.empty()) {
        out.push_back(strings::ssh_used_by_hosts(item.config_hosts));
    }
    for (const auto& r : item.referenced_by) {
        out.push_back(
            strings::ssh_referenced_by(std::filesystem::path(r.file).filename().string(), r.line));
    }
    if (item.pub_state == "mismatch") {
        out.emplace_back(strings::kSshPubMismatch);
    }
    if (!item.problem.empty()) {
        out.push_back(
            ssh_text::problem(item.problem == "corrupt" ? "corrupt" : "unsupported", item.problem));
    }
    return out;
}

bool ssh_env::is_windows_ssh(std::string_view command) {
    std::string c = trim_copy(command);
    if (c.empty()) {
        return false;
    }
    while (!c.empty() && (c.front() == '"' || c.front() == '\'')) {
        c.erase(c.begin());
    }
    while (!c.empty() && (c.back() == '"' || c.back() == '\'')) {
        c.pop_back();
    }
    for (char& ch : c) {
        if (ch == '\\') {
            ch = '/';
        }
    }
    if (iequals(c, kWindowsSshCommand) || iequals(c, "C:/WINDOWS/System32/OpenSSH/ssh")) {
        return true;
    }
    const std::string suffix = "/System32/OpenSSH/ssh.exe";
    return c.size() >= suffix.size() &&
           iequals(std::string_view(c).substr(c.size() - suffix.size()), suffix);
}

std::vector<SshEnvIssue> ssh_env::check(const SshEnvFacts& f, const SshStatus& status) {
    std::vector<SshEnvIssue> issues;
    if (!f.windows_ssh_found) {
        issues.push_back(SshEnvIssue{
            .id = "no_openssh",
            .is_warning = true,
            .title = std::string(strings::kSshEnvNoOpenSshTitle),
            .text = std::string(strings::kSshEnvNoOpenSshText),
        });
    }
    if (status.state == "conflict") {
        if (f.agent_service == "running") {
            issues.push_back(SshEnvIssue{
                .id = "service",
                .is_warning = true,
                .title = std::string(strings::kSshEnvServiceTitle),
                .text = std::string(strings::kSshEnvServiceText),
            });
        } else {
            issues.push_back(SshEnvIssue{
                .id = "pipe_taken",
                .is_warning = true,
                .title = std::string(strings::kSshEnvPipeTakenTitle),
                .text = strings::ssh_env_pipe_taken_text(status.pipe),
            });
        }
    }
    if (f.git_found) {
        if (!f.git_ssh_command || trim_copy(*f.git_ssh_command).empty()) {
            issues.push_back(SshEnvIssue{
                .id = "git_ssh",
                .is_warning = true,
                .title = std::string(strings::kSshEnvGitTitle),
                .text = std::string(strings::kSshEnvGitText),
                .fix = std::string(kFixGitSsh),
            });
        } else if (!is_windows_ssh(*f.git_ssh_command)) {
            issues.push_back(SshEnvIssue{
                .id = "git_ssh_other",
                .is_warning = false,
                .title = std::string(strings::kSshEnvGitOtherTitle),
                .text = strings::ssh_env_git_other_text(*f.git_ssh_command),
            });
        }
    }
    const std::optional<std::string>& sock =
        f.ssh_auth_sock_process ? f.ssh_auth_sock_process : f.ssh_auth_sock_user;
    if (sock && !trim_copy(*sock).empty() && !iequals(*sock, status.pipe)) {
        issues.push_back(SshEnvIssue{
            .id = "auth_sock",
            .is_warning = true,
            .title = std::string(strings::kSshEnvAuthSockTitle),
            .text = strings::ssh_env_auth_sock_text(*sock),
        });
    }
    return issues;
}

} // namespace moonpassword::logic
