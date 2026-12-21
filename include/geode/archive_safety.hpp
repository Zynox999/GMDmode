#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace geode {

struct ArchiveEntryInfo {
    std::string path;
    std::uint64_t compressed_size = 0;
    std::uint64_t uncompressed_size = 0;
    std::uint16_t compression_method = 0;
    bool is_directory = false;
    bool is_symlink = false;
    bool is_encrypted = false;
};

struct ArchiveExtractionLimits {
    std::size_t max_entries = 4096;
    std::uint64_t max_total_uncompressed_bytes = 256ULL * 1024ULL * 1024ULL;
    std::uint64_t max_single_file_bytes = 64ULL * 1024ULL * 1024ULL;
    std::uint64_t max_compression_ratio = 200;
};

// Validates ZIP entry names and metadata before any files are extracted.
[[nodiscard]] bool validate_archive_entries(
    const std::vector<ArchiveEntryInfo>& entries,
    std::string& error,
    const ArchiveExtractionLimits& limits = {});

} // namespace geode
