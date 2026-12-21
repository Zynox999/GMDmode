#pragma once

#include "geode/mod_api.hpp"
#include "geode/mod_info.hpp"

#include <string>
#include <unordered_map>

namespace geode {

// Loads trusted, enabled Windows modules from mods/<id>/bin/<id>.dll.
// Native modules run with the same permissions as this application.
class NativeModLoader {
public:
    NativeModLoader() = default;
    ~NativeModLoader();

    NativeModLoader(const NativeModLoader&) = delete;
    NativeModLoader& operator=(const NativeModLoader&) = delete;

    [[nodiscard]] bool load(const ModInfo& mod);
    [[nodiscard]] bool unload(const std::string& id);
    void unload_all();

    [[nodiscard]] bool is_loaded(const std::string& id) const;

private:
    struct LoadedModule {
        void* library = nullptr;
        const mod_api::Module* module = nullptr;
    };

    std::unordered_map<std::string, LoadedModule> loaded_;
};

} // namespace geode
