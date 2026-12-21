# Geode

A custom Geometry Dash mod-loader project for Windows, written in C++17.

## Current status

This repository contains an early development shell:

- CMake-based C++17 project
- Console logger
- Mod metadata model
- Mod catalog that discovers folders containing a `mod.ini` file
- Example mod metadata
- Windows build instructions

**Important:** this is not yet a working Geometry Dash mod loader. The current program
only reads metadata files. It does not inject code, load DLLs, or execute mod code.

## Build on Windows

Requirements:

- CMake 3.20+
- A C++17 compiler (Visual Studio 2022 Build Tools with the Desktop development with C++ workload is recommended)

From the repository root:

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\geode.exe
```

See [docs/BUILDING.md](docs/BUILDING.md) for details.

## Project layout

- `src/` — application source files
- `include/geode/` — public project headers
- `mods/` — mod folders and metadata
- `docs/` — developer documentation
- `tests/` — test notes and future automated tests
