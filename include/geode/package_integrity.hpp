#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
namespace geode {
[[nodiscard]] bool sha256_file(const std::filesystem::path& file, std::string& digest);
[[nodiscard]] bool verify_sha256_file(const std::filesystem::path& file,
    const std::string& expected_sha256);
[[nodiscard]] bool is_allowed_package_url(const std::string& url);
[[nodiscard]] bool download_package_https(const std::string& url,
    const std::filesystem::path& destination,
    std::uint64_t max_bytes = 100ULL * 1024ULL * 1024ULL,
    const std::function<void(std::uint64_t, std::uint64_t)>& progress = {},
    const std::atomic_bool* cancel = nullptr);
[[nodiscard]] bool download_verified_package_https(const std::string& url,
    const std::string& expected_sha256,
    const std::filesystem::path& destination,
    std::uint64_t max_bytes = 100ULL * 1024ULL * 1024ULL,
    const std::function<void(std::uint64_t, std::uint64_t)>& progress = {},
    const std::atomic_bool* cancel = nullptr);
} // namespace geode
