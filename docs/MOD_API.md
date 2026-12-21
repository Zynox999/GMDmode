# Native Mod API (v1)

GMDmode currently reads mod metadata and manages enabled states. It does **not**
load native code yet. This document defines the first host/mod boundary before
a dynamic library loader is implemented.

## Planned package layout

Each mod will have its own directory:

```text
mods/
  example.hello/
    mod.ini
    bin/
      example.hello.dll
```

The exact binary location and platform-specific extension will be finalized
when the native loader is implemented.

## Entry point

A native module exports one function:

```cpp
extern "C" GEODE_MOD_EXPORT
const geode::mod_api::Module* geode_mod_init();
```

The entry point returns a pointer to a static `Module` structure. The structure
contains its size and callbacks for loading and unloading.

## Host API

The host passes a `Host` structure to `on_load`. Version 1 exposes:
- `api_version`: the host API version.
- `log`: a host-provided logging callback.

A module must check the API version and return `false` if it cannot work with
the supplied version.

## ABI and safety rules

- The boundary uses plain C-compatible data, pointers, fixed-width integers,
  and function pointers.
- Do not pass STL containers, `std::string`, C++ classes, or exceptions across
  the boundary.
- A module must not let a C++ exception escape an exported function or callback.
- The host must validate the returned pointer, structure size, metadata, and
  callbacks before calling them.
- Native modules execute code with the same permissions as GMDmode. Only load
  modules the user trusts.
- Unloading is only safe after the host has stopped all callbacks and threads
  owned by that module.

## Current status

This is an API contract only. The dynamic library loader, dependency handling,
game integration, and actual mod execution are not implemented yet.
