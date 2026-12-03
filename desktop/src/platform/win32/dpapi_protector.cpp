#include "moonpassword/platform/platform_services.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <wincrypt.h>

#include <algorithm>
#include <string>

#include "moonpassword/logic/key_store.hpp"

namespace moonpassword::platform::win32 {

namespace {
constexpr char kEntropy[] = "MoonPassword.devkey.v1";

std::string win32_err_msg(DWORD err) { return "win32 error " + std::to_string(err); }

class Win32DpapiProtector final : public logic::IKeyProtector {
  public:
    std::expected<std::vector<std::uint8_t>, std::string>
    protect(const std::vector<std::uint8_t>& plain) override {
        return transform(plain, true);
    }

    std::expected<std::vector<std::uint8_t>, std::string>
    unprotect(const std::vector<std::uint8_t>& cipher) override {
        return transform(cipher, false);
    }

  private:
    static std::expected<std::vector<std::uint8_t>, std::string>
    transform(const std::vector<std::uint8_t>& input, bool do_protect) {
        std::vector<std::uint8_t> in_copy = input;
        if (in_copy.empty()) {
            in_copy.push_back(0);
        }
        DATA_BLOB in_blob{
            .cbData = static_cast<DWORD>(input.size()),
            .pbData = in_copy.data(),
        };
        DATA_BLOB entropy_blob{
            .cbData = static_cast<DWORD>(sizeof(kEntropy) - 1),
            .pbData = const_cast<BYTE*>(reinterpret_cast<const BYTE*>(kEntropy)),
        };
        DATA_BLOB out_blob{};

        const BOOL ok = do_protect
                            ? CryptProtectData(&in_blob, nullptr, &entropy_blob, nullptr, nullptr,
                                               CRYPTPROTECT_UI_FORBIDDEN, &out_blob)
                            : CryptUnprotectData(&in_blob, nullptr, &entropy_blob, nullptr, nullptr,
                                                 CRYPTPROTECT_UI_FORBIDDEN, &out_blob);

        logic::secure_zero(in_copy.data(), in_copy.size());
        if (!ok) {
            return std::unexpected(win32_err_msg(GetLastError()));
        }

        std::vector<std::uint8_t> out(out_blob.pbData, out_blob.pbData + out_blob.cbData);
        if (out_blob.pbData != nullptr) {
            SecureZeroMemory(out_blob.pbData, out_blob.cbData);
            LocalFree(out_blob.pbData);
        }
        return out;
    }
};
} // namespace

std::unique_ptr<logic::IKeyProtector> make_dpapi_protector() {
    return std::make_unique<Win32DpapiProtector>();
}

} // namespace moonpassword::platform::win32
