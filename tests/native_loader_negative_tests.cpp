#include "geode/logger.hpp"
#include "geode/mod_info.hpp"
#include "geode/native_mod_loader.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void progress(const char* message) {
    std::cerr << "[NativeLoaderTests] " << message << std::endl;
}

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

geode::ModInfo make_mod(const std::filesystem::path& directory,
                        const std::string& id, bool enabled = true) {
    geode::ModInfo mod;
    mod.id = id;
    mod.name = id;
    mod.version = "1.0.0";
    mod.directory = directory.string();
    mod.enabled = enabled;
    return mod;
}

void copy_fixture(const std::filesystem::path& source,
                  const std::filesystem::path& destination) {
    std::filesystem::create_directories(destination.parent_path());
    require(std::filesystem::is_regular_file(source),
            "A native test fixture DLL was not built: " + source.string());
    std::filesystem::copy_file(
        source, destination, std::filesystem::copy_options::overwrite_existing);
}

} // namespace

int main(int argc, char** argv) {
    const auto root = std::filesystem::temp_directory_path() /
                      "gmdmode_native_loader_tests";
    try {
        require(argc == 5, "NativeLoaderTests expects success, reject, invalid API, and missing-entry DLL paths.");
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);
        geode::NativeModLoader loader;

        progress("checking disabled module");
        const auto disabled_dir = root / "disabled";
        copy_fixture(argv[1], disabled_dir / "bin" / "disabled.mod.dll");
        auto disabled = make_mod(disabled_dir, "disabled.mod", false);
        require(!loader.load(disabled), "A disabled module must not load.");
        require(!loader.is_loaded(disabled.id),
                "A disabled module must not be registered as loaded.");

        progress("checking missing DLL");
        auto missing = make_mod(root / "missing", "missing.mod");
        require(!loader.load(missing), "A missing module DLL must be rejected.");
        require(!loader.is_loaded(missing.id),
                "A missing module must not be registered as loaded.");

        progress("checking invalid DLL image");
        const auto invalid_dir = root / "invalid";
        const auto invalid_dll = invalid_dir / "bin" / "invalid.mod.dll";
        std::filesystem::create_directories(invalid_dll.parent_path());
        {
            std::ofstream output(invalid_dll, std::ios::binary);
            output << "not a Windows DLL";
        }
        auto invalid = make_mod(invalid_dir, "invalid.mod");
        require(!loader.load(invalid), "An invalid DLL image must be rejected.");
        require(!loader.is_loaded(invalid.id),
                "An invalid DLL image must not be registered as loaded.");

        progress("checking malformed PE header");
        const auto malformed_dir = root / "malformed";
        const auto malformed_dll = malformed_dir / "bin" / "malformed.mod.dll";
        std::filesystem::create_directories(malformed_dll.parent_path());
        {
            std::array<unsigned char, 64> header{};
            header[0] = 'M';
            header[1] = 'Z';
            // Point the PE header beyond the end of this deliberately short file.
            header[0x3c] = 0x80;
            std::ofstream output(malformed_dll, std::ios::binary);
            output.write(reinterpret_cast<const char*>(header.data()),
                         static_cast<std::streamsize>(header.size()));
        }
        auto malformed = make_mod(malformed_dir, "malformed.mod");
        require(!loader.load(malformed),
                "A PE header outside the file must be rejected.");
        require(!loader.is_loaded(malformed.id),
                "A malformed PE image must not be registered as loaded.");

        progress("checking truncated DOS header");
        const auto truncated_dir = root / "truncated";
        const auto truncated_dll = truncated_dir / "bin" / "truncated.mod.dll";
        std::filesystem::create_directories(truncated_dll.parent_path());
        {
            const std::array<unsigned char, 2> header{{'M', 'Z'}};
            std::ofstream output(truncated_dll, std::ios::binary);
            output.write(reinterpret_cast<const char*>(header.data()),
                         static_cast<std::streamsize>(header.size()));
        }
        auto truncated = make_mod(truncated_dir, "truncated.mod");
        require(!loader.load(truncated),
                "A truncated DOS header must be rejected.");
        require(!loader.is_loaded(truncated.id),
                "A truncated PE image must not be registered as loaded.");

        progress("checking module initialization rejection");
        const auto reject_dir = root / "reject";
        copy_fixture(argv[2], reject_dir / "bin" / "reject.mod.dll");
        auto reject = make_mod(reject_dir, "reject.mod");
        require(!loader.load(reject), "A module that rejects initialization must fail to load.");
        require(!loader.is_loaded(reject.id),
                "A module that rejects initialization must not remain registered.");

        progress("checking invalid module API structure");
        const auto invalid_api_dir = root / "invalid-api";
        copy_fixture(argv[3], invalid_api_dir / "bin" / "invalid.api.dll");
        auto invalid_api = make_mod(invalid_api_dir, "invalid.api");
        require(!loader.load(invalid_api),
                "A module with an undersized API structure must be rejected.");
        require(!loader.is_loaded(invalid_api.id),
                "A module with an invalid API structure must not be registered.");

        progress("checking missing entry point");
        const auto missing_entry_dir = root / "missing-entry";
        copy_fixture(argv[4], missing_entry_dir / "bin" / "missing.entry.dll");
        auto missing_entry = make_mod(missing_entry_dir, "missing.entry");
        require(!loader.load(missing_entry),
                "A DLL without geode_mod_init must be rejected.");
        require(!loader.is_loaded(missing_entry.id),
                "A DLL without the required entry point must not be registered.");

        progress("checking successful module load");
        const auto success_dir = root / "success";
        copy_fixture(argv[1], success_dir / "bin" / "success.mod.dll");
        auto success = make_mod(success_dir, "success.mod");
        require(loader.load(success), "A valid native module should load.");
        require(loader.is_loaded(success.id), "A loaded module should be registered.");

        progress("checking repeated load");
        require(loader.load(success), "Loading an already-loaded module should be idempotent.");

        progress("checking unload");
        require(loader.unload(success.id), "A loaded module should unload.");
        require(!loader.is_loaded(success.id),
                "An unloaded module must no longer be registered.");

        progress("checking repeated unload");
        require(!loader.unload(success.id),
                "A second unload must report that the module is not loaded.");

        progress("cleaning temporary files");
        std::filesystem::remove_all(root);
        std::cout << "All native loader lifecycle tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
        std::cerr << "Native loader test failure: " << error.what() << '\n';
        return 1;
    }
}
