#pragma once

#include <filesystem>

namespace geode {

// Downloads the official HTTPS metadata index and atomically replaces the cache.
// The downloaded file is validated before it can replace the current catalog.
[[nodiscard]] bool refresh_remote_catalog(const std::filesystem::path& cache_file);

} // namespace geode
