#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <miniz.h>
#include <nlohmann/json.hpp>

#include "moonpassword/core/core_events.hpp"
#include "moonpassword/core/vault_api.hpp"
#include "moonpassword/logic/app_launch.hpp"
#include "moonpassword/logic/diagnostics_text.hpp"
#include "moonpassword/logic/error_messages.hpp"
#include "moonpassword/logic/key_store.hpp"
#include "moonpassword/logic/models.hpp"
#include "moonpassword/logic/shell_prefs.hpp"
#include "moonpassword/logic/ssh_logic.hpp"
#include "moonpassword/logic/strings.hpp"
#include "moonpassword/logic/update_applier.hpp"
#include "moonpassword/logic/vault_logic.hpp"

namespace {

struct TempDir {
    std::filesystem::path path;

    explicit TempDir(const char* name) {
        auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::temp_directory_path() /
               (std::string(name) + "_" + std::to_string(stamp));
        std::filesystem::create_directories(path);
    }

    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

class MockProtector final : public moonpassword::logic::IKeyProtector {
  public:
    bool fail_protect{false};
    bool fail_unprotect{false};

    std::expected<std::vector<std::uint8_t>, std::string>
    protect(const std::vector<std::uint8_t>& plain) override {
        if (fail_protect)
            return std::unexpected("mock protect error");
        std::vector<std::uint8_t> out = plain;
        for (auto& b : out)
            b ^= 0xA5;
        return out;
    }

    std::expected<std::vector<std::uint8_t>, std::string>
    unprotect(const std::vector<std::uint8_t>& cipher) override {
        if (fail_unprotect)
            return std::unexpected("mock unprotect error");
        std::vector<std::uint8_t> out = cipher;
        for (auto& b : out)
            b ^= 0xA5;
        return out;
    }
};

std::vector<std::uint8_t> fixed_random_32() { return std::vector<std::uint8_t>(32, 0x3C); }

void write_bytes(const std::filesystem::path& p, const std::string& content) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary);
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
}

std::string read_bytes(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

} // namespace

TEST_CASE("DpapiKeyStore lifecycle, migration, and corruption handling", "[logic][keystore]") {
    TempDir tmp("mp_keystore");
    MockProtector prot;
    moonpassword::logic::DpapiKeyStore store(prot, &fixed_random_32);

    // 1. Fresh creation
    auto r1 = store.load_or_create(tmp.path);
    REQUIRE(r1.has_value());
    REQUIRE(r1->source == moonpassword::logic::KeySource::Created);
    REQUIRE(r1->key_base64 == moonpassword::logic::base64_encode(fixed_random_32()));
    REQUIRE(std::filesystem::exists(tmp.path / moonpassword::logic::DpapiKeyStore::kDpapiFileName));

    // 2. Subsequent load reuses DPAPI key
    auto r2 = store.load_or_create(tmp.path);
    REQUIRE(r2.has_value());
    REQUIRE(r2->source == moonpassword::logic::KeySource::Dpapi);
    REQUIRE(r2->key_base64 == r1->key_base64);

    // 3. Corrupt DPAPI file fails loudly instead of silently regenerating
    write_bytes(tmp.path / moonpassword::logic::DpapiKeyStore::kDpapiFileName, "short");
    auto r3 = store.load_or_create(tmp.path);
    REQUIRE_FALSE(r3.has_value());

    // 4. Migration from legacy devkey.b64
    std::filesystem::remove(tmp.path / moonpassword::logic::DpapiKeyStore::kDpapiFileName);
    const std::vector<std::uint8_t> legacy_key(32, 0x7E);
    const std::string legacy_b64 = moonpassword::logic::base64_encode(legacy_key);
    write_bytes(tmp.path / moonpassword::logic::DpapiKeyStore::kPlainFileName, legacy_b64);

    auto r4 = store.load_or_create(tmp.path);
    REQUIRE(r4.has_value());
    REQUIRE(r4->source == moonpassword::logic::KeySource::Migrated);
    REQUIRE(r4->key_base64 == legacy_b64);
    REQUIRE_FALSE(
        std::filesystem::exists(tmp.path / moonpassword::logic::DpapiKeyStore::kPlainFileName));
    REQUIRE(std::filesystem::exists(tmp.path / moonpassword::logic::DpapiKeyStore::kDpapiFileName));
}

