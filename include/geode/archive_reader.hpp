#pragma once

#include "geode/archive_safety.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace geode {

struct ZipArchiveEntry {
    ArchiveEntryInfo info;
    std::uint32_t crc32 = 0;
    std::uint32_t local_header_offset = 0;
};

// Reads and validates the ZIP central directory. ZIP64 and multi-disk archives
// are deliberately rejected; no archive data is extracted by this function.
[[nodiscard]] bool read_zip_directory(
    const std::filesystem::path& archive,
    std::vector<ZipArchiveEntry>& entries,
    std::string& error,
    const ArchiveExtractionLimits& limits = {});

} // namespace geode
