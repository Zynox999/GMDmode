#include "geode/mod_manager.hpp"

#include "geode/logger.hpp"

#include <fstream>
#include <string>
#include <system_error>
#include <utility>

namespace geode {
namespace {

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

} // namespace

ModManager::ModManager(std::filesystem::path mods_directory)
    : mods_directory_(std::move(mods_directory)) {}

std::vector<ModInfo> ModManager::discover() const {
    std::vector<ModInfo> mods;
    std::error_code error;

    if (!std::filesystem::exists(mods_directory_, error)) {
        Logger::write(LogLevel::warning, "Mods directory does not exist yet.");
        return mods;
    }

    for (const auto& entry :
         std::filesystem::directory_iterator(mods_directory_, error)) {
        if (error) {
            Logger::write(LogLevel::error, "Could not read the mods directory.");
            break;
        }
        if (!entry.is_directory()) continue;

        const auto manifest = entry.path() / "mod.ini";
        if (!std::filesystem::is_regular_file(manifest, error)) continue;

        std::ifstream input(manifest);
        if (!input) {
            Logger::write(LogLevel::warning, "Could not open a mod.ini file.");
            continue;
        }

        ModInfo info;
        info.directory = entry.path().string();
        std::string line;
        while (std::getline(input, line)) {
            line = trim(line);
            if (line.empty() || line.front() == '#' || line.front() == ';') continue;

            const auto separator = line.find('=');
            if (separator == std::string::npos) continue;

            const auto key = trim(line.substr(0, separator));
            const auto value = trim(line.substr(separator + 1));
            if (key == "id") info.id = value;
            else if (key == "name") info.name = value;
            else if (key == "version") info.version = value;
            else if (key == "description") info.description = value;
        }

        if (info.id.empty() || info.name.empty() || info.version.empty()) {
            Logger::write(LogLevel::warning,
                          "Skipped a mod with incomplete metadata: " + entry.path().filename().string());
            continue;
        }

        mods.push_back(std::move(info));
    }

    return mods;
}

} // namespace geode
