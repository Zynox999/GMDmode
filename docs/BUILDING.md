# Building on Windows

## Requirements

- Windows 10 or 11
- CMake 3.20 or newer
- A C++17 compiler (Visual Studio 2022 Build Tools with the Desktop development with C++ workload is recommended)

## Build

Open a terminal in the repository root and run:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Run the program:

```powershell
.\build\Release\geode.exe
```

The program currently provides a development shell and reads mod metadata from the
`mods` directory. It does not yet integrate with or modify Geometry Dash, and it
does not execute mod binaries.
