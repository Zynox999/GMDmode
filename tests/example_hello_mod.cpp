#include "geode/mod_api.hpp"

namespace {

bool on_load(const geode::mod_api::Host* host) {
    if (!host || host->api_version != geode::mod_api::version || !host->log) {
        return false;
    }

    host->log(geode::mod_api::LogLevel::info,
              "Hello from the example.hello test module!");
    return true;
}

void on_unload() {
    // The test module has no resources to release.
}

const geode::mod_api::Module module{
    sizeof(geode::mod_api::Module),
    &on_load,
    &on_unload
};

} // namespace

extern "C" GEODE_MOD_EXPORT
const geode::mod_api::Module* geode_mod_init() {
    return &module;
}
