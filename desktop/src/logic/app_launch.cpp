#include "moonpassword/logic/app_launch.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <optional>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <shlobj.h>
#endif

namespace moonpassword::logic {

namespace {
bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

std::string trim_copy(std::string_view s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
        --b;
    }
    return std::string(s.substr(a, b - a));
}

// Self-contained FIPS 180-4 SHA-256 (returns first 4 bytes lowercase hex to match C#
// ComputeSuffix).
std::array<std::uint8_t, 32> sha256(std::string_view input) {
    static constexpr std::array<std::uint32_t, 64> k = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u,
        0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu,
        0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu,
        0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
        0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
        0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
        0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u,
        0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u,
        0xc67178f2u};
    std::array<std::uint32_t, 8> h = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                      0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    auto rotr = [](std::uint32_t x, std::uint32_t n) { return (x >> n) | (x << (32 - n)); };

    std::vector<std::uint8_t> msg(input.begin(), input.end());
    const std::uint64_t bit_len = static_cast<std::uint64_t>(msg.size()) * 8ULL;
    msg.push_back(0x80);
    while (msg.size() % 64 != 56) {
        msg.push_back(0x00);
    }
    for (int i = 7; i >= 0; --i) {
        msg.push_back(static_cast<std::uint8_t>((bit_len >> (i * 8)) & 0xFF));
    }

    for (std::size_t off = 0; off < msg.size(); off += 64) {
        std::array<std::uint32_t, 64> w{};
        for (std::size_t i = 0; i < 16; ++i) {
            const std::size_t idx = off + i * 4;
            w[i] = (static_cast<std::uint32_t>(msg[idx]) << 24) |
                   (static_cast<std::uint32_t>(msg[idx + 1]) << 16) |
                   (static_cast<std::uint32_t>(msg[idx + 2]) << 8) |
                   static_cast<std::uint32_t>(msg[idx + 3]);
        }
        for (std::size_t i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        auto [a, b, c, d, e, f, g, hh] = h;
        for (std::size_t i = 0; i < 64; ++i) {
            const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ ((~e) & g);
            const std::uint32_t temp1 = hh + S1 + ch + k[i] + w[i];
            const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = S0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += hh;
    }

    std::array<std::uint8_t, 32> digest{};
    for (std::size_t i = 0; i < 8; ++i) {
        digest[i * 4 + 0] = static_cast<std::uint8_t>((h[i] >> 24) & 0xFF);
        digest[i * 4 + 1] = static_cast<std::uint8_t>((h[i] >> 16) & 0xFF);
        digest[i * 4 + 2] = static_cast<std::uint8_t>((h[i] >> 8) & 0xFF);
        digest[i * 4 + 3] = static_cast<std::uint8_t>(h[i] & 0xFF);
    }
    return digest;
}
} // namespace

StartupOptions StartupOptions::parse(const std::vector<std::string>& args) {
    StartupOptions opts;
    for (const auto& a : args) {
        if (iequals(a, kMinimizedFlag)) {
            opts.minimized = true;
            break;
        }
    }
    return opts;
}

std::string auto_start_command::build(std::string_view exe_path) {
    return "\"" + std::string(exe_path) + "\" " + std::string(StartupOptions::kMinimizedFlag);
}

bool auto_start_command::matches(std::string_view stored, std::string_view exe_path) {
    const std::string s = trim_copy(stored);
    if (s.empty()) {
        return false;
    }
    std::string exe;
    if (s.front() == '"') {
        const auto end = s.find('"', 1);
        exe = (end == std::string::npos) ? s.substr(1) : s.substr(1, end - 1);
    } else {
        const auto sp = s.find(' ');
        exe = (sp == std::string::npos) ? s : s.substr(0, sp);
    }
    return iequals(exe, exe_path);
}

std::string sha256_hex_prefix4(std::string_view data) {
    static constexpr char kHex[] = "0123456789abcdef";
    const auto d = sha256(data);
    std::string out;
    out.reserve(8);
    for (std::size_t i = 0; i < 4; ++i) {
        out.push_back(kHex[(d[i] >> 4) & 0xF]);
        out.push_back(kHex[d[i] & 0xF]);
    }
    return out;
}

namespace {
std::optional<std::filesystem::path> read_env_data_dir() {
#ifdef _WIN32
    wchar_t buf[32768];
    const DWORD n = GetEnvironmentVariableW(L"MOONPASSWORD_DATA_DIR", buf, 32768);
    if (n == 0 || n >= 32768) {
        return std::nullopt;
    }
    std::wstring ws(buf, n);
    while (!ws.empty() && (ws.back() == L'\\' || ws.back() == L'/')) {
        ws.pop_back();
    }
    std::filesystem::path p(ws);
    if (!p.is_absolute()) {
        return std::nullopt;
    }
    return p;
#else
    const char* raw = std::getenv("MOONPASSWORD_DATA_DIR");
    if (!raw || !*raw) {
        return std::nullopt;
    }
    std::string s(raw);
    while (!s.empty() && (s.back() == '/' || s.back() == '\\')) {
        s.pop_back();
    }
    std::filesystem::path p(s);
    if (!p.is_absolute()) {
        return std::nullopt;
    }
    return p;
#endif
}
} // namespace

bool has_data_dir_override() { return read_env_data_dir().has_value(); }

std::filesystem::path resolve_data_dir() {
    if (auto ov = read_env_data_dir()) {
        return *ov;
    }
#ifdef _WIN32
    PWSTR local_app = nullptr;
    std::filesystem::path base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local_app)) &&
        local_app != nullptr) {
        base = local_app;
        CoTaskMemFree(local_app);
    } else {
        base = std::filesystem::temp_directory_path();
    }
    return base / L"MoonPassword";
#else
    const char* home = std::getenv("HOME");
    return std::filesystem::path(home ? home : "/tmp") / ".local/share/MoonPassword";
#endif
}

std::string compute_instance_suffix(const std::filesystem::path& data_dir, bool has_override) {
    if (!has_override) {
        return {};
    }
    std::string upper = data_dir.string();
    for (char& c : upper) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return ".dev-" + sha256_hex_prefix4(upper);
}

} // namespace moonpassword::logic
