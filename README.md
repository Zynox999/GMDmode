# GMDmode

A custom Geometry Dash mod-loader project for Windows, written in C++17.

## Current status

The project currently contains an early development shell and a metadata manager:

- Native Windows desktop interface with a searchable mod list
- Mod details and enable/disable controls
- CMake-based C++17 project
- Console interface retained on non-Windows platforms
- Mod metadata validation and duplicate ID detection
- Safer metadata updates using a temporary file and replacement
- Automated ModManager tests with CTest
- GitHub Actions build and test workflow

**Important:** this is not yet a working Geometry Dash mod loader. The Windows interface can browse catalog entries and change the `enabled` value in each `mod.ini` file. It does not load DLLs, execute mod code, or integrate with Geometry Dash.

## Build on Windows

Requirements:

- CMake 3.20+
- A C++17 compiler (Visual Studio 2022 Build Tools with the Desktop development with C++ workload is recommended)

From the repository root:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Launch the desktop manager:

```powershell
.\build\Release\geode.exe
```

Run it from the repository root so the program can find the `mods` directory.

## Build on Linux

Linux currently builds the command-line catalog tool:

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
./build/geode list
```

## Mod metadata

Each mod gets its own folder under `mods/` and a `mod.ini` file:

```ini
id=example.hello
name=Hello Example
version=1.0.0
description=An example mod entry.
enabled=false
```

Validation rules:

- IDs must contain at least one dot and use only letters, numbers, dots, underscores, and hyphens.
- IDs cannot start or end with a dot or contain consecutive dots.
- Versions must contain at least two numeric components separated by dots, for example `1.0` or `1.2.3`.
- IDs must be unique. Duplicate entries are skipped with a warning.

The `enabled` field is a catalog flag only at this stage.

## Project layout

- `src/` — application source files
- `include/geode/` — project headers
- `mods/` — mod folders and metadata
- `docs/` — developer documentation
- `tests/` — automated tests for the metadata manager


See [Native Mod API](docs/MOD_API.md) for the first draft of the native module interface.
