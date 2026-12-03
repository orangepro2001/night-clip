#include "moonpassword/platform/platform_services.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <thread>

namespace moonpassword::platform::win32 {

namespace {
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

std::string trim_copy(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    return s.substr(a);
}

std::wstring quote_arg(std::wstring_view arg) {
    if (arg.find_first_of(L" \t\"") == std::wstring_view::npos && !arg.empty()) {
        return std::wstring(arg);
    }
    std::wstring out = L"\"";
    for (wchar_t c : arg) {
        if (c == L'"') {
            out += L"\\\"";
        } else {
            out.push_back(c);
        }
    }
    out.push_back(L'"');
    return out;
}

struct CmdResult {
    int code{-1};
    std::string out;
    std::string err;
};

CmdResult run_hidden_process(const std::wstring& exe, const std::vector<std::wstring>& args) {
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE out_read = nullptr, out_write = nullptr;
    HANDLE err_read = nullptr, err_write = nullptr;
    if (!CreatePipe(&out_read, &out_write, &sa, 0) || !CreatePipe(&err_read, &err_write, &sa, 0)) {
        if (out_read)
            CloseHandle(out_read);
        if (out_write)
            CloseHandle(out_write);
        if (err_read)
            CloseHandle(err_read);
        if (err_write)
            CloseHandle(err_write);
        return {};
    }
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(err_read, HANDLE_FLAG_INHERIT, 0);

    std::wstring cmdline = quote_arg(exe);
    for (const auto& a : args) {
        cmdline.push_back(L' ');
        cmdline += quote_arg(a);
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = out_write;
    si.hStdError = err_write;
    si.hStdInput = nullptr;

    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(out_write);
    CloseHandle(err_write);
    if (!ok) {
        CloseHandle(out_read);
        CloseHandle(err_read);
        return {};
    }

    auto read_pipe = [](HANDLE h, std::string& dst) {
        char buf[4096];
        DWORD read = 0;
        while (ReadFile(h, buf, sizeof(buf), &read, nullptr) && read > 0) {
            dst.append(buf, read);
        }
    };

    CmdResult res;
    std::jthread t_out([&]() { read_pipe(out_read, res.out); });
    std::jthread t_err([&]() { read_pipe(err_read, res.err); });

    if (WaitForSingleObject(pi.hProcess, 10000) == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
        res.code = -1;
        res.err = "timeout";
    } else {
        DWORD exit_code = 0;
        GetExitCodeProcess(pi.hProcess, &exit_code);
        res.code = static_cast<int>(exit_code);
    }
    t_out.join();
    t_err.join();
    CloseHandle(out_read);
    CloseHandle(err_read);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return res;
}

std::string query_ssh_agent_service_state() {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (scm == nullptr) {
        return "unknown";
    }
    SC_HANDLE svc = OpenServiceW(scm, L"ssh-agent", SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG);
    if (svc == nullptr) {
        const DWORD err = GetLastError();
        CloseServiceHandle(scm);
        return err == ERROR_SERVICE_DOES_NOT_EXIST ? "missing" : "unknown";
    }

    std::string state = "stopped";
    SERVICE_STATUS_PROCESS ssp{};
    DWORD needed = 0;
    if (QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&ssp),
                             sizeof(ssp), &needed) &&
        ssp.dwCurrentState == SERVICE_RUNNING) {
        state = "running";
    } else {
        QueryServiceConfigW(svc, nullptr, 0, &needed);
        if (needed > 0) {
            std::vector<BYTE> buf(needed);
            auto* cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buf.data());
            if (QueryServiceConfigW(svc, cfg, needed, &needed) &&
                cfg->dwStartType == SERVICE_DISABLED) {
                state = "disabled";
            }
        }
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return state;
}

std::optional<std::string> read_env_var(const wchar_t* name) {
    wchar_t buf[4096];
    const DWORD n = GetEnvironmentVariableW(name, buf, 4096);
    if (n == 0 || n >= 4096) {
        return std::nullopt;
    }
    auto s = trim_copy(wide_to_utf8(std::wstring_view(buf, n)));
    return s.empty() ? std::nullopt : std::optional<std::string>(std::move(s));
}

std::optional<std::string> read_user_env_registry(const wchar_t* name) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Environment", 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    wchar_t buf[4096];
    DWORD size = sizeof(buf);
    DWORD type = 0;
    const LONG rc =
        RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &size);
    RegCloseKey(key);
    if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) {
        return std::nullopt;
    }
    const std::size_t chars = size / sizeof(wchar_t);
    std::wstring ws(buf, chars > 0 && buf[chars - 1] == L'\0' ? chars - 1 : chars);
    auto s = trim_copy(wide_to_utf8(ws));
    return s.empty() ? std::nullopt : std::optional<std::string>(std::move(s));
}

