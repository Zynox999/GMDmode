#pragma once
#include <filesystem>
#include <string>
namespace geode {
[[nodiscard]] bool sha256_file(const std::filesystem::path& file, std::string& digest);
} // namespace geode
