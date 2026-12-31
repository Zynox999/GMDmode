# GMDmode

A custom Geometry Dash mod-loader project for Windows, written in C++17.

## Current status

The project is an early-stage Windows mod manager and package-installation prototype. It currently includes:

- Native Windows desktop interface with searchable installed mods and a mod catalog
- Installed-mod search is case-insensitive and matches both mod names and IDs
- Installed-mod list shows the visible/total count and explains when no mods are installed or a search has no matches
- Mod metadata validation, installation from folders, and safe removal
- Installed mods are listed in a stable alphabetical order
- Catalog search is case-insensitive and preserves the selected entry while filtering
- Independent catalog filters for installation status and package verification availability, with visible active-filter/search feedback, saved catalog preferences and selected-mod restoration between application launches, and a one-click clear-filters control
- Catalog sorting by name (A–Z or Z–A), author (A–Z), or installation/update status
- Catalog result count showing visible entries against the full catalog size
- Catalog list and details panes resize with the window, with a minimum window size to keep controls usable
- Catalog search and action buttons adapt to window width, while status and active-filter summaries stay aligned with the content panes
- Installed-mod and catalog lists provide horizontal scrolling when names, IDs, or version labels exceed the visible width
- Main-window keyboard shortcuts: Ctrl+F focuses and selects the search text; F5 refreshes the installed-mod list; Esc clears the search and restores the full list\n- Main window layout adapts when resized: the search field and mod panes expand with the window, action buttons stay anchored near the bottom, and a minimum size keeps controls usable
- Catalog details display the expected package SHA-256 digest when provided
- Context-aware catalog empty-state guidance for empty catalogs and unmatched search/filter combinations
- Online catalog metadata refresh over HTTPS
- Catalog package downloads with SHA-256 verification
- ZIP archive preflight checks and safe extraction to a staging directory
- Package manifest validation against catalog ID and version
- Background package installation with download progress, a graphical progress bar, and cancellation during download and extraction
- Native DLL module loading through the project's own module interface, with a confirmation warning before manually enabling a module
- Mod details showing the expected DLL path, file presence, and runtime load state
- Native loader diagnostics with DLL paths and Windows error codes
- Logging with DLL load paths and Windows error codes, plus automated CTest coverage

**Important:** the native DLL loader currently loads modules into the GMDmode process. It is not yet integrated with Geometry Dash and does not establish compatibility with the game or GMDmode packages. Treat native DLL mods as trusted code only.

See [Geometry Dash Integration Boundary](docs/INTEGRATION.md) for the current support matrix and requirements for any future game-facing integration.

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
.\build\Release\GMDmode.exe
```

Run it from the repository root so the program can find the `mods` directory.

## Build on Linux

Linux currently builds the command-line catalog tool:

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
./build/GMDmode list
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

The `enabled` field is saved in `mod.ini`. In the Windows manager, enabling a mod attempts to load its trusted DLL into the GMDmode process; disabling it unloads the module. This is not Geometry Dash runtime integration.

## Project layout

- `src/` — application source files
- `include/GMDmode/` — application headers
- `mods/` — mod folders and metadata
- `docs/` — developer documentation
- `tests/` — automated tests for the metadata manager

See [Native Mod API](docs/MOD_API.md) for the first draft of the native module interface.
See [Development Roadmap](docs/ROADMAP.md) for the development plan.


Catalog sorting also supports author names in ascending (A-Z) and descending (Z-A) order. Author comparisons ignore letter case; ties are resolved by mod name and then mod ID. Sorting remains compatible with catalog search, status filters, and selection preservation.


The catalog has independent installation-status and package-availability filters. They can be combined with each other, text search, and sorting. Package verification requires both a package URL and a SHA-256 digest.


The catalog's **Clear filters** control clears the search and restores both filter dropdowns to their defaults while leaving the selected sort order unchanged.


The catalog displays an **Active** summary beneath the controls, showing the current search text and any non-default status or package-verification filters. Long search text is shortened in the summary; the search field itself remains unchanged.


The catalog saves its search text, installation-status filter, package-verification filter, and sort mode in `catalog/preferences.ini`. These preferences are restored on the next launch and updated as controls change. Closing the catalog also hides it rather than destroying it, preserving the live window state during the current session. Use **Clear filters** to reset the search and both filters; the sort choice is intentionally preserved.


The catalog also remembers the selected mod ID in `catalog/preferences.ini`. When the catalog is reopened or the application starts again, that entry is reselected if it still exists and matches the active search and filters. If it is not visible, the first matching entry is selected without discarding the remembered ID.

The main window also saves its search text in `catalog/preferences.ini` and restores it at startup, so the installed-mod list opens with the same search. Clearing the search with **Esc** is saved as well.

The main window also remembers the selected installed mod ID in `catalog/preferences.ini`. The selection is restored on startup when that mod is still present and visible; if it is unavailable, the current list falls back to its first entry without deleting the remembered ID.

The main window also saves its last valid position and size in `catalog/preferences.ini`. On startup it restores the saved placement only when the complete window rectangle fits within an available monitor work area. Invalid or off-screen settings are ignored, and minimized or maximized states are not saved.\n\nThe catalog window also saves its last valid position and size in `catalog/preferences.ini`. On startup it restores that placement only when the full window rectangle fits within a currently available monitor work area; invalid or off-screen settings leave Windows' default placement unchanged.


When the catalog window is resized, the mod list and details pane expand with the available content area. The lower count, active-filter, progress, and cancel controls reposition with the window. A minimum tracking size prevents the layout from collapsing below a usable size.


The catalog toolbar keeps its search field flexible while anchoring the update and install actions to the right edge. Status and active-filter summaries stay aligned with the corresponding content panes when the window is resized.

### Installed mod list sorting

The installed-mod list is displayed in case-insensitive alphabetical order by
mod name. Mod ID is used as a deterministic tie-breaker when names match.
Search filtering and selection restoration continue to work with the sorted list.

### Installed mod status filter

The main installed-mod list includes a status filter for all mods, enabled
mods, or disabled mods. The filter works together with the existing
case-insensitive search and alphabetical sorting.
The main-window status filter is saved in `catalog/preferences.ini` and restored on the next launch. Missing or invalid saved values safely fall back to **All mods**.
The installed-mod heading also shows the total enabled and disabled counts alongside the current visible/total count. These totals reflect the complete installed list, not only the active search or status-filter results.

### Installed mod filter shortcuts

Use **Ctrl+1** to show all installed mods, **Ctrl+2** to show enabled mods,
and **Ctrl+3** to show disabled mods. Use **Ctrl+0** to clear the search and
restore the **All mods** filter in one step. Each shortcut updates the list
immediately and saves the selected filter for the next launch.
Use **Ctrl+L** to focus the installed-mod list, **Ctrl+D** to focus
its details pane, and **Ctrl+E** to focus the Enable / Disable action button.
These shortcuts work while the main window is active. The action button is
focused only when a mod is selected and the button is enabled.

The installed-mod status filter also shows live totals for each choice:
**All mods**, **Enabled**, and **Disabled**. Counts are recalculated whenever
the installed-mod list is refreshed and are independent of the current search.


Use **Ctrl+Shift+F** to move keyboard focus to the installed-mod status
filter. You can then use the arrow keys to choose All, Enabled, or Disabled.
