#pragma once

#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "moonpassword/core/core_client.hpp"
#include "moonpassword/logic/models.hpp"

namespace moonpassword::core {

struct GeneratorOptions {
    bool passphrase{false};
    int length{20};
    bool lower{true};
    bool upper{true};
    bool digits{true};
    bool symbols{true};
    bool exclude_ambiguous{false};
    int words{6};
    std::string separator{"-"};
    bool capitalize{true};
    bool number{false};

    [[nodiscard]] GeneratorOptions clamped() const;
    [[nodiscard]] nlohmann::json to_params() const;
};

struct DraftField {
    std::string name;
    std::string value;
    bool is_protected{false};
};

struct EntryDraft {
    std::string id;
    std::string group_id;
    std::string kind{"login"};
    std::string title;
    std::string username;
    std::string password;
    std::string url;
    std::string notes;
    std::string totp;
    std::string tags_text;
    std::int64_t expires_at{0};
    std::vector<DraftField> fields;

    [[nodiscard]] std::vector<std::string> tags() const;
    [[nodiscard]] bool same_content_as(const EntryDraft& other) const;
    [[nodiscard]] nlohmann::json to_params(bool include_group) const;
    void wipe() noexcept;
};

class VaultApi {
  public:
    explicit VaultApi(ICoreCaller& caller) noexcept : caller_(caller) {}

    [[nodiscard]] std::expected<logic::VaultStatus, CoreError> status();
    [[nodiscard]] std::expected<std::vector<logic::CategorySpec>, CoreError> categories();
    [[nodiscard]] std::expected<logic::VaultOverview, CoreError> overview();
    [[nodiscard]] std::expected<int, CoreError> create(const logic::VaultCreds& creds,
                                                       std::string_view kdf = "standard");
    [[nodiscard]] std::expected<int, CoreError> unlock(const logic::VaultCreds& creds);
    [[nodiscard]] std::expected<void, CoreError> lock(std::string_view reason = "user");
    [[nodiscard]] std::expected<void, CoreError> verify_master(const logic::VaultCreds& creds);
    [[nodiscard]] std::expected<int, CoreError> change_master(const logic::VaultCreds& current,
                                                              const logic::VaultCreds& next,
                                                              std::string_view kdf = {},
                                                              bool purge_backups = false);
    [[nodiscard]] std::expected<void, CoreError> touch();

    [[nodiscard]] std::expected<std::vector<logic::EntrySummary>, CoreError>
    list(const logic::VaultQuery& query = {});
    [[nodiscard]] std::expected<logic::EntryDetail, CoreError> get(std::string_view id);
    [[nodiscard]] std::expected<std::string, CoreError> reveal(std::string_view id,
                                                               std::string_view field);
    [[nodiscard]] std::expected<logic::CopyResult, CoreError> copy(std::string_view id,
                                                                   std::string_view field);
    [[nodiscard]] std::expected<logic::TotpCode, CoreError> totp(std::string_view id);

    [[nodiscard]] std::expected<std::string, CoreError> add(const EntryDraft& draft);
    [[nodiscard]] std::expected<void, CoreError> update(std::string_view id,
                                                        const EntryDraft& draft);
    [[nodiscard]] std::expected<void, CoreError> set_favorite(std::string_view id, bool favorite);
    [[nodiscard]] std::expected<std::vector<logic::PasswordChange>, CoreError>
    password_history(std::string_view id);
    [[nodiscard]] std::expected<bool, CoreError> remove(std::string_view id);
    [[nodiscard]] std::expected<void, CoreError> restore_entry(std::string_view id);
    [[nodiscard]] std::expected<int, CoreError> empty_trash();
    [[nodiscard]] std::expected<void, CoreError> move(std::string_view id,
                                                      std::string_view group_id);

    [[nodiscard]] std::expected<std::vector<logic::VersionInfo>, CoreError>
    history(std::string_view id);
    [[nodiscard]] std::expected<void, CoreError> history_restore(std::string_view id, int index);

    [[nodiscard]] std::expected<std::vector<logic::GroupInfo>, CoreError> groups();
    [[nodiscard]] std::expected<std::string, CoreError> group_add(std::string_view parent_id,
                                                                  std::string_view name);
    [[nodiscard]] std::expected<void, CoreError> group_rename(std::string_view id,
                                                              std::string_view name);
    [[nodiscard]] std::expected<void, CoreError> group_delete(std::string_view id);

    [[nodiscard]] std::expected<void, CoreError>
    attach_add(std::string_view id, std::string_view name, std::string_view path);
    [[nodiscard]] std::expected<std::int64_t, CoreError>
    attach_save(std::string_view id, std::string_view name, std::string_view path);
    [[nodiscard]] std::expected<void, CoreError> attach_remove(std::string_view id,
                                                               std::string_view name);

    [[nodiscard]] std::expected<logic::GeneratedSecret, CoreError>
    generate(const GeneratorOptions& options);
    [[nodiscard]] std::expected<logic::PasswordStrength, CoreError>
    strength(std::string_view password);
    [[nodiscard]] std::expected<logic::HealthReport, CoreError> health();

    [[nodiscard]] std::expected<std::vector<logic::BackupInfo>, CoreError> backup_list();
    [[nodiscard]] std::expected<logic::BackupInfo, CoreError> backup_now();
    [[nodiscard]] std::expected<logic::BackupCheck, CoreError>
    backup_verify(std::string_view name, const logic::VaultCreds& creds);
    [[nodiscard]] std::expected<logic::RestorePreview, CoreError>
    restore_preview(std::string_view name, const std::optional<logic::VaultCreds>& creds);
    [[nodiscard]] std::expected<logic::MergeStats, CoreError>
    restore(std::string_view name, std::string_view mode, std::span<const std::string> ids,
            const std::optional<logic::VaultCreds>& creds);

    [[nodiscard]] std::expected<logic::MergeStats, CoreError>
    import_file(std::string_view path, const logic::VaultCreds& creds);
    [[nodiscard]] std::expected<std::pair<int, int>, CoreError> import_csv(std::string_view path);
    [[nodiscard]] std::expected<void, CoreError> export_file(std::string_view path,
                                                             const logic::VaultCreds& master,
                                                             const logic::VaultCreds& file_creds);
    [[nodiscard]] std::expected<void, CoreError> export_csv(std::string_view path,
                                                            const logic::VaultCreds& master);

  private:
    ICoreCaller& caller_;
};

[[nodiscard]] std::expected<EntryDraft, CoreError> load_entry_draft(VaultApi& api,
                                                                    std::string_view id);

} // namespace moonpassword::core
