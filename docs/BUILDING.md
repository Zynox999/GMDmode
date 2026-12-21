# Building and using Geode on Windows

## Requirements

- Windows 10 or 11
- CMake 3.20 or newer
- A C++17 compiler (Visual Studio 2022 Build Tools with the Desktop development with C++ workload is recommended)

## Build and test

Open a terminal in the repository root and run:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

CTest runs the automated ModManager checks. GitHub Actions also builds and tests the project on Windows and Ubuntu when changes are pushed.

## Run

Run the executable from the repository root so its relative `mods` path resolves:

```powershell
.\build\Release\geode.exe help
.\build\Release\geode.exe list
.\build\Release\geode.exe info example.hello
.\build\Release\geode.exe enable example.hello
.\build\Release\geode.exe disable example.hello
```

## Add a catalog entry

1. Create a folder under `mods/`.
2. Add a `mod.ini` file inside it.
3. Set `id`, `name`, and `version`. Add an optional `description`.
4. Set `enabled=false` initially.

Example:

```ini
id=myname.my-mod
name=My Mod
version=1.0.0
description=My first catalog entry.
enabled=false
```

### Metadata validation

- A mod ID must contain a dot and may use letters, numbers, dots, underscores, and hyphens.
- An ID cannot begin or end with a dot or contain two dots next to each other.
- A version must have at least two numeric components separated by dots (for example, `1.0` or `1.0.2`). Pre-release labels are not supported yet.
- Mod IDs must be unique. Duplicate entries are skipped and a warning is written to the log.

## Metadata update safety

When the enable/disable command changes a manifest, Geode writes the updated content to a temporary sibling file first. It replaces the original only after the temporary write succeeds. If writing or replacement fails, the original manifest is not intentionally truncated, and the temporary file is cleaned up when possible.

## Current limitations

The enable/disable commands only update metadata. They do not load a DLL, execute code,
patch the game, or communicate with Geometry Dash. A real integration layer is a separate
future milestone and must be designed against a verified, compatible game/modding interface.
