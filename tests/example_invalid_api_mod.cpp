#include "geode/mod_api.hpp"

namespace {

bool on_load(const geode::mod_api::Host*) { return true; }
void on_unload() {}

const geode::mod_api::Module module{
    1, // Deliberately smaller than the required v1 structure.
    &on_load,
    &on_unload
};

} // namespace

extern "C" GEODE_MOD_EXPORT
const geode::mod_api::Module* geode_mod_init() {
    return &module;
}
