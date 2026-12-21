#include "geode/catalog.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <unordered_set>
#include <utility>

namespace geode {
namespace {

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

bool valid_id(const std::string& id) {
    if (id.empty() || id.front() == '.' || id.back() == '.' ||
        id.find('.') == std::string::npos) return false;
    bool previous_dot = false;
    for (const unsigned char c : id) {
        const bool allowed = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == '.';
        if (!allowed || (c == '.' && previous_dot)) return false;
        previous_dot = c == '.';
    }
    return true;
}

bool valid_version(const std::string& version) {
    if (version.empty()) return false;
    bool digit = false;
    std::size_t dots = 0;
    for (const unsigned char c : version) {
        if (c >= '0' && c <= '9') digit = true;
        else if (c == '.' && digit) { ++dots; digit = false; }
        else return false;
    }
    return digit && dots >= 1;
}

bool valid_package_metadata(const CatalogEntry& entry) {
    if (entry.package_url.empty() && entry.sha256.empty()) return true;
    if (entry.package_url.rfind("https://", 0) != 0 || entry.sha256.size() != 64) {
        return false;
    }
    for (const unsigned char c : entry.sha256) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}

} // namespace

CatalogManager::CatalogManager(std::filesystem::path index_file)
    : index_file_(std::move(index_file)) {}

std::vector<CatalogEntry> CatalogManager::load() const {
    std::vector<CatalogEntry> entries;
    std::unordered_set<std::string> ids;
    std::ifstream input(index_file_);
    if (!input) return entries;

    CatalogEntry current;
    bool in_entry = false;
    auto finish_entry = [&]() {
        if (!in_entry) return;
        if (valid_id(current.id) && !current.name.empty() &&
            valid_version(current.version) && !current.author.empty() &&
            valid_package_metadata(current) && ids.insert(current.id).second) {
            entries.push_back(current);
        }
        current = {};
        in_entry = false;
    };

    std::string line;
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        if (line == "[mod]") {
            finish_entry();
            in_entry = true;
            continue;
        }
        if (!in_entry) continue;
        const auto separator = line.find('=');
        if (separator == std::string::npos) continue;
        const auto key = trim(line.substr(0, separator));
        const auto value = trim(line.substr(separator + 1));
        if (key == "id") current.id = value;
        else if (key == "name") current.name = value;
        else if (key == "version") current.version = value;
        else if (key == "author") current.author = value;
        else if (key == "description") current.description = value;
        else if (key == "package_url") current.package_url = value;
        else if (key == "sha256") current.sha256 = value;
    }
    if (!input.bad()) finish_entry();
    return entries;
}

} // namespace geode
