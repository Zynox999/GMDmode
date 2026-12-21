#include "geode/archive_safety.hpp"

#include <algorithm>
#include <cctype>
#include <limits>
#include <string>
#include <unordered_set>

namespace geode {
namespace {

bool is_reserved_windows_name(const std::string& component) {
    std::string base = component.substr(0, component.find('.'));
    std::transform(base.begin(), base.end(), base.begin(),
        [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if (base == "CON" || base == "PRN" || base == "AUX" || base == "NUL") return true;
    if (base.size() == 4 &&
        (base.compare(0, 3, "COM") == 0 || base.compare(0, 3, "LPT") == 0) &&
        base[3] >= '1' && base[3] <= '9') return true;
    return false;
}

bool normalize_entry_path(const std::string& input, std::string& normalized) {
    normalized.clear();
    if (input.empty() || input.size() > 1024) return false;

    std::string path = input;
    std::replace(path.begin(), path.end(), '\\', '/');
    if (path.front() == '/' || path.rfind("//", 0) == 0) return false;
    if (path.size() >= 2 &&
        ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
        path[1] == ':') return false;

    while (!path.empty() && path.back() == '/') path.pop_back();
    if (path.empty()) return false;

    std::size_t start = 0;
    while (start < path.size()) {
        const auto end = path.find('/', start);
        const auto length = (end == std::string::npos ? path.size() : end) - start;
        const auto component = path.substr(start, length);
        if (component.empty() || component == "." || component == ".." ||
            component.back() == '.' || component.back() == ' ' ||
            is_reserved_windows_name(component)) return false;

        for (const unsigned char c : component) {
            if (c < 32 || c == 127 || c == ':' || c == '<' || c == '>' ||
                c == '"' || c == '|' || c == '?' || c == '*') return false;
        }

        if (!normalized.empty()) normalized.push_back('/');
        normalized += component;
        if (end == std::string::npos) break;
        start = end + 1;
    }

    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return !normalized.empty();
}

} // namespace

bool validate_archive_entries(const std::vector<ArchiveEntryInfo>& entries,
                              std::string& error,
                              const ArchiveExtractionLimits& limits) {
    error.clear();
    if (entries.empty()) {
        error = "Archive is empty.";
        return false;
    }
    if (limits.max_entries == 0 || limits.max_single_file_bytes == 0 ||
        limits.max_total_uncompressed_bytes == 0 || limits.max_compression_ratio == 0) {
        error = "Archive extraction limits are invalid.";
        return false;
    }
    if (entries.size() > limits.max_entries) {
        error = "Archive contains too many entries.";
        return false;
    }

    std::unordered_set<std::string> names;
    std::uint64_t total_size = 0;
    for (const auto& entry : entries) {
        std::string normalized;
        if (!normalize_entry_path(entry.path, normalized)) {
            error = "Archive contains an unsafe entry path.";
            return false;
        }
        if (!names.insert(normalized).second) {
            error = "Archive contains duplicate paths.";
            return false;
        }
        if (entry.is_symlink) {
            error = "Archive contains a symbolic link.";
            return false;
        }
        if (entry.is_encrypted) {
            error = "Encrypted archive entries are not supported.";
            return false;
        }
        if (entry.compression_method != 0 && entry.compression_method != 8) {
            error = "Archive uses an unsupported compression method.";
            return false;
        }
        if (entry.is_directory && entry.uncompressed_size != 0) {
            error = "Archive directory entry contains file data.";
            return false;
        }
        if (!entry.is_directory && entry.uncompressed_size > limits.max_single_file_bytes) {
            error = "Archive contains a file that exceeds the size limit.";
            return false;
        }
        if (entry.uncompressed_size > 0) {
            if (entry.compressed_size == 0 ||
                entry.uncompressed_size / entry.compressed_size > limits.max_compression_ratio ||
                (entry.uncompressed_size / entry.compressed_size == limits.max_compression_ratio &&
                 entry.uncompressed_size % entry.compressed_size != 0)) {
                error = "Archive entry exceeds the compression ratio limit.";
                return false;
            }
        }
        if (entry.uncompressed_size >
            std::numeric_limits<std::uint64_t>::max() - total_size) {
            error = "Archive size metadata overflows.";
            return false;
        }
        total_size += entry.uncompressed_size;
        if (total_size > limits.max_total_uncompressed_bytes) {
            error = "Archive exceeds the total uncompressed size limit.";
            return false;
        }
    }
    return true;
}

} // namespace geode
