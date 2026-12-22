#include "geode/mod_api.hpp"

namespace {

bool reject_load(const geode::mod_api::Host* host) {
    return host && host->api_version == geode::mod_api::version && false;
}

void on_unload() {}

const geode::mod_api::Module module{
    sizeof(geode::mod_api::Module),
    &reject_load,
    &on_unload
};

} // namespace

extern "C" GEODE_MOD_EXPORT
const geode::mod_api::Module* geode_mod_init() {
    return &module;
}
