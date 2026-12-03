#include "moonpassword/logic/log_file.hpp"

#include <chrono>
#include <ctime>
#include <fstream>

namespace moonpassword::logic {

void LogFile::write(std::string_view line) {
    std::scoped_lock lk(mu_);
    std::error_code ec;
    if (!path_.parent_path().empty()) {
        std::filesystem::create_directories(path_.parent_path(), ec);
    }
    if (std::filesystem::exists(path_, ec)) {
        const auto sz = std::filesystem::file_size(path_, ec);
        if (!ec && sz > max_bytes_) {
            const auto backup = std::filesystem::path(path_.string() + ".1");
            std::filesystem::rename(path_, backup, ec);
            if (ec) {
                std::filesystem::remove(backup, ec);
                std::filesystem::rename(path_, backup, ec);
            }
        }
    }

    const auto now = std::chrono::system_clock::now();
    const std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm_local{};
#ifdef _WIN32
    localtime_s(&tm_local, &tt);
#else
    localtime_r(&tt, &tm_local);
#endif
    char stamp[32]{};
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tm_local);

    std::string sanitized(line);
    for (char& c : sanitized) {
        if (c == '\r' || c == '\n') {
            c = ' ';
        }
    }

    std::ofstream out(path_, std::ios::binary | std::ios::app);
    if (!out) {
        return;
    }
    out << stamp << ' ' << sanitized << '\n';
}

} // namespace moonpassword::logic
