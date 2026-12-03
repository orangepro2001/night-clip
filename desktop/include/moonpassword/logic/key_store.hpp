#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace moonpassword::logic {

class IKeyProtector {
  public:
    virtual ~IKeyProtector() = default;
    [[nodiscard]] virtual std::expected<std::vector<std::uint8_t>, std::string>
    protect(const std::vector<std::uint8_t>& plain) = 0;
    [[nodiscard]] virtual std::expected<std::vector<std::uint8_t>, std::string>
    unprotect(const std::vector<std::uint8_t>& cipher) = 0;
};

enum class KeySource : std::uint8_t { Dpapi, Created, Migrated, PlaintextFallback };

struct KeyLoadResult {
    std::string key_base64;
    KeySource source{KeySource::Created};
    std::optional<std::string> warning;

    void wipe() noexcept;
};

class DpapiKeyStore {
  public:
    static constexpr int kKeyBytes = 32;
    static constexpr const char* kDpapiFileName = "devkey.dpapi";
    static constexpr const char* kPlainFileName = "devkey.b64";

    using RandomFn = std::vector<std::uint8_t> (*)();

    explicit DpapiKeyStore(IKeyProtector& protector, RandomFn random_fn = nullptr)
        : protector_(protector), random_fn_(random_fn) {}

    [[nodiscard]] std::expected<KeyLoadResult, std::string>
    load_or_create(const std::filesystem::path& data_dir);

  private:
    [[nodiscard]] std::expected<std::vector<std::uint8_t>, std::string>
    read_protected(const std::filesystem::path& path);
    [[nodiscard]] std::expected<void, std::string>
    write_protected(const std::filesystem::path& path, const std::vector<std::uint8_t>& key);

    IKeyProtector& protector_;
    RandomFn random_fn_;
};

[[nodiscard]] std::string base64_encode(const std::vector<std::uint8_t>& bytes);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> base64_decode(std::string_view b64);
void secure_zero(void* ptr, std::size_t size) noexcept;
void secure_zero_string(std::string& s) noexcept;

} // namespace moonpassword::logic
