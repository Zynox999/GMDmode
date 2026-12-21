#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
namespace geode {
[[nodiscard]] bool sha256_file(const std::filesystem::path& file, std::string& digest);
[[nodiscard]] bool is_allowed_package_url(const std::string& url);
[[nodiscard]] bool download_package_https(const std::string& url,
    const std::filesystem::path& destination,
    std::uint64_t max_bytes = 100ULL * 1024ULL * 1024ULL);
} // namespace geode
