#include "geode/archive_reader.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace geode {
namespace {

std::uint16_t u16(const std::vector<unsigned char>& b, std::size_t p) {
    return static_cast<std::uint16_t>(b[p] | (static_cast<unsigned>(b[p + 1]) << 8));
}
std::uint32_t u32(const std::vector<unsigned char>& b, std::size_t p) {
    return static_cast<std::uint32_t>(b[p]) |
        (static_cast<std::uint32_t>(b[p + 1]) << 8) |
        (static_cast<std::uint32_t>(b[p + 2]) << 16) |
        (static_cast<std::uint32_t>(b[p + 3]) << 24);
}
bool range_ok(std::size_t size, std::size_t offset, std::size_t length) {
    return offset <= size && length <= size - offset;
}
constexpr std::uint32_t EOCD = 0x06054b50;
constexpr std::uint32_t CENTRAL = 0x02014b50;
constexpr std::uint32_t LOCAL = 0x04034b50;

} // namespace

bool read_zip_directory(const std::filesystem::path& archive,
                        std::vector<ZipArchiveEntry>& entries,
                        std::string& error,
                        const ArchiveExtractionLimits& limits) {
    entries.clear();
    error.clear();
    std::ifstream input(archive, std::ios::binary);
    if (!input) { error = "Could not open ZIP archive."; return false; }
    input.seekg(0, std::ios::end);
    const auto end_position = input.tellg();
    const auto end_offset = static_cast<std::streamoff>(end_position);
    if (end_offset < 22) { error = "ZIP archive is too small."; return false; }
    if (static_cast<unsigned long long>(end_offset) >
        static_cast<unsigned long long>(std::numeric_limits<std::size_t>::max())) {
        error = "ZIP archive is too large for this platform."; return false;
    }
    const auto file_size = static_cast<std::size_t>(end_offset);
    const auto tail_size = (std::min)(file_size, static_cast<std::size_t>(65557));
    std::vector<unsigned char> bytes(tail_size);
    input.seekg(static_cast<std::streamoff>(file_size - tail_size), std::ios::beg);
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input) { error = "Could not read ZIP end directory."; return false; }

    std::size_t eocd = bytes.size();
    for (std::size_t p = bytes.size() - 22 + 1; p-- > 0;) {
        if (u32(bytes, p) == EOCD &&
            range_ok(bytes.size(), p, 22) &&
            p + 22 + u16(bytes, p + 20) == bytes.size()) {
            eocd = p; break;
        }
    }
    if (eocd == bytes.size()) { error = "ZIP end-of-central-directory record was not found."; return false; }
    if (u16(bytes, eocd + 4) != 0 || u16(bytes, eocd + 6) != 0 ||
        u16(bytes, eocd + 8) != u16(bytes, eocd + 10)) {
        error = "Multi-disk ZIP archives are not supported."; return false;
    }
    const auto count = u16(bytes, eocd + 10);
    const auto central_size = u32(bytes, eocd + 12);
    const auto central_offset = u32(bytes, eocd + 16);
    if (count == 0xffff || central_size == 0xffffffffu || central_offset == 0xffffffffu) {
        error = "ZIP64 archives are not supported."; return false;
    }
    const auto eocd_absolute = file_size - tail_size + eocd;
    if (central_offset > eocd_absolute || central_size > eocd_absolute - central_offset) {
        error = "ZIP central directory is outside the archive."; return false;
    }
    if (count > limits.max_entries) { error = "ZIP archive contains too many entries."; return false; }

    std::vector<unsigned char> central(central_size);
    input.clear();
    input.seekg(static_cast<std::streamoff>(central_offset), std::ios::beg);
    if (central_size) input.read(reinterpret_cast<char*>(central.data()), static_cast<std::streamsize>(central.size()));
    if (!input && central_size) { error = "Could not read ZIP central directory."; return false; }

    std::size_t p = 0;
    entries.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        if (!range_ok(central.size(), p, 46) || u32(central, p) != CENTRAL) {
            error = "Malformed ZIP central directory entry."; entries.clear(); return false;
        }
        const auto flags = u16(central, p + 8);
        const auto method = u16(central, p + 10);
        const auto crc = u32(central, p + 16);
        const auto compressed = u32(central, p + 20);
        const auto uncompressed = u32(central, p + 24);
        const auto name_len = u16(central, p + 28);
        const auto extra_len = u16(central, p + 30);
        const auto comment_len = u16(central, p + 32);
        const auto disk_start = u16(central, p + 34);
        const auto external = u32(central, p + 38);
        const auto local_offset = u32(central, p + 42);
        const std::size_t record_size = 46u + name_len + extra_len + comment_len;
        if (!range_ok(central.size(), p, record_size) || disk_start != 0 ||
            compressed == 0xffffffffu || uncompressed == 0xffffffffu || local_offset == 0xffffffffu) {
            error = "Unsupported or malformed ZIP entry metadata."; entries.clear(); return false;
        }
        std::string name(reinterpret_cast<const char*>(central.data() + p + 46), name_len);
        if (name.empty()) { error = "ZIP entry has an empty name."; entries.clear(); return false; }
        const bool directory = name.back() == '/' || name.back() == '\\';
        const auto platform = u16(central, p + 4) >> 8;
        const auto unix_mode = (external >> 16) & 0170000u;
        const bool symlink = platform == 3 && unix_mode == 0120000u;
        const bool encrypted = (flags & 1u) != 0;
        if ((flags & 0x2041u) != 0) {
            error = "ZIP entry uses unsupported encryption or patched-data flags."; entries.clear(); return false;
        }
        if (!range_ok(file_size, local_offset, 30)) {
            error = "ZIP local header is outside the archive."; entries.clear(); return false;
        }
        std::array<unsigned char, 30> local{};
        input.clear();
        input.seekg(static_cast<std::streamoff>(local_offset), std::ios::beg);
        input.read(reinterpret_cast<char*>(local.data()), static_cast<std::streamsize>(local.size()));
        if (!input || u32(std::vector<unsigned char>(local.begin(), local.end()), 0) != LOCAL) {
            error = "ZIP local file header is missing or malformed."; entries.clear(); return false;
        }
        const auto local_bytes = std::vector<unsigned char>(local.begin(), local.end());
        const auto local_flags = u16(local_bytes, 6);
        const auto local_method = u16(local_bytes, 8);
        const auto local_name_len = u16(local_bytes, 26);
        const auto local_extra_len = u16(local_bytes, 28);
        const auto data_offset = static_cast<std::size_t>(local_offset) + 30u +
            static_cast<std::size_t>(local_name_len) + static_cast<std::size_t>(local_extra_len);
        if (!range_ok(file_size, static_cast<std::size_t>(local_offset) + 30,
                      static_cast<std::size_t>(local_name_len) + local_extra_len) ||
            !range_ok(file_size, data_offset, compressed) || data_offset + compressed > central_offset ||
            local_name_len != name_len || local_flags != flags || local_method != method) {
            error = "ZIP local and central headers disagree."; entries.clear(); return false;
        }
        std::string local_name(local_name_len, '\0');
        input.read(local_name.data(), static_cast<std::streamsize>(local_name.size()));
        if (!input || local_name != name) {
            error = "ZIP local and central entry names disagree."; entries.clear(); return false;
        }
        ZipArchiveEntry item;
        item.info = {name, compressed, uncompressed, method, directory, symlink, encrypted};
        item.crc32 = crc;
        item.local_header_offset = local_offset;
        entries.push_back(std::move(item));
        p += record_size;
    }
    if (p != central.size()) { error = "ZIP central directory contains trailing or unparsed data."; entries.clear(); return false; }

    std::vector<ArchiveEntryInfo> metadata;
    metadata.reserve(entries.size());
    for (const auto& entry : entries) metadata.push_back(entry.info);
    if (!validate_archive_entries(metadata, error, limits)) { entries.clear(); return false; }
    return true;
}

} // namespace geode
