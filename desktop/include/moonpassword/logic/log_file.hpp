#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>

namespace moonpassword::logic {

class LogFile {
  public:
    explicit LogFile(std::filesystem::path path, std::uint64_t max_bytes = 512ULL * 1024ULL)
        : path_(std::move(path)), max_bytes_(max_bytes) {}

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }
    [[nodiscard]] std::filesystem::path directory() const { return path_.parent_path(); }

    void write(std::string_view line);

  private:
    std::filesystem::path path_;
    std::uint64_t max_bytes_;
    std::mutex mu_;
};

} // namespace moonpassword::logic
