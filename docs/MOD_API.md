# Native Mod API (v1)

GMDmode includes an initial Windows DLL loader. It is a development foundation,
not yet a Geometry Dash integration or a security sandbox.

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

## ABI and trust

- Do not pass STL containers, `std::string`, C++ classes, or exceptions across
  the host/module boundary.
- Do not allow exceptions to escape exported functions or callbacks.
- Native modules execute with the same permissions as GMDmode. They are not
  sandboxed. Only load DLLs from sources you trust.
- Unloading is safe only after the module has stopped its own threads and
  callbacks. The current loader does not yet manage module-owned threads.

## Current limitations

The loader is an initial Windows-only implementation. It is not yet connected
to the GUI's Enable/Disable button, does not automatically load every enabled
mod at startup, and does not integrate with Geometry Dash. Those are later
steps after a dedicated test DLL verifies the loader lifecycle.
