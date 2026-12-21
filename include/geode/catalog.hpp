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
};

class CatalogManager {
public:
    explicit CatalogManager(std::filesystem::path index_file);
    [[nodiscard]] std::vector<CatalogEntry> load() const;

private:
    std::filesystem::path index_file_;
};

} // namespace geode