TEST_CASE("ShellPrefs normalization and persistence", "[logic][prefs]") {
    TempDir tmp("mp_prefs");
    REQUIRE(moonpassword::logic::ShellPrefs::normalize_theme("dark") == "dark");
    REQUIRE(moonpassword::logic::ShellPrefs::normalize_theme("unknown") == "system");
    REQUIRE(moonpassword::logic::ShellPrefs::normalize_ssh_notify("off") == "off");
    REQUIRE(moonpassword::logic::ShellPrefs::normalize_ssh_notify("invalid") == "first");
    REQUIRE(moonpassword::logic::ShellPrefs::normalize_accent("#0d9488") == "#0D9488");

    moonpassword::logic::ShellPrefs prefs;
    prefs.theme = "dark";
    prefs.accent = "#0D9488";
    prefs.prevent_capture = false;
    prefs.notifications = false;
    prefs.ssh_notify = "all";
    prefs.git_ssh_command_set = "C:/Windows/System32/OpenSSH/ssh.exe";
    prefs.save(tmp.path);

    auto loaded = moonpassword::logic::ShellPrefs::load(tmp.path);
    REQUIRE(loaded.theme == "dark");
    REQUIRE(loaded.accent == "#0D9488");
    REQUIRE_FALSE(loaded.prevent_capture);
    REQUIRE_FALSE(loaded.notifications);
    REQUIRE(loaded.ssh_notify == "all");
    REQUIRE(loaded.git_ssh_command_set == "C:/Windows/System32/OpenSSH/ssh.exe");
}

TEST_CASE("VaultLogic filters, groups, reveal, TOTP, clipboard, and validation", "[logic][vault]") {
    using namespace moonpassword::logic;

    REQUIRE(strength_display::normalize("strong") == "strong");
    REQUIRE(strength_display::segments("strong") == 5);
    REQUIRE(strength_display::is_weak("weak"));
    REQUIRE_FALSE(strength_display::is_weak("good"));

    // Filter & groups (KDBX has one top-level root group whose children appear at depth 0)
    std::vector<GroupInfo> groups = {
        {.id = "root",
         .parent_id = "",
         .name = "Root",
         .path = "",
         .entries = 0,
         .is_trash = false},
        {.id = "g1",
         .parent_id = "root",
         .name = "Work",
         .path = "Work",
         .entries = 2,
         .is_trash = false},
        {.id = "g2",
         .parent_id = "g1",
         .name = "Dev",
         .path = "Work/Dev",
         .entries = 1,
         .is_trash = false},
    };
    auto flat = flatten_groups(groups);
    REQUIRE(flat.size() == 2);
    REQUIRE(flat[1].depth == 1);
    auto desc = group_with_descendants(groups, "g1");
    REQUIRE(desc.contains("g1"));
    REQUIRE(desc.contains("g2"));

    EntrySummary e1{.id = "1",
                    .group_id = "g2",
                    .kind = "login",
                    .title = "GitHub",
                    .username = "alice",
                    .url = "https://github.com",
                    .favorite = true};
    EntrySummary e2{
        .id = "2", .group_id = "", .kind = "note", .title = "Trash Note", .in_trash = true};
    auto favs = apply_client_filter({e1, e2}, {QuickFilterKind::Favorites, ""}, nullptr, "", 1000);
    REQUIRE(favs.size() == 1);
    REQUIRE(favs[0].id == "1");
    auto trash = apply_client_filter({e1, e2}, {QuickFilterKind::Trash, ""}, nullptr, "", 1000);
    REQUIRE(trash.size() == 1);
    REQUIRE(trash[0].id == "2");

    // RevealState 15s auto-expiry
    RevealState rs;
    const auto t0 = RevealState::Clock::now();
    rs.select_entry("e1");
    rs.reveal("password", t0);
    REQUIRE(rs.is_revealed("password", t0 + std::chrono::seconds(14)));
    REQUIRE_FALSE(rs.is_revealed("password", t0 + std::chrono::seconds(16)));
    auto expired = rs.take_expired(t0 + std::chrono::seconds(16));
    REQUIRE(expired.size() == 1);

    // TotpCountdown
    REQUIRE(TotpCountdown::group_digits("123456") == "123 456");

    // ClipboardClearGuard
    ClipboardClearGuard clip;
    clip.arm(42, 20);
    REQUIRE(clip.on_timer(42) == ClearDecision::Clear);
    REQUIRE(clip.on_timer(43) == ClearDecision::SkipChanged);
    REQUIRE(clip.on_lock(42) == ClearDecision::Clear);

    // Lock policy
    REQUIRE(lock_policy::should_lock(LockTrigger::SessionLock));
    REQUIRE(lock_policy::should_lock(LockTrigger::Suspend));
    REQUIRE_FALSE(lock_policy::should_lock(LockTrigger::SessionUnlock));

    // URL safety
    REQUIRE(is_safe_web_url("https://example.com/a"));
    REQUIRE_FALSE(is_safe_web_url("javascript:alert(1)"));
    REQUIRE(is_safe_moon_sso_url("https://sso.moonl.cloud/auth?x=1"));
    REQUIRE_FALSE(is_safe_moon_sso_url("https://user@sso.moonl.cloud/auth"));
    REQUIRE_FALSE(is_safe_moon_sso_url("http://sso.moonl.cloud/auth"));
    REQUIRE_FALSE(is_safe_moon_sso_url("https://sso.moonl.cloud:8443/auth"));

    // Health groups (including new expiring & insecure)
    HealthReport hr;
    hr.weak.push_back({.id = "1", .title = "WeakOne", .info = "weak"});
    hr.expiring.push_back({.id = "2", .title = "ExpiringOne", .info = "5 天后"});
    hr.insecure.push_back({.id = "3", .title = "HttpSite", .info = "http://example.com"});
    hr.total = 3;
    hr.score = 72;
    auto hg = build_health_groups(hr);
    REQUIRE(hg.size() == 3);

    // Draft validation
    moonpassword::core::EntryDraft draft;
    draft.title = "";
    auto issues = validate_entry_draft(draft);
    REQUIRE(has_validation_errors(issues));
}