class Win32SshEnvProbe final : public ISshEnvProbe {
  public:
    logic::SshEnvFacts probe() const override {
        logic::SshEnvFacts f;
        auto git =
            run_hidden_process(L"git", {L"config", L"--global", L"--get", L"core.sshCommand"});
        f.git_found = (git.code == 0 || git.code == 1);
        const std::string git_val = trim_copy(git.out);
        if (git.code == 0 && !git_val.empty()) {
            f.git_ssh_command = git_val;
        }

        wchar_t win_dir[MAX_PATH]{};
        GetWindowsDirectoryW(win_dir, MAX_PATH);
        const std::filesystem::path win_ssh =
            std::filesystem::path(win_dir) / L"System32" / L"OpenSSH" / L"ssh.exe";
        std::error_code ec;
        f.windows_ssh_found = std::filesystem::exists(win_ssh, ec);
        if (f.windows_ssh_found) {
            auto ssh_res = run_hidden_process(win_ssh.wstring(), {L"-V"});
            f.windows_ssh_version = trim_copy(!ssh_res.err.empty() ? ssh_res.err : ssh_res.out);
        }
        f.agent_service = query_ssh_agent_service_state();
        f.ssh_auth_sock_process = read_env_var(L"SSH_AUTH_SOCK");
        f.ssh_auth_sock_user = read_user_env_registry(L"SSH_AUTH_SOCK");
        return f;
    }

    std::pair<int, std::string> run_git(const std::vector<std::string>& args) const override {
        std::vector<std::wstring> wargs;
        wargs.reserve(args.size());
        for (const auto& a : args) {
            wargs.push_back(utf8_to_wide(a));
        }
        auto res = run_hidden_process(L"git", wargs);
        std::string msg = trim_copy(!res.err.empty() ? res.err : res.out);
        return {res.code, std::move(msg)};
    }

    bool disable_windows_ssh_agent_service() const override {
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_NOCLOSEPROCESS;
        sei.lpVerb = L"runas";
        sei.lpFile = L"cmd.exe";
        sei.lpParameters = L"/c sc.exe stop ssh-agent & sc.exe config ssh-agent start= disabled";
        sei.nShow = SW_HIDE;
        if (!ShellExecuteExW(&sei) || sei.hProcess == nullptr) {
            return false;
        }
        WaitForSingleObject(sei.hProcess, 30000);
        CloseHandle(sei.hProcess);
        const std::string st = query_ssh_agent_service_state();
        return st == "disabled" || st == "missing";
    }
};

class Win32RecycleBin final : public IRecycleBin {
  public:
    bool move_to_trash(const std::filesystem::path& path) const override {
        std::wstring from = path.wstring();
        from.push_back(L'\0');
        from.push_back(L'\0');
        SHFILEOPSTRUCTW op{};
        op.wFunc = FO_DELETE;
        op.pFrom = from.c_str();
        op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
        const int rc = SHFileOperationW(&op);
        std::error_code ec;
        return rc == 0 && !op.fAnyOperationsAborted && !std::filesystem::exists(path, ec);
    }
};

class Win32SystemServices final : public ISystemServices {
  public:
    std::filesystem::path current_executable_path() const override {
        std::wstring buf(MAX_PATH, L'\0');
        DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        while (len == buf.size() && GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
            buf.resize(buf.size() * 2);
            len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        }
        buf.resize(len);
        return std::filesystem::path(buf);
    }

