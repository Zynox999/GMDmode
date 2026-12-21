#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace geode {

struct CatalogEntry {
    std::string id;
    std::string name;
    std::string version;
    std::string author;
    std::string description;
    std::string package_url;
    std::string sha256;
};

class CatalogManager {
public:
    explicit CatalogManager(std::filesystem::path index_file);
    [[nodiscard]] std::vector<CatalogEntry> load() const;

private:
    std::filesystem::path index_file_;
};

} // namespace geode
