#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "moonpassword/core/core_api.hpp"
#include "moonpassword/core/core_client.hpp"
#include "moonpassword/core/core_events.hpp"
#include "moonpassword/core/ssh_api.hpp"
#include "moonpassword/core/vault_api.hpp"
#include "moonpassword/logic/key_store.hpp"

namespace {

struct TempDir {
    std::filesystem::path path;

    explicit TempDir(const char* prefix) {
        auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::temp_directory_path() /
               (std::string(prefix) + "_" + std::to_string(stamp));
        std::filesystem::create_directories(path);
    }

    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

std::filesystem::path find_core_dll() {
#ifdef MP_TEST_CORE_DLL_PATH
    std::filesystem::path configured(MP_TEST_CORE_DLL_PATH);
    if (std::filesystem::exists(configured)) {
        return configured;
    }
#endif
    std::filesystem::path local = "moonpassword_core.dll";
    if (std::filesystem::exists(local)) {
        return local;
    }
    std::filesystem::path repo_dist = "../core/dist/windows-amd64/moonpassword_core.dll";
    if (std::filesystem::exists(repo_dist)) {
        return repo_dist;
    }
    return {};
}

} // namespace

TEST_CASE("Real moonpassword_core.dll lifecycle and vault workflow", "[interop]") {
    const auto dll_path = find_core_dll();
    REQUIRE_FALSE(dll_path.empty());
    REQUIRE(std::filesystem::exists(dll_path));

    TempDir tmp("mp_core_interop");
    const std::string key_b64 =
        moonpassword::logic::base64_encode(std::vector<std::uint8_t>(32, 0x5A));

    moonpassword::core::CoreHost host;
    std::atomic<bool> saw_started{false};
    host.set_event_callback([&](const nlohmann::json& ev) {
        auto parsed = moonpassword::core::parse_core_event(ev);
        if (std::holds_alternative<moonpassword::core::CoreStartedEvent>(parsed.payload)) {
            saw_started.store(true);
        }
    });

    nlohmann::json cfg = {
        {"data_dir", tmp.path.string()},
        {"db_key_b64", key_b64},
        {"device_name", "cpp23-test-host"},
        {"platform", "windows"},
        {"app_version_code", 0},
        {"app_version_name", "0.0.0-test"},
        {"update_url", ""},
    };

    auto started = host.start(cfg, dll_path.string());
    if (!started) {
        FAIL(started.error().message);
    }
    REQUIRE(host.is_running());

    for (int i = 0; i < 40 && !saw_started.load(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    REQUIRE(saw_started.load());

    moonpassword::core::CoreApi core_api(host);
    moonpassword::core::VaultApi vault(host);
    moonpassword::core::SshApi ssh(host);

    auto cats = vault.categories();
    REQUIRE(cats.has_value());
    REQUIRE(cats->size() == 12);

    auto status0 = vault.status();
    REQUIRE(status0.has_value());
    REQUIRE_FALSE(status0->exists);

    moonpassword::logic::VaultCreds creds;
    creds.password = "Correct-Horse-Battery-Staple-2026!";
    auto created = vault.create(creds, "standard");
    REQUIRE(created.has_value());

    moonpassword::core::EntryDraft draft;
    draft.kind = "login";
    draft.title = "GitHub Enterprise";
    draft.username = "alice@example.com";
    draft.password = "Initial-Secret-123!@#";
    draft.url = "https://github.com/login";
    draft.notes = "Primary dev login";
    draft.tags_text = "dev, work";

    auto added_id = vault.add(draft);
    REQUIRE(added_id.has_value());
    REQUIRE_FALSE(added_id->empty());

    REQUIRE(vault.set_favorite(*added_id, true).has_value());

    auto overview = vault.overview();
    REQUIRE(overview.has_value());
    REQUIRE(overview->total == 1);
    REQUIRE(overview->favorites == 1);
    REQUIRE(overview->count_for_kind("login") == 1);

    auto listed = vault.list({});
    REQUIRE(listed.has_value());
    REQUIRE(listed->size() == 1);
    REQUIRE(listed->front().favorite);
    REQUIRE(listed->front().title == "GitHub Enterprise");

    auto detail = vault.get(*added_id);
    REQUIRE(detail.has_value());
    REQUIRE(detail->summary.title == "GitHub Enterprise");
    REQUIRE(detail->notes == "Primary dev login");

    auto revealed = vault.reveal(*added_id, "password");
    REQUIRE(revealed.has_value());
    REQUIRE(*revealed == "Initial-Secret-123!@#");

    auto copied = vault.copy(*added_id, "password");
    REQUIRE(copied.has_value());
    REQUIRE(copied->value == "Initial-Secret-123!@#");

    draft.password = "Rotated-Secret-456!@#";
    REQUIRE(vault.update(*added_id, draft).has_value());

    auto pw_hist = vault.password_history(*added_id);
    REQUIRE(pw_hist.has_value());
    REQUIRE(pw_hist->size() >= 1);
    REQUIRE(pw_hist->front().password == "Initial-Secret-123!@#");

    auto health = vault.health();
    REQUIRE(health.has_value());
    REQUIRE(health->total == 1);
    REQUIRE(health->score >= 0);
    REQUIRE(health->score <= 100);

    auto backup_res = vault.backup_now();
    REQUIRE(backup_res.has_value());
    auto backups = vault.backup_list();
    REQUIRE(backups.has_value());
    REQUIRE(backups->size() >= 1);

    auto ssh_status = ssh.status();
    REQUIRE(ssh_status.has_value());

    auto upd_status = core_api.update_status();
    REQUIRE(upd_status.has_value());

    REQUIRE(vault.lock("user").has_value());
    auto status_locked = vault.status();
    REQUIRE(status_locked.has_value());
    REQUIRE(status_locked->exists);
    REQUIRE_FALSE(status_locked->unlocked);

    host.shutdown();
    REQUIRE_FALSE(host.is_running());
}
