#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace moonpassword::core {

/// RAII wrapper for heap UTF-8 strings returned by moonpassword_core.dll and released with cb_free.
class CoreOwnedString {
  public:
    using FreeFn = void (*)(char*);

    CoreOwnedString() noexcept = default;
    CoreOwnedString(char* ptr, FreeFn free_fn) noexcept : ptr_(ptr), free_fn_(free_fn) {}
    ~CoreOwnedString() { reset(); }

    CoreOwnedString(const CoreOwnedString&) = delete;
    CoreOwnedString& operator=(const CoreOwnedString&) = delete;

    CoreOwnedString(CoreOwnedString&& other) noexcept : ptr_(other.ptr_), free_fn_(other.free_fn_) {
        other.ptr_ = nullptr;
        other.free_fn_ = nullptr;
    }

    CoreOwnedString& operator=(CoreOwnedString&& other) noexcept {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            free_fn_ = other.free_fn_;
            other.ptr_ = nullptr;
            other.free_fn_ = nullptr;
        }
        return *this;
    }

    [[nodiscard]] bool valid() const noexcept { return ptr_ != nullptr; }
    [[nodiscard]] const char* c_str() const noexcept { return ptr_; }
    [[nodiscard]] std::string_view view() const noexcept {
        return ptr_ != nullptr ? std::string_view(ptr_) : std::string_view{};
    }
    [[nodiscard]] std::string str() const {
        return ptr_ != nullptr ? std::string(ptr_) : std::string{};
    }

    void reset() noexcept {
        if (ptr_ != nullptr && free_fn_ != nullptr) {
            free_fn_(ptr_);
        }
        ptr_ = nullptr;
        free_fn_ = nullptr;
    }

  private:
    char* ptr_{nullptr};
    FreeFn free_fn_{nullptr};
};

/// Dynamic loader for moonpassword_core.dll / libmoonpassword_core.{dylib,so}.
class CoreLibrary {
  public:
    CoreLibrary() noexcept = default;
    ~CoreLibrary();

    CoreLibrary(const CoreLibrary&) = delete;
    CoreLibrary& operator=(const CoreLibrary&) = delete;
    CoreLibrary(CoreLibrary&& other) noexcept;
    CoreLibrary& operator=(CoreLibrary&& other) noexcept;

    /// Loads the core shared library from an explicit path or next to the executable.
    [[nodiscard]] bool load(std::string_view explicit_path, std::string& error_out);
    void unload() noexcept;
    [[nodiscard]] bool is_loaded() const noexcept { return handle_ != nullptr; }

    int init(const char* config_json, std::string& err_out) const;
    [[nodiscard]] CoreOwnedString call(const char* method, const char* params_json) const;
    [[nodiscard]] CoreOwnedString next_event(int timeout_ms) const;
    void shutdown() const noexcept;

  private:
    using InitFn = int (*)(const char*, char**);
    using CallFn = char* (*)(const char*, const char*);
    using NextEventFn = char* (*)(int);
    using ShutdownFn = void (*)();
    using FreeFn = void (*)(char*);

    void* handle_{nullptr};
    InitFn fn_init_{nullptr};
    CallFn fn_call_{nullptr};
    NextEventFn fn_next_event_{nullptr};
    ShutdownFn fn_shutdown_{nullptr};
    FreeFn fn_free_{nullptr};
};

} // namespace moonpassword::core
