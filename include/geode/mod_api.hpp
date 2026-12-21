#pragma once

#include <cstdint>

#if defined(_WIN32)
    #if defined(GEODE_MOD_BUILD)
        #define GEODE_MOD_EXPORT __declspec(dllexport)
    #else
        #define GEODE_MOD_EXPORT __declspec(dllimport)
    #endif
#else
    #define GEODE_MOD_EXPORT __attribute__((visibility("default")))
#endif

// Stable C-compatible boundary between GMDmode and native mods.
// Do not place std::string, STL containers, exceptions, or C++ classes here.
namespace geode::mod_api {

inline constexpr std::uint32_t version = 1;

enum class LogLevel : std::uint32_t {
    info = 0,
    warning = 1,
    error = 2
};

struct Host {
    std::uint32_t api_version;
    void (*log)(LogLevel level, const char* message);
};

struct Metadata {
    std::uint32_t struct_size;
    const char* id;
    const char* name;
    const char* version;
};

struct Module {
    std::uint32_t struct_size;
    bool (*on_load)(const Host* host);
    void (*on_unload)();
};

using EntryPoint = const Module* (*)();

} // namespace geode::mod_api

// Every native GMDmode module must export this function.
extern "C" GEODE_MOD_EXPORT
const geode::mod_api::Module* geode_mod_init();
