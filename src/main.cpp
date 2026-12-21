#include "geode/logger.hpp"
#include "geode/mod_manager.hpp"
#include "geode/version.hpp"

#include <iostream>

int main() {
    std::cout << "Geode - custom Geometry Dash mod loader project\n";
    std::cout << "Version: "
              << geode::version_major << '.'
              << geode::version_minor << '.'
              << geode::version_patch << "\n\n";

    geode::Logger::write(geode::LogLevel::info, "Starting development shell.");

    const geode::ModManager manager{"mods"};
    const auto mods = manager.discover();

    std::cout << "\nDiscovered mods: " << mods.size() << '\n';
    for (const auto& mod : mods) {
        std::cout << "- " << mod.name << " (" << mod.id << ") v"
                  << mod.version << '\n';
        if (!mod.description.empty()) {
            std::cout << "  " << mod.description << '\n';
        }
    }

    std::cout << "\nNote: this build only reads mod metadata. "
                 "It does not load executable mod code.\n";
    return 0;
}
