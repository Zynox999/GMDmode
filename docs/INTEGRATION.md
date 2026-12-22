# Geometry Dash Integration Boundary

## Purpose

This document separates features that are implemented in GMDmode from possible
future Geometry Dash integration. A successful build of GMDmode or a successful
load of one of its test DLLs is not evidence that a module works inside the game.

## What works today

- GMDmode is an early-stage Windows mod-manager and package-installation
  prototype. The Linux build is currently a command-line catalog tool.
- The native module interface in `docs/MOD_API.md` is GMDmode's own host API.
- On Windows, `NativeModLoader` loads a trusted DLL into the **GMDmode process**.
- The current module API exposes only a version number and a logging callback.
  It does not expose Geometry Dash or Cocos2d classes, game hooks, or game data.
- No game-facing loader, Geometry Dash runtime adapter, or iOS application
  integration is implemented.

## External ecosystem findings

The Geode project describes itself as a Geometry Dash mod loader and SDK, with
game-specific bindings and a framework for mod development:
https://github.com/geode-sdk/geode

Geode's mod configuration documentation identifies platform-specific game
version fields for Windows, macOS, Android, and iOS:
https://docs.geode-sdk.org/mods/configuring/

The Geode changelog describes JIT-less iOS support beginning with Geode 4.6.0
for iOS 26 beta and above, with platform-specific requirements:
https://github.com/geode-sdk/geode/blob/main/CHANGELOG.md

These are capabilities and requirements of **Geode**, not GMDmode. They do not
make GMDmode's current DLL API compatible with Geometry Dash or with Geode mods.
They must be rechecked against the upstream documentation when implementation
planning resumes.

## Compatibility rules

1. Label current native modules as **GMDmode-process modules**, not Geometry
   Dash mods.
2. Do not claim support for a game version or platform until a reproducible
   test has passed on that exact platform and game version.
3. Keep package management and catalog features usable without game integration.
4. Do not treat a successful compile, package download, or DLL load in the
   manager as a game compatibility test.
5. Treat native modules as trusted code. The current API is not a sandbox.
6. Keep any future game-facing adapter separate from the current manager API.
   Define its ABI, platform requirements, lifecycle, and failure behavior before
   implementation.
7. Do not promise that GMDmode can load existing Geode packages. Package
   metadata, binary formats, APIs, and platform requirements must be assessed
   independently before any interoperability claim.

## Proposed integration test plan

Game integration remains **not implemented** until all applicable checks pass:

- Record the exact Geometry Dash version, operating system, architecture,
  toolchain, and integration SDK version for every test.
- Verify the adapter's documented initialization and shutdown lifecycle.
- Verify that manager-only functions still work when the game or adapter is
  unavailable.
- Test installation, update, disable, and removal without leaving partial files.
- Verify that unsupported game versions and platforms are rejected clearly.
- Test alongside the supported baseline game setup and check for startup
  failures, crashes, and conflicts.
- Publish the test result and supported-version matrix; do not infer support
  for untested versions.

## Current support matrix

| Area | Current status |
|---|---|
| Windows manager UI | Implemented prototype |
| Linux command-line manager | Build/test prototype |
| GMDmode native DLL API | Windows; loads into GMDmode process |
| Geometry Dash runtime integration | Not implemented |
| Geode package compatibility | Not implemented or verified |
| Android/iOS GMDmode integration | Not implemented |

## Decision before game-facing implementation

First choose whether GMDmode will remain a standalone manager, provide a
carefully scoped package-management companion for an existing mod framework,
or develop a separate game-facing adapter. Each choice has different
compatibility and maintenance requirements. No game-facing loader should be
started until the target platform and integration contract are explicitly
chosen and can be tested reproducibly.
