#include "moonpassword/platform/platform_services.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wtsapi32.h>

#include <atomic>
#include <mutex>
#include <thread>

namespace moonpassword::platform::win32 {

namespace {
constexpr wchar_t kWatcherClass[] = L"MoonPasswordSessionWatcher";

class Win32SessionWatcher final : public ISessionWatcher {
  public:
    ~Win32SessionWatcher() override { stop(); }

    void start(std::function<void(logic::LockTrigger)> on_trigger) override {
        stop();
        {
            std::scoped_lock lk(mu_);
            on_trigger_ = std::move(on_trigger);
        }
        HANDLE ready_ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        thread_ = std::jthread([this, ready_ev]() { run(ready_ev); });
        if (ready_ev != nullptr) {
            WaitForSingleObject(ready_ev, 2000);
            CloseHandle(ready_ev);
        }
    }

    void stop() noexcept override {
        const DWORD tid = thread_id_.load();
        if (tid != 0) {
            PostThreadMessageW(tid, WM_QUIT, 0, 0);
        }
        if (thread_.joinable()) {
            thread_.join();
        }
        thread_id_.store(0);
    }

  private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
        auto* self = reinterpret_cast<Win32SessionWatcher*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
            self = reinterpret_cast<Win32SessionWatcher*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        }
        if (self != nullptr) {
            if (msg == WM_WTSSESSION_CHANGE) {
                logic::LockTrigger trig = logic::LockTrigger::Other;
                switch (wparam) {
                case WTS_SESSION_LOCK:
                    trig = logic::LockTrigger::SessionLock;
                    break;
                case WTS_SESSION_LOGOFF:
                    trig = logic::LockTrigger::SessionLogoff;
                    break;
                case WTS_CONSOLE_DISCONNECT:
                    trig = logic::LockTrigger::UserSwitch;
                    break;
                case WTS_REMOTE_DISCONNECT:
                    trig = logic::LockTrigger::RemoteDisconnect;
                    break;
                case WTS_SESSION_UNLOCK:
                    trig = logic::LockTrigger::SessionUnlock;
                    break;
                default:
                    break;
                }
                self->dispatch(trig);
            } else if (msg == WM_POWERBROADCAST) {
                if (wparam == PBT_APMSUSPEND) {
                    self->dispatch(logic::LockTrigger::Suspend);
                } else if (wparam == PBT_APMRESUMEAUTOMATIC || wparam == PBT_APMRESUMESUSPEND) {
                    self->dispatch(logic::LockTrigger::Resume);
                }
            }
        }
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }

    void dispatch(logic::LockTrigger t) {
        std::function<void(logic::LockTrigger)> cb;
        {
            std::scoped_lock lk(mu_);
            cb = on_trigger_;
        }
        if (cb) {
            cb(t);
        }
    }

    void run(HANDLE ready_ev) {
        thread_id_.store(GetCurrentThreadId());
        HINSTANCE inst = GetModuleHandleW(nullptr);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = wnd_proc;
        wc.hInstance = inst;
        wc.lpszClassName = kWatcherClass;
        RegisterClassExW(&wc);

        HWND hwnd = CreateWindowExW(0, kWatcherClass, L"", WS_OVERLAPPEDWINDOW, 0, 0, 0, 0, nullptr,
                                    nullptr, inst, this);
        if (hwnd != nullptr) {
            WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION);
        }
        if (ready_ev != nullptr) {
            SetEvent(ready_ev);
        }

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (hwnd != nullptr) {
            WTSUnRegisterSessionNotification(hwnd);
            DestroyWindow(hwnd);
        }
    }

    std::mutex mu_;
    std::function<void(logic::LockTrigger)> on_trigger_;
    std::atomic<DWORD> thread_id_{0};
    std::jthread thread_;
};
} // namespace

std::unique_ptr<ISessionWatcher> make_session_watcher() {
    return std::make_unique<Win32SessionWatcher>();
}

} // namespace moonpassword::platform::win32
