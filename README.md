# Geode

A custom Geometry Dash mod-loader project for Windows, written in C++17.

## Current status

The repository currently contains an early development shell and a metadata manager:

- CMake-based C++17 project
- Console logger
- Mod metadata model and catalog discovery
- Validation of mod IDs and numeric dotted versions
- Duplicate mod ID detection
- CLI commands to list, inspect, enable, and disable catalog entries
- Safer metadata updates using a temporary file and replacement
- Automated ModManager tests with CTest
- GitHub Actions build and test workflow

**Important:** this is not yet a working Geometry Dash mod loader. Enabling a mod currently
only changes the `enabled` value in its `mod.ini` file. The program does not load DLLs,
execute mod code, or integrate with Geometry Dash.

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

Run the commands from the repository root so the program can find the `mods` directory:

```powershell
.\build\Release\geode.exe list
.\build\Release\geode.exe info example.hello
.\build\Release\geode.exe enable example.hello
.\build\Release\geode.exe disable example.hello
.\build\Release\geode.exe help
```

See [docs/BUILDING.md](docs/BUILDING.md) for details.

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
- IDs must be unique. If duplicates are found, only the first one encountered is kept and the others are skipped with a warning.

The `enabled` field is a catalog flag only at this stage.

## Project layout

- `src/` — application source files
- `include/geode/` — project headers
- `mods/` — mod folders and metadata
- `docs/` — developer documentation
- `tests/` — automated tests for the metadata manager
