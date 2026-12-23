# Native Mod API (v1)

GMDmode includes an initial Windows DLL loader. It is a development foundation,
not a Geometry Dash integration or a security sandbox.

**Important compatibility boundary:** this API belongs to GMDmode. The loader
loads modules into the GMDmode process, not into Geometry Dash. It does not
provide Geometry Dash or Cocos2d bindings, game hooks, or access to game
internals. A DLL passing the GMDmode lifecycle test is not thereby a Geometry
Dash mod.

## Package layout

Each native mod uses this layout:

```text
mods/
  example.hello/
    mod.ini
    bin/
      example.hello.dll
```

The DLL filename must match the mod ID. Only enabled mods may be loaded.

## Entry point

A native module exports:

```cpp
extern "C" GEODE_MOD_EXPORT
const geode::mod_api::Module* geode_mod_init();
```

The entry point returns a pointer to a static `Module` structure. Its
`struct_size` must be at least `sizeof(geode::mod_api::Module)`, and both
callbacks must be present.

## Host API

The host passes a `Host` structure to `on_load`. Version 1 exposes the API
version and a logging callback. A module should reject unsupported API versions.

## Loader behavior

- Loads `mods/<id>/bin/<id>.dll` on Windows.
- Resolves the exported `geode_mod_init` function.
- Validates the returned structure and required callbacks.
- Calls `on_load`; if it fails, the DLL is immediately released.
- Calls `on_unload` before releasing a loaded DLL.
- Uses restricted Windows DLL dependency search flags.
- The desktop UI loads enabled modules once during initial list discovery.
- The Enable button saves the enabled state and attempts to load the module.
  If loading fails, it rolls the enabled state back to disabled.
- The Disable button unloads a loaded module before saving the disabled state.
  If metadata saving fails, it attempts to restore the loaded state.
- The UI displays whether the selected module is loaded in the GMDmode process.

## ABI and trust

- Do not pass STL containers, `std::string`, C++ classes, or exceptions across
  the host/module boundary.
- Do not allow exceptions to escape exported functions or callbacks.
- Native modules execute with the same permissions as GMDmode. They are not
  sandboxed. Only load DLLs from sources you trust.
- Unloading is safe only after the module has stopped its own threads and
  callbacks. The current loader does not yet manage module-owned threads.

## Current limitations

The loader is Windows-only. The current host API exposes logging but no
Geometry Dash or Cocos2d functionality. It does not integrate with Geometry
Dash and does not claim compatibility with Geode packages. A successful
GMDmode module load proves only that the GMDmode module lifecycle succeeded.

## Native loader test

On Windows, the CMake test build also compiles a small module named
`example.hello.dll`. The test copies it into a temporary mod directory,
loads it through `NativeModLoader`, checks its registered state, and unloads it.
The module writes a message through the host logging callback when loaded.

Run the test suite with:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The native DLL lifecycle test runs on Windows and includes valid, rejecting,
malformed-image, invalid-API, and missing-entry-point fixtures. Other platforms continue to run the
portable mod-manager tests; native DLL loading is Windows-only at this stage.

See [Geometry Dash Integration Boundary](INTEGRATION.md) for the researched
platform context, current support matrix, and proposed game-integration tests.