    std::string device_name() const override {
        wchar_t buf[MAX_COMPUTERNAME_LENGTH + 1]{};
        DWORD sz = MAX_COMPUTERNAME_LENGTH + 1;
        if (GetComputerNameW(buf, &sz) && sz > 0) {
            return wide_to_utf8(std::wstring_view(buf, sz));
        }
        return "Windows";
    }

    std::filesystem::path user_ssh_dir() const override {
        PWSTR profile = nullptr;
        std::filesystem::path home;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &profile)) &&
            profile != nullptr) {
            home = profile;
            CoTaskMemFree(profile);
        }
        return home / L".ssh";
    }

    bool open_url(std::string_view url) const override {
        const std::wstring w = utf8_to_wide(url);
        const auto rc = reinterpret_cast<INT_PTR>(
            ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
        return rc > 32;
    }

    bool open_folder(const std::filesystem::path& dir) const override {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        const auto rc = reinterpret_cast<INT_PTR>(
            ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
        return rc > 32;
    }

    bool launch_process(const std::filesystem::path& exe, const std::vector<std::string>& args,
                        const std::filesystem::path& working_dir) const override {
        std::wstring cmdline = quote_arg(exe.wstring());
        for (const auto& a : args) {
            cmdline.push_back(L' ');
            cmdline += quote_arg(utf8_to_wide(a));
        }
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        const std::wstring wd = working_dir.wstring();
        const BOOL ok = CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, FALSE, 0, nullptr,
                                       wd.empty() ? nullptr : wd.c_str(), &si, &pi);
        if (!ok) {
            return false;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }

    bool wait_for_pid(int pid, std::chrono::milliseconds timeout) const override {
        HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
        if (h == nullptr) {
            return true;
        }
        const DWORD ms =
            static_cast<DWORD>(std::clamp<std::int64_t>(timeout.count(), 0, 0x7FFFFFFFLL));
        const DWORD rc = WaitForSingleObject(h, ms);
        CloseHandle(h);
        return rc == WAIT_OBJECT_0;
    }

    void flash_taskbar(void* native_window_handle) const override {
        HWND hwnd = static_cast<HWND>(native_window_handle);
        if (hwnd == nullptr || GetForegroundWindow() == hwnd) {
            return;
        }
        FLASHWINFO info{};
        info.cbSize = sizeof(info);
        info.hwnd = hwnd;
        info.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;
        info.uCount = 0xFFFFFFFFu;
        FlashWindowEx(&info);
    }

    void show_fatal_dialog(std::string_view title, std::string_view text) const override {
        const std::wstring wt = utf8_to_wide(title);
        const std::wstring wb = utf8_to_wide(text);
        MessageBoxW(nullptr, wb.c_str(), wt.c_str(), MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    }
};
} // namespace

std::unique_ptr<ISshEnvProbe> make_ssh_env_probe() { return std::make_unique<Win32SshEnvProbe>(); }
std::unique_ptr<IRecycleBin> make_recycle_bin() { return std::make_unique<Win32RecycleBin>(); }
std::unique_ptr<ISystemServices> make_system_services() {
    return std::make_unique<Win32SystemServices>();
}

std::unique_ptr<logic::IKeyProtector> make_dpapi_protector();
std::unique_ptr<ISecureClipboard> make_secure_clipboard();
std::unique_ptr<ISingleInstance> make_single_instance();
std::unique_ptr<ISessionWatcher> make_session_watcher();
std::unique_ptr<IDisplayPrivacy> make_display_privacy();
std::unique_ptr<IAutoStart> make_auto_start();

} // namespace moonpassword::platform::win32

namespace moonpassword::platform {

PlatformBundle create_platform_bundle() {
    return PlatformBundle{
        .key_protector = win32::make_dpapi_protector(),
        .clipboard = win32::make_secure_clipboard(),
        .single_instance = win32::make_single_instance(),
        .session_watcher = win32::make_session_watcher(),
        .auto_start = win32::make_auto_start(),
        .display_privacy = win32::make_display_privacy(),
        .ssh_probe = win32::make_ssh_env_probe(),
        .recycle_bin = win32::make_recycle_bin(),
        .system = win32::make_system_services(),
    };
}

} // namespace moonpassword::platform
