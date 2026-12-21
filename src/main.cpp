#include "geode/logger.hpp"
#include "geode/mod_manager.hpp"
#include "geode/version.hpp"

#include <algorithm>
#include <iostream>
#include <string>

namespace {

void print_usage() {
    std::cout
        << "Geode mod catalog (metadata manager)\n\n"
        << "Commands:\n"
        << "  geode list                 List discovered mods\n"
        << "  geode info <mod-id>        Show mod details\n"
        << "  geode enable <mod-id>      Mark a mod as enabled\n"
        << "  geode disable <mod-id>     Mark a mod as disabled\n"
        << "  geode help                 Show this help\n";
}

} // namespace

int main(int argc, char* argv[]) {
    std::cout << "Geode " << geode::version_major << '.'
              << geode::version_minor << '.'
              << geode::version_patch << "\n";

    const geode::ModManager manager{"mods"};
    const std::string command = argc > 1 ? argv[1] : "list";

    if (command == "help" || command == "--help" || command == "-h") {
        print_usage();
        return 0;
    }

    if (command == "list") {
        const auto mods = manager.discover();
        std::cout << "Found " << mods.size() << " mod(s).\n";
        for (const auto& mod : mods) {
            std::cout << (mod.enabled ? "[ON]  " : "[OFF] ")
                      << mod.name << " (" << mod.id << ") v"
                      << mod.version << '\n';
        }
        std::cout << "\nEnabled state is metadata only; mod code is not executed.\n";
        return 0;
    }

    if (command == "info") {
        if (argc < 3) {
            std::cerr << "Missing mod ID. Example: geode info example.hello\n";
            return 2;
        }
        const auto mods = manager.discover();
        const auto found = std::find_if(mods.begin(), mods.end(),
            [&](const geode::ModInfo& mod) { return mod.id == argv[2]; });
        if (found == mods.end()) {
            std::cerr << "Mod not found: " << argv[2] << '\n';
            return 1;
        }
        std::cout << "Name: " << found->name << '\n'
                  << "ID: " << found->id << '\n'
                  << "Version: " << found->version << '\n'
                  << "Status: " << (found->enabled ? "enabled" : "disabled") << '\n'
                  << "Directory: " << found->directory << '\n'
                  << "Description: " << found->description << '\n';
        return 0;
    }

    if (command == "enable" || command == "disable") {
        if (argc < 3) {
            std::cerr << "Missing mod ID.\n";
            return 2;
        }
        const bool enabled = command == "enable";
        if (!manager.set_enabled(argv[2], enabled)) {
            std::cerr << "Could not update mod. Check the ID and file permissions.\n";
            return 1;
        }
        geode::Logger::write(geode::LogLevel::info,
            std::string("Mod ") + argv[2] +
            (enabled ? " marked as enabled." : " marked as disabled."));
        return 0;
    }

    std::cerr << "Unknown command: " << command << "\n\n";
    print_usage();
    return 2;
}
