#include "moonpassword/platform/platform_services.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "moonpassword/logic/app_launch.hpp"

namespace moonpassword::platform::win32 {

namespace {
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#ifndef WDA_MONITOR
#define WDA_MONITOR 0x00000001
#endif
#ifndef WDA_NONE
#define WDA_NONE 0x00000000
#endif

std::wstring utf8_to_wide(std::string_view s) {
    if (s.empty()) {
        return {};
    }
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) {
        return {};
    }
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string wide_to_utf8(std::wstring_view w) {
    if (w.empty()) {
        return {};
    }
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0,
                                      nullptr, nullptr);
    if (n <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), n, nullptr,
                        nullptr);
    return out;
}

class Win32DisplayPrivacy final : public IDisplayPrivacy {
  public:
    bool set_exclude_from_capture(void* native_window_handle, bool exclude) override {
        HWND hwnd = static_cast<HWND>(native_window_handle);
        if (hwnd == nullptr) {
            return false;
        }
        if (!exclude) {
            return SetWindowDisplayAffinity(hwnd, WDA_NONE) != FALSE;
        }
        if (SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE) != FALSE) {
            return true;
        }
        return SetWindowDisplayAffinity(hwnd, WDA_MONITOR) != FALSE;
    }
};

class Win32AutoStart final : public IAutoStart {
  public:
    bool is_enabled(const std::filesystem::path& exe_path) const override {
        const std::wstring key_path(logic::auto_start_command::kRunKeyPath);
        const std::wstring value_name(logic::auto_start_command::kValueName);
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, key_path.c_str(), 0, KEY_READ, &key) !=
            ERROR_SUCCESS) {
            return false;
        }
        wchar_t buf[4096];
        DWORD size = sizeof(buf);
        DWORD type = 0;
        const LONG rc = RegQueryValueExW(key, value_name.c_str(), nullptr, &type,
                                         reinterpret_cast<LPBYTE>(buf), &size);
        RegCloseKey(key);
        if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) {
            return false;
        }
        const std::size_t chars = size / sizeof(wchar_t);
        std::wstring ws(buf, chars > 0 && buf[chars - 1] == L'\0' ? chars - 1 : chars);
        return logic::auto_start_command::matches(wide_to_utf8(ws), exe_path.string());
    }

    bool set_enabled(const std::filesystem::path& exe_path, bool enabled) override {
        const std::wstring key_path(logic::auto_start_command::kRunKeyPath);
        const std::wstring value_name(logic::auto_start_command::kValueName);
        HKEY key = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, key_path.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr,
                            &key, nullptr) != ERROR_SUCCESS) {
            return false;
        }
        LONG rc = ERROR_SUCCESS;
        if (enabled) {
            const std::wstring val =
                utf8_to_wide(logic::auto_start_command::build(exe_path.string()));
            rc = RegSetValueExW(key, value_name.c_str(), 0, REG_SZ,
                                reinterpret_cast<const BYTE*>(val.c_str()),
                                static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
        } else {
            rc = RegDeleteValueW(key, value_name.c_str());
            if (rc == ERROR_FILE_NOT_FOUND) {
                rc = ERROR_SUCCESS;
            }
        }
        RegCloseKey(key);
        return rc == ERROR_SUCCESS;
    }
};
} // namespace

std::unique_ptr<IDisplayPrivacy> make_display_privacy() {
    return std::make_unique<Win32DisplayPrivacy>();
}

std::unique_ptr<IAutoStart> make_auto_start() { return std::make_unique<Win32AutoStart>(); }

} // namespace moonpassword::platform::win32
