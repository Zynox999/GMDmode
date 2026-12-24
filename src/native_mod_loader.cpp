#include "geode/native_mod_loader.hpp"

#include "geode/logger.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace geode {
namespace {

void host_log(mod_api::LogLevel level, const char* message) {
    if (!message) return;
    LogLevel host_level = LogLevel::info;
    if (level == mod_api::LogLevel::warning) host_level = LogLevel::warning;
    else if (level == mod_api::LogLevel::error) host_level = LogLevel::error;
    Logger::write(host_level, std::string("[mod] ") + message);
}

#ifdef _WIN32
bool has_pe_signature(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    std::array<unsigned char, 64> dos_header{};
    input.read(reinterpret_cast<char*>(dos_header.data()),
               static_cast<std::streamsize>(dos_header.size()));
    if (input.gcount() != static_cast<std::streamsize>(dos_header.size()) ||
        dos_header[0] != 'M' || dos_header[1] != 'Z') return false;
    const std::uint32_t pe_offset =
        static_cast<std::uint32_t>(dos_header[0x3c]) |
        (static_cast<std::uint32_t>(dos_header[0x3d]) << 8) |
        (static_cast<std::uint32_t>(dos_header[0x3e]) << 16) |
        (static_cast<std::uint32_t>(dos_header[0x3f]) << 24);
    std::error_code error;
    const auto file_size = std::filesystem::file_size(path, error);
    if (error || file_size < 4 || pe_offset > file_size - 4) return false;
    input.seekg(static_cast<std::streamoff>(pe_offset), std::ios::beg);
    std::array<unsigned char, 4> signature{};
    input.read(reinterpret_cast<char*>(signature.data()),
               static_cast<std::streamsize>(signature.size()));
    return input.gcount() == static_cast<std::streamsize>(signature.size()) &&
           signature[0] == 'P' && signature[1] == 'E' &&
           signature[2] == 0 && signature[3] == 0;
}
#endif

} // namespace

NativeModLoader::~NativeModLoader() {
    unload_all();
}

bool NativeModLoader::load(const ModInfo& mod) {
    if (!mod.enabled || mod.id.empty()) {
        Logger::write(LogLevel::warning, "Refusing to load a disabled or unidentified mod.");
        return false;
    }
    if (is_loaded(mod.id)) return true;

#ifdef _WIN32
    const std::filesystem::path mod_directory =
        std::filesystem::path(mod.directory).lexically_normal();
    const std::filesystem::path library_path =
        (mod_directory / "bin" / (mod.id + ".dll")).lexically_normal();

    std::error_code error;
    if (!std::filesystem::is_regular_file(library_path, error) || error) {
        Logger::write(LogLevel::warning, "Native mod DLL was not found: " + mod.id);
        return false;
    }

    // Reject obviously malformed files before asking Windows to map them.
    if (!has_pe_signature(library_path)) {
        Logger::write(LogLevel::error, "Native mod is not a valid PE image: " + mod.id);
        return false;
    }

    // Restrict dependency lookup to the DLL's directory and standard safe locations.
    HMODULE library = LoadLibraryExW(
        library_path.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!library) {
        const DWORD error = GetLastError();
        Logger::write(LogLevel::error,
            "Windows could not load mod DLL '" + library_path.string() +
            "' (error " + std::to_string(error) + "): " + mod.id);
        return false;
    }

    const auto entry = reinterpret_cast<mod_api::EntryPoint>(
        GetProcAddress(library, "geode_mod_init"));
    if (!entry) {
        const DWORD error = GetLastError();
        Logger::write(LogLevel::error,
            "Could not find mod entry point geode_mod_init in '" +
            library_path.string() + "' (error " + std::to_string(error) +
            "): " + mod.id);
        FreeLibrary(library);
        return false;
    }

    const mod_api::Module* module = nullptr;
    try {
        module = entry();
    } catch (...) {
        Logger::write(LogLevel::error, "Mod entry point threw an exception: " + mod.id);
        FreeLibrary(library);
        return false;
    }

    if (!module || module->struct_size < sizeof(mod_api::Module) ||
        !module->on_load || !module->on_unload) {
        Logger::write(LogLevel::error, "Mod returned an invalid API structure: " + mod.id);
        FreeLibrary(library);
        return false;
    }

    const mod_api::Host host{mod_api::version, &host_log};
    bool started = false;
    try {
        started = module->on_load(&host);
    } catch (...) {
        Logger::write(LogLevel::error, "Mod on_load threw an exception: " + mod.id);
    }

    if (!started) {
        FreeLibrary(library);
        Logger::write(LogLevel::warning, "Mod declined to load: " + mod.id);
        return false;
    }

    loaded_.emplace(mod.id, LoadedModule{library, module});
    Logger::write(LogLevel::info, "Loaded native mod: " + mod.id);
    return true;
#else
    (void)mod;
    Logger::write(LogLevel::warning, "Native DLL loading is available on Windows only.");
    return false;
#endif
}

bool NativeModLoader::unload(const std::string& id) {
    const auto found = loaded_.find(id);
    if (found == loaded_.end()) return false;

#ifdef _WIN32
    try {
        found->second.module->on_unload();
    } catch (...) {
        Logger::write(LogLevel::error, "Mod on_unload threw an exception: " + id);
    }
    if (found->second.library) {
        FreeLibrary(static_cast<HMODULE>(found->second.library));
    }
#endif

    loaded_.erase(found);
    Logger::write(LogLevel::info, "Unloaded native mod: " + id);
    return true;
}

void NativeModLoader::unload_all() {
    while (!loaded_.empty()) {
        unload(loaded_.begin()->first);
    }
}

bool NativeModLoader::is_loaded(const std::string& id) const {
    return loaded_.find(id) != loaded_.end();
}

} // namespace geode