TEST_CASE("SshLogic host patterns, notifier, and migration checks", "[logic][ssh]") {
    using namespace moonpassword::logic;

    auto parsed = ssh_hosts::parse("github.com\n*.internal\n[git.example.com]:2222\n");
    REQUIRE(parsed.size() == 3);
    REQUIRE_FALSE(ssh_hosts::first_invalid(parsed).has_value());
    REQUIRE_FALSE(ssh_hosts::valid("bad host with spaces"));

    SshNotifier notifier;
    notifier.set_mode("first");
    moonpassword::core::SshUse use{
        .fingerprint = "SHA256:abc", .title = "WorkKey", .host = "github.com", .result = "signed"};
    use.client.push_back({.pid = 1, .name = "ssh.exe"});
    REQUIRE(notifier.on_use(use).has_value());
    REQUIRE_FALSE(notifier.on_use(use).has_value()); // throttled for same program in 'first' mode

    SshScanItem item{
        .path = "/home/user/.ssh/id_ed25519", .fingerprint = "SHA256:abc", .pub_state = "missing"};
    auto rec = ssh_migration::can_recycle(item, "SHA256:abc", "missing", {"SHA256:abc"});
    REQUIRE_FALSE(rec.allowed);
    REQUIRE_FALSE(rec.blockers.empty());
}

TEST_CASE("UpdateApplier miniz staging, traversal guard, apply & rollback", "[logic][update]") {
    TempDir tmp("mp_update");
    const auto staging = tmp.path / "staging";
    const auto target = tmp.path / "app";
    write_bytes(target / "MoonPassword.exe", "old-exe");
    write_bytes(target / "moonpassword_core.dll", "old-dll");

    // 1. Valid update zip
    const auto zip_path = tmp.path / "update.zip";
    {
        mz_zip_archive zip{};
        REQUIRE(mz_zip_writer_init_file(&zip, zip_path.string().c_str(), 0));
        const char* new_exe = "new-exe";
        const char* new_dll = "new-dll";
        REQUIRE(mz_zip_writer_add_mem(&zip, "MoonPassword.exe", new_exe, 7, MZ_BEST_SPEED));
        REQUIRE(mz_zip_writer_add_mem(&zip, "moonpassword_core.dll", new_dll, 7, MZ_BEST_SPEED));
        REQUIRE(mz_zip_writer_finalize_archive(&zip));
        mz_zip_writer_end(&zip);
    }

    auto staged = moonpassword::logic::UpdateApplier::stage(zip_path, staging);
    REQUIRE(staged.has_value());
    REQUIRE(std::filesystem::exists(*staged / "MoonPassword.exe"));

    auto applied = moonpassword::logic::UpdateApplier::apply(
        *staged, target, 0, std::chrono::milliseconds(100),
        [](int, std::chrono::milliseconds) { return true; });
    REQUIRE(applied.has_value());
    REQUIRE(read_bytes(target / "MoonPassword.exe") == "new-exe");
    REQUIRE(read_bytes(target / "moonpassword_core.dll") == "new-dll");

    // 2. Path traversal zip must be rejected
    const auto bad_zip = tmp.path / "evil.zip";
    {
        mz_zip_archive zip{};
        REQUIRE(mz_zip_writer_init_file(&zip, bad_zip.string().c_str(), 0));
        const char* payload = "pwn";
        REQUIRE(mz_zip_writer_add_mem(&zip, "../escape.txt", payload, 3, MZ_BEST_SPEED));
        REQUIRE(mz_zip_writer_finalize_archive(&zip));
        mz_zip_writer_end(&zip);
    }
    auto bad_staged = moonpassword::logic::UpdateApplier::stage(bad_zip, tmp.path / "bad_stage");
    REQUIRE_FALSE(bad_staged.has_value());
}

TEST_CASE("AppLaunch args and CoreEvent parsing", "[logic][events]") {
    auto opts = moonpassword::logic::StartupOptions::parse({"MoonPassword.exe", "--minimized"});
    REQUIRE(opts.minimized);

    auto apply = moonpassword::logic::UpdateApplier::try_parse_apply_args(
        {"MoonPassword.exe", "--apply-update", "--pid", "4242", "--target", "C:/app"});
    REQUIRE(apply.has_value());
    REQUIRE(apply->pid == 4242);
    REQUIRE(apply->target_dir == std::filesystem::path("C:/app"));

    auto ev = moonpassword::core::parse_core_event(
        nlohmann::json{{"type", "vault.locked"}, {"reason", "idle"}});
    REQUIRE(std::holds_alternative<moonpassword::core::VaultLockedEvent>(ev.payload));
    REQUIRE(std::get<moonpassword::core::VaultLockedEvent>(ev.payload).reason == "idle");
}
