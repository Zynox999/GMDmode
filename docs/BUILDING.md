# Building and using Geode

## Requirements

- Windows 10 or 11 for the desktop interface
- CMake 3.20 or newer
- A C++17 compiler (Visual Studio 2022 Build Tools with the Desktop development with C++ workload is recommended)

## Build on Windows

Open a terminal in the repository root and run:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Launch the desktop manager:

```powershell
.\build\Release\geode.exe
```

Run the application from the repository root so its relative `mods` directory resolves correctly.

## Desktop interface

The Windows application currently provides:

- A searchable list of discovered mod catalog entries
- Enabled/disabled status labels
- A details panel with name, ID, version, and description
- A button to change the metadata enabled flag
- A refresh button

This is an initial native Win32 interface. It is intentionally dependency-free; visual styling may vary slightly with the Windows theme.

## Build on Linux

Linux builds the command-line catalog tool:

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
./build/geode list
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

IDs must be unique and contain a dot. Versions must use numeric dotted components such as `1.0.0`.

## Current limitations

The enable/disable command and desktop interface only update metadata. They do not load a DLL, execute code,
patch the game, or communicate with Geometry Dash. A real integration layer is a separate
future milestone and must be designed against a verified, compatible game/modding interface.
