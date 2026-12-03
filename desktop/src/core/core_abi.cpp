#include "moonpassword/core/core_abi.hpp"

#include <filesystem>
#include <utility>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace moonpassword::core {

namespace {
#ifdef _WIN32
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

std::string format_last_error(DWORD err) {
    LPWSTR buf = nullptr;
    const DWORD len = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                         FORMAT_MESSAGE_IGNORE_INSERTS,
                                     nullptr, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                                     reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    std::string out = "win32 error " + std::to_string(err);
    if (len > 0 && buf != nullptr) {
        const int utf8_len = WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(len), nullptr, 0,
                                                 nullptr, nullptr);
        if (utf8_len > 0) {
            out.assign(static_cast<std::size_t>(utf8_len), '\0');
            WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(len), out.data(), utf8_len,
                                nullptr, nullptr);
        }
        LocalFree(buf);
    }
    return out;
}
#endif
} // namespace

CoreLibrary::~CoreLibrary() { unload(); }

CoreLibrary::CoreLibrary(CoreLibrary&& other) noexcept
    : handle_(other.handle_), fn_init_(other.fn_init_), fn_call_(other.fn_call_),
      fn_next_event_(other.fn_next_event_), fn_shutdown_(other.fn_shutdown_),
      fn_free_(other.fn_free_) {
    other.handle_ = nullptr;
    other.fn_init_ = nullptr;
    other.fn_call_ = nullptr;
    other.fn_next_event_ = nullptr;
    other.fn_shutdown_ = nullptr;
    other.fn_free_ = nullptr;
}

CoreLibrary& CoreLibrary::operator=(CoreLibrary&& other) noexcept {
    if (this != &other) {
        unload();
        handle_ = other.handle_;
        fn_init_ = other.fn_init_;
        fn_call_ = other.fn_call_;
        fn_next_event_ = other.fn_next_event_;
        fn_shutdown_ = other.fn_shutdown_;
        fn_free_ = other.fn_free_;
        other.handle_ = nullptr;
        other.fn_init_ = nullptr;
        other.fn_call_ = nullptr;
        other.fn_next_event_ = nullptr;
        other.fn_shutdown_ = nullptr;
        other.fn_free_ = nullptr;
    }
    return *this;
}

bool CoreLibrary::load(std::string_view explicit_path, std::string& error_out) {
    unload();
#ifdef _WIN32
    std::filesystem::path dll_path;
    if (!explicit_path.empty()) {
        dll_path = utf8_to_wide(explicit_path);
    } else {
        std::wstring exe_buf(MAX_PATH, L'\0');
        DWORD len = GetModuleFileNameW(nullptr, exe_buf.data(), static_cast<DWORD>(exe_buf.size()));
        while (len == exe_buf.size() && GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
            exe_buf.resize(exe_buf.size() * 2);
            len = GetModuleFileNameW(nullptr, exe_buf.data(), static_cast<DWORD>(exe_buf.size()));
        }
        exe_buf.resize(len);
        dll_path = std::filesystem::path(exe_buf).parent_path() / L"moonpassword_core.dll";
    }

    HMODULE mod = LoadLibraryW(dll_path.c_str());
    if (mod == nullptr) {
        error_out = "LoadLibraryW failed: " + format_last_error(GetLastError());
        return false;
    }
    auto resolve = [mod](const char* name) -> FARPROC { return GetProcAddress(mod, name); };
    fn_init_ = reinterpret_cast<InitFn>(resolve("cb_init"));
    fn_call_ = reinterpret_cast<CallFn>(resolve("cb_call"));
    fn_next_event_ = reinterpret_cast<NextEventFn>(resolve("cb_next_event"));
    fn_shutdown_ = reinterpret_cast<ShutdownFn>(resolve("cb_shutdown"));
    fn_free_ = reinterpret_cast<FreeFn>(resolve("cb_free"));
    if (!fn_init_ || !fn_call_ || !fn_next_event_ || !fn_shutdown_ || !fn_free_) {
        FreeLibrary(mod);
        fn_init_ = nullptr;
        fn_call_ = nullptr;
        fn_next_event_ = nullptr;
        fn_shutdown_ = nullptr;
        fn_free_ = nullptr;
        error_out = "Missing required cb_* exports in moonpassword_core.dll";
        return false;
    }
    handle_ = static_cast<void*>(mod);
    return true;
#else
    std::string path_str =
        explicit_path.empty() ? "libmoonpassword_core.so" : std::string(explicit_path);
    void* mod = dlopen(path_str.c_str(), RTLD_NOW);
    if (!mod) {
        const char* err = dlerror();
        error_out = err ? err : "dlopen failed";
        return false;
    }
    fn_init_ = reinterpret_cast<InitFn>(dlsym(mod, "cb_init"));
    fn_call_ = reinterpret_cast<CallFn>(dlsym(mod, "cb_call"));
    fn_next_event_ = reinterpret_cast<NextEventFn>(dlsym(mod, "cb_next_event"));
    fn_shutdown_ = reinterpret_cast<ShutdownFn>(dlsym(mod, "cb_shutdown"));
    fn_free_ = reinterpret_cast<FreeFn>(dlsym(mod, "cb_free"));
    if (!fn_init_ || !fn_call_ || !fn_next_event_ || !fn_shutdown_ || !fn_free_) {
        dlclose(mod);
        error_out = "Missing required cb_* exports";
        return false;
    }
    handle_ = mod;
    return true;
#endif
}

void CoreLibrary::unload() noexcept {
    // Do not FreeLibrary/dlclose a Go c-shared library: Go runtime background threads stay
    // active until process exit and unmapping the DLL triggers access violations on teardown.
    handle_ = nullptr;
    fn_init_ = nullptr;
    fn_call_ = nullptr;
    fn_next_event_ = nullptr;
    fn_shutdown_ = nullptr;
    fn_free_ = nullptr;
}

int CoreLibrary::init(const char* config_json, std::string& err_out) const {
    if (!fn_init_) {
        err_out = "core not loaded";
        return 1;
    }
    char* raw_err = nullptr;
    const int rc = fn_init_(config_json, &raw_err);
    CoreOwnedString owned(raw_err, fn_free_);
    if (owned.valid()) {
        err_out = owned.str();
    } else {
        err_out.clear();
    }
    return rc;
}

CoreOwnedString CoreLibrary::call(const char* method, const char* params_json) const {
    if (!fn_call_) {
        return {};
    }
    return {fn_call_(method, params_json), fn_free_};
}

CoreOwnedString CoreLibrary::next_event(int timeout_ms) const {
    if (!fn_next_event_) {
        return {};
    }
    return {fn_next_event_(timeout_ms), fn_free_};
}

void CoreLibrary::shutdown() const noexcept {
    if (fn_shutdown_) {
        fn_shutdown_();
    }
}

} // namespace moonpassword::core
