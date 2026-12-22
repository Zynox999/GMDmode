#pragma once

#include "geode/archive_safety.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace geode {

struct ZipArchiveEntry {
    ArchiveEntryInfo info;
    std::uint32_t crc32 = 0;
    std::uint32_t local_header_offset = 0;
    std::uint64_t data_offset = 0;
};

// Reads and validates the ZIP central directory. ZIP64 and multi-disk archives
// are deliberately rejected.
[[nodiscard]] bool read_zip_directory(
    const std::filesystem::path& archive,
    std::vector<ZipArchiveEntry>& entries,
    std::string& error,
    const ArchiveExtractionLimits& limits = {});

// Extracts Stored and Deflate entries into a new staging directory.
// Output sizes, compression ratios and CRC32 values are checked. The staging
// directory is removed if any entry fails. Cancellation is checked between
// entries and decompression chunks.
[[nodiscard]] bool extract_zip_to_staging(
    const std::filesystem::path& archive,
    const std::filesystem::path& staging_directory,
    const std::vector<ZipArchiveEntry>& entries,
    std::string& error,
    const ArchiveExtractionLimits& limits = {},
    const std::atomic_bool* cancel = nullptr);

} // namespace geode
