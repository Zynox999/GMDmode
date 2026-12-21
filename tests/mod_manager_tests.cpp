#include "geode/mod_manager.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void write_file(const std::filesystem::path& path, const std::string& content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path);
    if (!output) throw std::runtime_error("Could not create test manifest.");
    output << content;
}

void test_discovery_and_metadata(const std::filesystem::path& root) {
    const auto mod_dir = root / "example";
    write_file(mod_dir / "mod.ini",
        "# Example mod\n"
        "id = example.hello\n"
        "name = Hello Mod\n"
        "version = 1.2.3\n"
        "description = A test mod\n"
        "enabled = true\n");

    geode::ModManager manager(root);
    const auto mods = manager.discover();

    require(mods.size() == 1, "Discovery should find one valid mod.");
    require(mods[0].id == "example.hello", "Mod ID was not parsed.");
    require(mods[0].name == "Hello Mod", "Mod name was not parsed.");
    require(mods[0].version == "1.2.3", "Mod version was not parsed.");
    require(mods[0].description == "A test mod", "Mod description was not parsed.");
    require(mods[0].enabled, "Enabled state should be true.");
}

void test_enable_and_disable(const std::filesystem::path& root) {
    const auto mod_dir = root / "toggle";
    write_file(mod_dir / "mod.ini",
        "id=example.toggle\n"
        "name=Toggle Mod\n"
        "version=1.0.0\n"
        "enabled=false\n");

    geode::ModManager manager(root);
    require(manager.set_enabled("example.toggle", true), "Enabling the mod should succeed.");
    auto mods = manager.discover();
    require(mods.size() == 1 && mods[0].enabled, "Enabled state should be saved.");

    require(manager.set_enabled("example.toggle", false), "Disabling the mod should succeed.");
    mods = manager.discover();
    require(mods.size() == 1 && !mods[0].enabled, "Disabled state should be saved.");
}

void test_missing_and_invalid_mods(const std::filesystem::path& root) {
    write_file(root / "invalid" / "mod.ini",
        "id=example.invalid\n"
        "name=Missing Version\n");

    geode::ModManager manager(root);
    require(manager.discover().empty(), "Incomplete metadata should be skipped.");
    require(!manager.set_enabled("does.not.exist", true),
            "Updating an unknown mod should fail.");
}

} // namespace

int main() {
    const auto root = std::filesystem::temp_directory_path() / "geode_mod_manager_tests";
    try {
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);

        test_discovery_and_metadata(root / "discovery");
        test_enable_and_disable(root / "toggle");
        test_missing_and_invalid_mods(root / "invalid");

        std::filesystem::remove_all(root);
        std::cout << "All ModManager tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
