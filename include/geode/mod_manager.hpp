#pragma once

#include "geode/mod_info.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace geode {

class ModManager {
public:
    explicit ModManager(std::filesystem::path mods_directory);

    // Reads metadata files only. It does not load or execute mod code.
    [[nodiscard]] std::vector<ModInfo> discover() const;

    // Changes the enabled flag in a mod's mod.ini file.
    [[nodiscard]] bool set_enabled(const std::string& id, bool enabled) const;

    // Installs a validated mod folder without overwriting an existing mod.
    [[nodiscard]] bool install_from_directory(const std::filesystem::path& source) const;

    // Removes an installed mod directory after validating its location.
    [[nodiscard]] bool remove_mod(const std::string& id) const;

private:
    std::filesystem::path mods_directory_;
};

} // namespace geode
