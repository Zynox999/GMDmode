# Building and using Geode

## Requirements

- Windows 10 or 11 for the desktop interface
- CMake 3.20 or newer
- A C++17 compiler (Visual Studio 2022 Build Tools with the Desktop development with C++ workload is recommended)
- Internet access on the first CMake configure so CMake can fetch the pinned zlib 1.3.1 source dependency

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

- A searchable list of installed mods
- Enabled/disabled status labels
- A details panel with name, ID, version, and description
- A button that loads a mod's native DLL when enabling it and unloads it when disabling it
- Automatic loading of enabled native mods once when the application starts
- Runtime loaded/not-loaded information in the details panel
- A refresh button
- A separate Logs window with in-memory history, a Clear log action, and persistent file output
- Install from folder and Remove mod actions in the desktop interface
- A separate Catalog window that reads validated entries from `catalog/index.ini`, supports searching, shows mod details, and can refresh metadata over HTTPS

This is an initial native Win32 interface. It is intentionally dependency-free; visual styling may vary slightly with the Windows theme.

## Mod catalog

Open **Catalog** in the desktop interface to browse the local catalog index at
`catalog/index.ini`. The catalog supports multiple `[mod]` entries with
`id`, `name`, `version`, `author`, and optional `description` fields, plus optional paired `package_url` and `sha256` fields.
When package metadata is present, the URL must use HTTPS and the SHA-256
value must contain exactly 64 hexadecimal characters. Entries with incomplete
or malformed package integrity metadata are ignored. Entries with invalid IDs, invalid numeric dotted versions, missing required
fields, or duplicate IDs are ignored.

The catalog is metadata-only. Use **Update online** to retrieve the official index from the GMDmode GitHub repository over HTTPS. The response is limited to 1 MiB, parsed and validated before the existing index is atomically replaced; an invalid or failed update leaves the previous index intact. The included `example.hello` item is a demonstration entry, not a downloadable release. This feature downloads only the text index: it does not download archives, install catalog entries, or execute code. The catalog parser validates optional HTTPS package URLs and SHA-256 digests. GMDmode also includes streaming local-file SHA-256 hashing, tested against standard vectors. The package downloader currently supports Windows only, accepts HTTPS URLs on GitHub's approved asset hosts, disables redirects, limits downloads to 100 MiB by default, and writes to a temporary `.part` file before atomic replacement. The verified-download API now checks the downloaded file against the catalog SHA-256 value before atomically publishing it at the requested destination; a mismatch or malformed digest leaves the destination untouched. The verified downloader is now used by the package installer API, which validates and installs a matching ZIP package through a temporary staging directory. The archive-safety module now provides a portable preflight validator for ZIP entry metadata before extraction: it rejects absolute paths, traversal segments, Windows device names, alternate data stream syntax, duplicate case-insensitive paths, symbolic links, encrypted entries, and unsupported compression methods. Default limits are 4,096 entries, 64 MiB per file, 256 MiB total uncompressed data, and a 200:1 compression ratio. The ZIP reader now parses the end-of-central-directory record and central directory, checks local-header names, flags, compression methods and payload bounds, and then applies the safety validator before exposing entries. ZIP64 and multi-disk archives are deliberately rejected. The ZIP staging extractor now supports Stored and raw Deflate entries. It streams compressed and uncompressed data, enforces the archive's declared output size and configured extraction limits, and verifies CRC32 before accepting each file. A failed extraction removes the staging directory. ZIP64 and multi-disk archives remain unsupported. The package installer now connects ZIP validation and staging extraction to the existing folder installer. It requires a root-level `mod.ini` whose ID and version exactly match the catalog entry, and newly installed mods remain disabled. Staging files and downloaded archives are cleaned up after success or failure. The verified download-to-install API is available in the core library but is not yet connected to the Catalog window; catalog installation is currently a programmatic API. Publisher signature verification also remains future work. A hash supplied by the same catalog is an integrity check, not proof of publisher identity.

## Installing and removing mods

Use **Install from folder** and select an extracted mod folder containing a valid `mod.ini`. GMDmode copies the package into `mods/<mod-id>` and rejects invalid metadata, duplicate IDs, and symbolic links. New installations are always disabled until explicitly enabled. Use **Remove mod** to unload the selected module (when loaded) and remove its managed folder after confirmation. Installation does not download archives from the internet; it currently accepts an already extracted local folder.

## Application logs

GMDmode writes timestamped startup, shutdown, mod-loading, and error messages to both the Logs window and `logs/gmdmode.log` in the working directory. The Logs window can be opened from the main interface. Use **Clear log** to clear the visible history and truncate the log file.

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

## Native mod loading

Place a native module at:

```text
mods/<mod-id>/bin/<mod-id>.dll
```

The module must export `geode_mod_init` and implement the ABI described in
[MOD_API.md](MOD_API.md). Set `enabled=true` in its `mod.ini` to request loading
when GMDmode starts. The Enable/Disable button also loads or unloads the DLL
immediately. If enabling fails, GMDmode restores the disabled metadata state.

**Security:** native DLLs execute with the same permissions as GMDmode. Only use
modules from sources you trust.

## Current limitations

The native loader is a standalone Windows DLL loader. It does not yet hook into,
patch, or communicate with Geometry Dash, and it does not provide sandboxing.
Compatibility with a real game build and a verified game integration interface
remain future milestones.


## Catalog package installation UI

On Windows, the Catalog window now includes an **Install selected** action. It is enabled for use with catalog entries that provide both an HTTPS package URL on the approved GitHub host list and a 64-character SHA-256 digest. Installation downloads and verifies the archive, validates and extracts it into a temporary staging directory, checks that the root `mod.ini` ID and version match the selected catalog entry, and installs it through the existing mod manager. Installed mods remain disabled until explicitly enabled. Existing mod IDs are not overwritten; remove an existing version before installing a replacement. The download and installation run on a background worker thread. The main and Catalog windows are temporarily disabled while the operation is active, then re-enabled when the worker posts its result; the UI refresh and completion message are handled on the window thread. Closing the application is deferred until the active installation finishes.


## Catalog installation progress

The Catalog window displays the current installation phase while the worker thread downloads and verifies the package, validates and extracts the archive, and installs the mod. A visual progress bar follows the download percentage when the server provides a content length, and uses an indeterminate animation when the total size is unavailable. UI updates are posted back to the window thread; the worker does not directly access window controls. During download, the indicator reports byte-level progress and a percentage when the server supplies a valid content length. If the length is unavailable, it reports the number of bytes received without inventing a percentage. Progress callbacks are marshalled to the UI thread; download completion is still followed by SHA-256 verification before the package is accepted.
