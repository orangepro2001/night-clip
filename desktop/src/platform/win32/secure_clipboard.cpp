#include "moonpassword/platform/platform_services.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstring>
#include <thread>

#include "moonpassword/logic/key_store.hpp"

namespace moonpassword::platform::win32 {

namespace {
constexpr wchar_t kClipOwnerClass[] = L"MoonPasswordClipboardOwner";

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

bool try_open_clipboard(HWND owner) {
    for (int i = 0; i < 3; ++i) {
        if (OpenClipboard(owner)) {
            return true;
        }
        if (i < 2) {
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
    }
    return false;
}

bool set_clipboard_dword(UINT fmt, DWORD val) {
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (h == nullptr) {
        return false;
    }
    void* p = GlobalLock(h);
    if (p == nullptr) {
        GlobalFree(h);
        return false;
    }
    std::memcpy(p, &val, sizeof(DWORD));
    GlobalUnlock(h);
    if (SetClipboardData(fmt, h) != nullptr) {
        return true;
    }
    GlobalFree(h);
    return false;
}

class Win32SecureClipboard final : public ISecureClipboard {
  public:
    Win32SecureClipboard()
        : exclude_fmt_(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing")),
          history_fmt_(RegisterClipboardFormatW(L"CanIncludeInClipboardHistory")),
          cloud_fmt_(RegisterClipboardFormatW(L"CanUploadToCloudClipboard")) {}

    ~Win32SecureClipboard() override {
        if (hwnd_ != nullptr) {
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
    }

    std::uint32_t sequence_number() const noexcept override {
        return static_cast<std::uint32_t>(GetClipboardSequenceNumber());
    }

    bool write_text(std::string_view utf8_text, bool sensitive) override {
        if (sensitive && (exclude_fmt_ == 0 || history_fmt_ == 0 || cloud_fmt_ == 0)) {
            return false;
        }
        HWND owner = ensure_owner();
        if (owner == nullptr) {
            return false;
        }

        std::wstring wide = utf8_to_wide(utf8_text);
        const SIZE_T bytes = (wide.size() + 1) * sizeof(wchar_t);
        HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (hmem == nullptr) {
            if (!wide.empty()) {
                logic::secure_zero(wide.data(), wide.size() * sizeof(wchar_t));
            }
            return false;
        }

        void* locked = GlobalLock(hmem);
        if (locked == nullptr) {
            GlobalFree(hmem);
            if (!wide.empty()) {
                logic::secure_zero(wide.data(), wide.size() * sizeof(wchar_t));
            }
            return false;
        }
        std::memcpy(locked, wide.c_str(), bytes);
        GlobalUnlock(hmem);
        if (!wide.empty()) {
            logic::secure_zero(wide.data(), wide.size() * sizeof(wchar_t));
        }

        if (!try_open_clipboard(owner)) {
            GlobalFree(hmem);
            return false;
        }

        bool handed_over = false;
        bool ok = false;
        if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, hmem) != nullptr) {
            handed_over = true;
            if (!sensitive) {
                ok = true;
            } else {
                const bool flags_ok = set_clipboard_dword(exclude_fmt_, 1) &&
                                      set_clipboard_dword(history_fmt_, 0) &&
                                      set_clipboard_dword(cloud_fmt_, 0);
                if (!flags_ok) {
                    EmptyClipboard();
                }
                ok = flags_ok;
            }
        }
        CloseClipboard();
        if (!handed_over) {
            GlobalFree(hmem);
        }
        return ok;
    }

    bool clear() override {
        HWND owner = ensure_owner();
        if (owner == nullptr || !try_open_clipboard(owner)) {
            return false;
        }
        const BOOL ok = EmptyClipboard();
        CloseClipboard();
        return ok != FALSE;
    }

  private:
    HWND ensure_owner() {
        if (hwnd_ != nullptr) {
            return hwnd_;
        }
        HINSTANCE inst = GetModuleHandleW(nullptr);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = inst;
        wc.lpszClassName = kClipOwnerClass;
        if (RegisterClassExW(&wc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return nullptr;
        }
        hwnd_ = CreateWindowExW(0, kClipOwnerClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, inst,
                                nullptr);
        return hwnd_;
    }

    UINT exclude_fmt_{0};
    UINT history_fmt_{0};
    UINT cloud_fmt_{0};
    HWND hwnd_{nullptr};
};
} // namespace

std::unique_ptr<ISecureClipboard> make_secure_clipboard() {
    return std::make_unique<Win32SecureClipboard>();
}

} // namespace moonpassword::platform::win32
