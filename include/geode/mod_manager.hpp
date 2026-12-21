#pragma once

#include "geode/mod_info.hpp"

#include <filesystem>
#include <vector>

namespace geode {

class ModManager {
public:
    explicit ModManager(std::filesystem::path mods_directory);

    // Reads metadata files only. It does not load or execute mod code.
    [[nodiscard]] std::vector<ModInfo> discover() const;

private:
    std::filesystem::path mods_directory_;
};

} // namespace geode
