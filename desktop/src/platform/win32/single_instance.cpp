#include "moonpassword/platform/platform_services.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <mutex>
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

class Win32SingleInstance final : public ISingleInstance {
  public:
    ~Win32SingleInstance() override { release(); }

    void set_activation_callback(std::function<void()> cb) override {
        std::scoped_lock lk(mu_);
        cb_ = std::move(cb);
    }

    bool try_acquire(std::string_view suffix) override {
        release();
        const std::wstring w_suffix = utf8_to_wide(suffix);
        const std::wstring mutex_name = L"Local\\MoonPassword.SingleInstance.6b1f6d1e" + w_suffix;
        const std::wstring event_name = L"Local\\MoonPassword.Activate.6b1f6d1e" + w_suffix;

        activate_ev_ = CreateEventW(nullptr, FALSE, FALSE, event_name.c_str());
        mutex_ = CreateMutexW(nullptr, TRUE, mutex_name.c_str());
        const DWORD err = GetLastError();
        if (mutex_ == nullptr || err == ERROR_ALREADY_EXISTS) {
            if (mutex_ != nullptr) {
                CloseHandle(mutex_);
                mutex_ = nullptr;
            }
            AllowSetForegroundWindow(ASFW_ANY);
            if (activate_ev_ != nullptr) {
                SetEvent(activate_ev_);
                CloseHandle(activate_ev_);
                activate_ev_ = nullptr;
            }
            return false;
        }

        stop_ev_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        waiter_ = std::jthread([this]() { wait_loop(); });
        return true;
    }

    void release() noexcept override {
        if (stop_ev_ != nullptr) {
            SetEvent(stop_ev_);
        }
        if (waiter_.joinable()) {
            waiter_.join();
        }
        if (mutex_ != nullptr) {
            ReleaseMutex(mutex_);
            CloseHandle(mutex_);
            mutex_ = nullptr;
        }
        if (activate_ev_ != nullptr) {
            CloseHandle(activate_ev_);
            activate_ev_ = nullptr;
        }
        if (stop_ev_ != nullptr) {
            CloseHandle(stop_ev_);
            stop_ev_ = nullptr;
        }
    }

  private:
    void wait_loop() {
        HANDLE handles[2]{activate_ev_, stop_ev_};
        while (WaitForMultipleObjects(2, handles, FALSE, INFINITE) == WAIT_OBJECT_0) {
            std::function<void()> cb;
            {
                std::scoped_lock lk(mu_);
                cb = cb_;
            }
            if (cb) {
                cb();
            }
        }
    }

    std::mutex mu_;
    std::function<void()> cb_;
    HANDLE mutex_{nullptr};
    HANDLE activate_ev_{nullptr};
    HANDLE stop_ev_{nullptr};
    std::jthread waiter_;
};
} // namespace

std::unique_ptr<ISingleInstance> make_single_instance() {
    return std::make_unique<Win32SingleInstance>();
}

} // namespace moonpassword::platform::win32
