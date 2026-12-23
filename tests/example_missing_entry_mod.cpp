// Deliberately exports no geode_mod_init entry point.
extern "C" __declspec(dllexport) int gmdmode_unrelated_export() {
    return 7;
}
