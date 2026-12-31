# GMDmode Roadmap

This roadmap lists development stages. Items are planned, not implemented,
until their code and tests are merged.

## Stage 13.16 — Cancellable package downloads <completed>

- Add a cancellation token to the HTTPS download and verified-download APIs.
- Check cancellation between network reads and stop promptly when requested.
- Remove partial `.part` files and verification staging files after cancellation.
- Propagate cancellation through the package installer and report it separately from download errors.
- Add a Cancel control to the catalog installation window while keeping that control responsive during background work.

**Status:** implemented. The download API accepts an atomic cancellation token,
the WinHTTP read loop checks it, temporary download files are cleaned up, and
the catalog UI exposes a Cancel install button.

**Acceptance criteria:** met for download cancellation.

## Stage 13.17 — Cancellable extraction and installation <completed>

- Propagate the same cancellation token through archive extraction and package installation.
- Check cancellation between archive entries and before the final install operation.
- Clean up temporary extraction directories on cancellation.
- Ensure cancellation cannot leave a half-installed mod directory or overwrite an existing mod.

**Status:** implemented. The extractor checks the shared atomic cancellation
token between archive entries and during 64 KiB Stored/Deflate processing
chunks. Any cancellation removes the staging directory; the installer checks
again before publishing the extracted package.

**Acceptance criteria:** met for extraction cancellation. Cancellation is
cooperative and takes effect at the next extraction chunk or entry boundary;
once the final manager install operation begins, it is allowed to finish to
avoid interrupting its filesystem changes.

## Stage 13.18 — Runtime integration research and compatibility boundary <completed>

- Document the current native module API and the fact that modules load into the GMDmode process.
- Research legitimate Geometry Dash integration options without assuming the existing loader is game-compatible.
- Define a separate integration test plan and explicit compatibility requirements before implementing any game-facing loader.
- Keep the standalone manager usable when game integration is unavailable.

**Status:** documented in [INTEGRATION.md](INTEGRATION.md) and
[MOD_API.md](MOD_API.md). The support matrix explicitly marks Geometry Dash
runtime integration, Geode package compatibility, and GMDmode Android/iOS
integration as not implemented. Upstream Geode platform information is
external context, not a GMDmode capability.

**Acceptance criteria:** documentation separates implemented manager features
from proposed game integration. No game or platform compatibility is claimed
without a reproducible test.

## Stage 13.19 — Native loader lifecycle hardening <completed>

- Keep the API and UI documentation aligned with actual startup, enable, and disable behavior.
- Add Windows tests for disabled modules, missing DLLs, invalid DLL images, and failed initialization.
- Verify that failed loads do not remain registered and that repeated load/unload requests behave consistently.
- Keep native module support explicitly Windows-only and separate from Geometry Dash integration.

**Status:** implemented. The UI lifecycle is documented in [MOD_API.md](MOD_API.md).
The Windows-only `NativeLoaderTests` target covers disabled modules, missing
DLLs, invalid DLL images, a module that rejects initialization, successful
loading, idempotent repeated loading, and repeated unload behavior.

**Acceptance criteria:** implementation and Windows test coverage are in place.
**Verification:** Windows and Ubuntu CI both passed for the implementation and
malformed-PE regression test (run `51087839805`).

## Stage 13.20 — Native image boundary regression tests <completed>

- Cover malformed PE offsets and truncated DOS headers.
- Verify invalid images are rejected before the operating-system loader is called.
- Ensure rejected images are never registered as loaded.

**Status:** malformed PE offset and truncated DOS-header regression tests are
implemented. Windows and Ubuntu CI passed for both (run
`51088293381`).

## Stage 13.21 — Native API structure validation tests <completed>

- Build a test DLL that exports the expected entry point but returns an
  undersized API structure.
- Verify the loader rejects it before calling module callbacks.
- Verify rejected modules are not registered as loaded.

**Status:** implemented with a dedicated invalid-API DLL fixture. The
latest Windows and Ubuntu CI run passed (run `51088928062`).

## Stage 13.22 — Missing native entry-point regression test <completed>

- Build a valid Windows DLL image that deliberately does not export
  `geode_mod_init`.
- Verify the loader rejects the DLL cleanly.
- Verify the rejected DLL is never registered as loaded.
- Run the complete Windows and Ubuntu test suites.

**Status:** added a dedicated fixture DLL and wired it into
`NativeLoaderTests`. Windows and Ubuntu CI passed (run `51336354434`).

## Stage 13.23 — Native code execution confirmation <completed>

- Warn users before manually enabling a native DLL module.
- Explain that the DLL executes inside the GMDmode process and should only be
  enabled when its source is trusted.
- Make declining the prompt leave the mod disabled.
- Keep the warning explicit that this is not Geometry Dash integration.

**Status:** added a Windows confirmation dialog with a safe default of No.
Windows and Ubuntu CI passed (run `51539406514`).

## Stage 13.24 — Native loading diagnostics <completed>

- Include the attempted DLL path in Windows loader failure messages.
- Record the Windows system error code when loading the DLL or resolving
  `geode_mod_init` fails.
- Keep diagnostics in the existing application log so users can inspect them
  from the Logs window.

**Status:** implemented path and Windows error-code diagnostics for
`LoadLibraryExW` and `GetProcAddress`. Windows and Ubuntu CI passed (run `51540104976`).

## Stage 13.25 — Installed module file details <completed>

- Show the installed mod folder in the details panel.
- Show the expected native DLL path.
- Indicate whether the expected DLL file is present.
- Keep runtime loaded state visible alongside the file information.

**Status:** the Windows mod details panel now displays the mod folder,
expected DLL path, DLL presence, and runtime state. Windows and Ubuntu CI passed (run `51801870487`).

## Stage 13.26 — Installation failure diagnostics <completed>

- Include the source folder and manifest path in relevant validation errors.
- Include filesystem error messages for path and copy failures.
- Direct users to the Logs window when installation fails.
- Preserve cleanup of partially copied installations.

**Status:** detailed paths and filesystem messages are now recorded by the
mod manager; the GUI directs users to Logs for the exact failure reason.
Windows and Ubuntu CI passed (run `51801941117`).

## Stage 13.27 — Stable installed-mod ordering <completed>

- Sort discovered mods alphabetically by display name, ignoring letter case.
- Use the mod ID as a deterministic tie-breaker.
- Add regression coverage so filesystem enumeration order cannot change the UI list.

**Status:** implemented with a discovery regression test. Windows and Ubuntu CI passed for the sorting implementation and regression coverage (runs `51802384277` and `51802414569`). The roadmap and README updates also passed CI (runs `51802428497` and `51802434382`).

## Stage 13.28 — Preserve selection during mod-list refresh <completed>

- Keep the currently selected mod selected when the list refreshes or its search results change, provided that mod still matches the filter.
- If the selected mod is filtered out or removed, select the first available result.
- Keep the details panel synchronized with the selected entry.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented; the selected mod is retained while it remains in the filtered list, otherwise the first result is selected. Windows and Ubuntu CI passed (run `51802686944`); the roadmap update passed (run `51802702333`).

## Stage 13.29 — Catalog search and selection improvements <completed>

- Make catalog search case-insensitive across name, ID, author, and description.
- Preserve the selected catalog entry when refreshing results if it still matches.
- Cache installed-mod discovery once per catalog refresh to avoid repeated filesystem scans.
- Keep the selected entry details and installed/update status synchronized.
- Verify the Windows GUI build and test suite.

**Status:** implemented. Catalog search now matches name, ID, author, and
description without case sensitivity; selection is retained when possible,
and installed-mod discovery is cached once per refresh. The corrected Windows
and Ubuntu build/test workflow passed (run `51803119457`); roadmap and README
updates passed CI (runs `51803132145` and `51803140059`).

**Acceptance criteria:** met.

## Stage 13.30 — Catalog status filters <completed>

- Add filters for all catalog entries, new entries, installed entries, and entries with updates.
- Apply status filters together with the existing case-insensitive text search.
- Preserve the selected catalog entry when it remains visible after filtering.
- Keep install/update status and details synchronized with the filtered selection.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented with four filters (all, new, installed, updates).
Filters combine with text search and preserve selection when possible.
Windows and Ubuntu CI passed (run `51918775118`); README and roadmap CI
passed (runs `51918787069` and `51918790274`).

**Acceptance criteria:** met.

## Stage 13.31 — Catalog sorting <completed>

- Add sorting by mod name (case-insensitive, with ID as a deterministic tie-breaker).
- Add sorting by status (new, installed, update available), with name as the secondary key.
- Keep sorting compatible with text search and status filters.
- Preserve the selected catalog entry when it remains visible.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. Name and status sorting work with catalog search
and filters. Selection is retained when the entry remains visible.
Windows and Ubuntu build/test CI passed (run `51937032496`).

**Acceptance criteria:** met.

## Stage 13.32 — Reverse alphabetical catalog sorting <completed>

- Add a `Name (Z-A)` catalog sort option.
- Compare names case-insensitively and use mod ID as a deterministic tie-breaker.
- Keep reverse sorting compatible with status filters and text search.
- Preserve the selected catalog entry when it remains visible.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. The catalog supports ascending name, descending
name, and status sorting. Windows and Ubuntu build/test CI passed (run
`51937536774`); README and roadmap updates passed CI (runs
`51937545099` and `51937559217`).

**Acceptance criteria:** met.

## Stage 13.33 — Catalog result count <completed>

- Display the number of catalog entries currently visible after search and filters.
- Display the total number of entries in the loaded catalog.
- Update the count whenever the search query or status filter changes.
- Keep the count visible when no entries match.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. The catalog shows visible and total entry counts,
including zero-result states. Windows and Ubuntu build/test CI passed (run
`51941394626`); README and roadmap updates passed CI (runs
`51941406674` and `51941422601`).

**Acceptance criteria:** met.

## Stage 13.34 — Context-aware catalog empty states <completed>

- Distinguish an empty catalog file from search/filter combinations with no matches.
- Give the user a useful next step for each empty state.
- Keep the catalog result count visible in every empty state.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented with separate guidance for an empty catalog and
unmatched search/filter results. Windows and Ubuntu build/test CI passed
(run `51956068145`); README and roadmap updates passed CI
(runs `51956092396` and `51956094641`).

**Acceptance criteria:** met.

## Stage 13.35 — Show package integrity digest in catalog details <completed>

- Display the catalog-provided SHA-256 digest in the selected mod details.
- Clearly indicate when the catalog entry does not provide a digest.
- Keep the digest synchronized when selection or filtering changes.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. Catalog details show the provided SHA-256 digest or
"Not provided", and the value stays synchronized with the selected entry.
Windows and Ubuntu build/test CI passed (run `52075606965`); README and
roadmap updates passed CI (runs `52075617830` and `52075622264`).

**Acceptance criteria:** met.

## Stage 13.36 — Sort catalog by author <completed>

- Add an Author (A-Z) sorting option to the mod catalog.
- Compare author names case-insensitively.
- Use mod name and then mod ID as deterministic tie-breakers.
- Keep author sorting compatible with search, status filters, and selection preservation.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. The catalog supports case-insensitive author sorting with mod name and ID tie-breakers. Windows and Ubuntu build/test CI passed (run `52077864795`); README and roadmap updates passed CI (runs `52077870677` and `52077874569`).

**Acceptance criteria:** met.

## Stage 13.37 — Reverse author sorting <completed>

- Add an Author (Z-A) catalog sorting option.
- Compare author names case-insensitively in descending order.
- Use mod name and then mod ID as deterministic tie-breakers.
- Keep reverse author sorting compatible with search, status filters, and selection preservation.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. The catalog supports case-insensitive author sorting in descending order, with name and ID tie-breakers. Windows and Ubuntu build/test CI passed (run `52078148381`); README and roadmap updates passed CI (runs `52078151462` and `52078155607`).

**Acceptance criteria:** met.

## Stage 13.38 — Package availability filters <completed>

- Add a filter for catalog entries with both a package URL and SHA-256 digest.
- Add a complementary filter for entries missing either required field.
- Apply the selected package-availability filter together with catalog text search.
- Preserve selected entries when they remain visible after filtering.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. The catalog provides `Verified packages` and
`No verified package` filter choices. They work with text search and retain
the selected entry when it remains visible. These choices currently share
the existing single filter control with installation-status choices; combining
both filter dimensions is tracked separately in Stage 13.39. Windows and
Ubuntu build/test CI passed (run `52078920058`); README and roadmap updates
passed CI (runs `52078922834` and `52078927226`).

**Acceptance criteria:** met for package-availability filtering.

## Stage 13.39 — Independent catalog filter dimensions <completed>

- Separate installation-status filtering from package-availability filtering.
- Allow a user to combine one installation-status choice with one package-availability choice.
- Keep both filter dimensions compatible with text search and sorting.
- Preserve the selected catalog entry when it remains visible.
- Keep empty-state guidance and result counts accurate for combined filters.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. The catalog now has independent status and package
verification dropdowns. Their selections combine with each other, text search,
and sorting; the result count and empty state account for both. Selection is
preserved when the chosen entry remains visible. Windows/Ubuntu build and test
CI passed (run `52079213739`); README and roadmap updates passed CI (runs
`52079223054`, `52079231226`, and `52079248657`).

**Acceptance criteria:** met.

## Stage 13.40 — Clear catalog filters <completed>

- Add a clear-filters control for the catalog search and both filter dropdowns.
- Restore the default status and package choices without changing the sort order.
- Refresh the visible catalog and result count immediately.
- Keep selection stable when the previously selected entry remains visible.
- Verify the Windows GUI build and existing test suite.

**Status:** implemented. The catalog now includes a `Clear filters` button
that empties the search field and resets both status and package-verification
filters while preserving the current sort order. The catalog refreshes
immediately. Windows and Ubuntu build/test CI passed (run `52079572213`);
README and roadmap updates passed CI (runs `52079579711` and
`52079546345`).

**Acceptance criteria:** met.

## Stage 13.41 — Catalog filter feedback <completed>

- Make the active status and package-verification filters easy to identify.
- Keep the active-filter feedback synchronized with search and filter changes.
- Ensure the feedback does not overlap the catalog controls at the supported window size.
- Preserve current sorting, selection, and clear-filter behavior.
- Verify the Windows GUI build and existing test suite.

**Status:** implementation and documentation have been pushed. The catalog
shows an `Active` summary for non-empty search text and non-default status or
package-verification filters. Long search text is shortened only in the
summary. The existing status line and active-filter summary use separate
non-overlapping areas. Windows/Ubuntu build and test CI passed (run
`52079863632`); README and roadmap updates passed CI (runs
`52079872159` and `52079882105`).

**Acceptance criteria:** met.

## Stage 13.42 — Catalog filter state persistence <completed>

- Preserve the current search and filter selections when the catalog window is hidden and reopened during the same application session.
- Keep clear-filters behavior as the explicit way to restore default search and filters.
- Ensure catalog refreshes do not reset the user's current filter choices.
- Verify the Windows GUI build and existing test suite.

**Status:** implementation and documentation have been pushed. Closing the
catalog window now hides it instead of destroying it, retaining the search,
status filter, package filter, and sort selection for the current application
session. The existing clear-filters button remains the explicit reset.
Windows and Ubuntu build/test CI passed (run `52080784285`); README and roadmap updates passed CI (runs `52080793407` and `52080803308`).

**Acceptance criteria:** met.


## Stage 13.43 — Persist catalog preferences between launches <completed>

- Save the catalog search text when it changes.
- Save installation-status and package-verification filter selections.
- Save the selected catalog sort mode.
- Restore saved preferences when the catalog window is first created.
- Validate stored dropdown values and retain safe defaults for missing or invalid settings.
- Verify the Windows GUI build and existing test suite.

**Status:** implementation has been pushed. Preferences are stored in
`catalog/preferences.ini` and restored when the catalog window is created.
Search and dropdown changes are saved automatically; Clear filters writes the
reset search and filter values while preserving the sort mode. Windows and
Ubuntu build/test CI passed (run `52081076123`); README and roadmap updates
passed CI (runs `52081089681` and `52081093680`).


## Stage 13.44 — Remember catalog selection between launches <completed>

- Save the ID of the selected catalog entry.
- Restore that entry after catalog preferences are loaded.
- Keep selection restoration compatible with search, status/package filters, and sorting.
- If the saved entry is not currently visible, select the first matching result without discarding the saved ID.
- Verify the Windows GUI build and existing test suite.

**Status:** completed. The selected mod ID is saved in
`catalog/preferences.ini` when the user selects an entry and is restored on
the next catalog creation. If filters hide the saved entry, the first visible
result is selected while the saved ID is retained. A missing forward
declaration was fixed after the first Windows CI run.

**CI:** Build and Test run `52081894872` — Windows and Ubuntu builds and tests
passed.


## Stage 13.45 — Remember catalog window placement <in progress>

- Save the catalog window position and size when the user moves or resizes it.
- Restore the saved placement when the catalog window is created.
- Validate the saved rectangle against the current desktop work area and fall back to a safe default if it is off-screen or invalid.
- Keep the existing hide/reopen behavior and catalog preference persistence intact.
- Verify the Windows GUI build and existing test suite.

**Status:** completed. The catalog stores its last valid rectangle in
`catalog/preferences.ini`, restores it only when it fully fits within an
available monitor work area, and otherwise leaves Windows' default placement
unchanged.

**CI:** Build and Test runs `52082477260` (code), `52082484736` (README),
and `52082494505` (roadmap) — Windows and Ubuntu builds and tests passed.


## Stage 13.46 — Responsive catalog layout <completed>

- Resize the catalog list and details panes with the window's content area.
- Keep the lower result, active-filter, progress, and cancel controls positioned relative to the window edges.
- Enforce a minimum tracking size so the layout remains usable.
- Preserve the existing saved window placement and catalog preferences.

**Status:** completed. The catalog's list and details panes expand with the
window, and the lower controls reposition with the available client area.
A minimum tracking size prevents the layout from collapsing.

**CI:** Build and Test runs `52084203241` (code), `52084263995` (README),
and `52084280145` (roadmap) — Windows and Ubuntu builds and tests passed.


## Stage 13.47 — Responsive catalog toolbar <completed>

- Let the search field use the available width while keeping update and install actions anchored to the right edge.
- Align the status and active-filter summaries with the content panes.
- Preserve existing filters, sorting, saved preferences, and window placement.
- Verify Windows and Ubuntu CI.

**Status:** implemented. The search field expands with the available window
width while the update and install buttons remain anchored to the right.
The status and active-filter summaries align with the corresponding content
panes.

**CI:** Build and Test runs `52237339645` (code), `52237355312` (README),
and `52237364834` (roadmap) — Windows and Ubuntu builds and tests passed.


## Stage 13.48 — Horizontal scrolling for long mod entries <completed>

- Add horizontal scrollbars to the installed-mod and catalog lists.
- Measure each visible label using the list's active font and update the scroll extent as entries are populated.
- Reset the extent on refresh so filtered results do not retain stale widths.
- Verify Windows and Ubuntu CI.

**Status:** implemented. Both lists now measure each displayed label and
adjust their horizontal scroll extent, resetting it when the list refreshes.

**CI:** Build and Test runs `52237992426` (code), `52238000759` (README),
and `52238009234` (roadmap) — Windows and Ubuntu builds and tests passed.


## Stage 13.49 — Keyboard shortcuts for the main window <completed>

- Add predictable keyboard shortcuts for focusing search and refreshing the installed-mod list.
- Keep shortcuts inactive while a text-entry control is receiving normal typing input, except for explicit Ctrl combinations.
- Document the shortcuts and verify Windows and Ubuntu CI.

**Status:** implemented. `Ctrl+F` focuses the main search field and selects
its current text; `F5` refreshes the installed-mod list. Shortcuts are handled
in the main message loop and apply while focus is within the main window.

**CI:** Build and Test runs `52239543698` (code), `52239553757` (README),
and `52240292773` (roadmap) — Windows and Ubuntu builds and tests passed.


## Stage 13.50 — Clear main search with Escape <completed>

- Add an Escape shortcut that clears the main-window search field.
- Refresh the installed-mod list immediately after clearing the search.
- Keep the existing Ctrl+F and F5 shortcuts unchanged.
- Document the shortcut and verify Windows and Ubuntu CI.

**Status:** implemented. Pressing `Esc` while the main window has focus
clears a non-empty search field and immediately refreshes the installed-mod
list. The existing `Ctrl+F` and `F5` shortcuts remain unchanged.

**CI:** Build and Test runs `52252900517` (code), `52252909061` (README),
and `52252921654` (roadmap) — Windows and Ubuntu builds and tests passed.


## Stage 13.51 — Responsive main window layout <completed>

- Resize the installed-mod list and details pane with the main window.
- Let the main search field use the available window width.
- Keep primary actions positioned near the bottom as the window changes size.
- Enforce a minimum window size to keep controls usable.
- Verify Windows and Ubuntu CI.

**Status:** implemented. The main search field expands with the window,
the installed-mod list and details pane adapt to the available space, and
actions remain positioned near the bottom. A minimum tracking size keeps
the controls usable.

**CI:** Build and Test runs `52256634118` (code), `52256645877` (README),
and `52256652682` (roadmap) — Windows and Ubuntu builds and tests passed.

## Stage 13.52 — Remember main window placement <completed>

- Save the main window's last valid position and size in the existing preferences file.
- Restore the saved placement on startup only when it fits within an available monitor work area.
- Ignore minimized/maximized states and invalid or off-screen saved rectangles.
- Preserve the existing minimum window size and responsive layout.
- Verify Windows and Ubuntu CI.

**Status:** implemented. The main window now saves its normal position and
size to `catalog/preferences.ini` and restores them at startup when the
saved rectangle is fully visible on an available monitor. Invalid placements
are ignored; minimized and maximized states are not persisted.

## Stage 13.53 — Remember the selected installed mod <completed>

- Save the selected installed-mod ID in the existing preferences file.
- Restore the selection on startup when the saved mod is still installed and visible.
- Keep the remembered ID when filtering temporarily hides the mod or it is unavailable.
- Preserve normal selection behavior when the user chooses another entry.
- Verify Windows and Ubuntu CI.

**Status:** implemented. The main window now remembers the selected installed
mod ID in `catalog/preferences.ini`. It restores the entry when available;
otherwise it selects the first visible mod without discarding the saved ID.

## Stage 13.54 — Remember main-window search <completed>

- Save the main installed-mod search text in the existing preferences file.
- Restore the search text on startup and refresh the visible list.
- Persist changes immediately, including clearing the search with Escape.
- Preserve selected-mod restoration and existing keyboard shortcuts.
- Verify Windows and Ubuntu CI.

**Status:** implemented. The main search field now saves its text to
`catalog/preferences.ini` as it changes and restores it at startup.
Clearing the search is persisted too.



## Stage 13.55 — Case-insensitive installed-mod search <completed>

- Normalize the installed-mod search query and searchable mod name/ID using case-insensitive character comparison.
- Keep matching behavior for both mod names and IDs.
- Preserve the saved search text, selection restoration, and existing keyboard shortcuts.
- Verify Windows and Ubuntu CI.

**Status:** implemented. Installed-mod search now ignores letter case while matching both the mod name and ID. The text displayed in the search field is unchanged.


## Stage 13.56 — Installed-mod count and empty-state guidance <completed>

- Show the number of visible installed mods against the total discovered count.
- Explain when the mods folder is empty and suggest the available installation paths.
- Explain when a search has no matches and remind the user that Esc clears the search.
- Preserve existing filtering, selection restoration, and responsive layout.
- Verify Windows and Ubuntu CI.

**Status:** implemented. The installed-mod heading now displays the visible/total count. The details pane gives separate guidance for an empty installation and for a search with no matching mods.

## Stage 13.57 — Alphabetical installed-mod sorting <completed>

- Sort installed mods by name without regard to letter case.
- Use mod ID as a deterministic tie-breaker when names match.
- Keep case-insensitive search and saved selection restoration compatible with sorting.
- Preserve the existing installed-mod count and empty-state guidance.
- Verify Windows and Ubuntu CI.

**Status:** implemented. The installed-mod list is now sorted alphabetically by
mod name using case-insensitive comparison, with mod ID as a tie-breaker.

## Stage 13.58 — Installed-mod status filter <completed>

- Add a main-list filter for all, enabled, and disabled installed mods.
- Combine the status filter with case-insensitive search and alphabetical sorting.
- Preserve selected-mod restoration and installed-mod count/empty-state feedback.
- Verify Windows and Ubuntu CI.

**Status:** implemented. The installed-mod list now has an All, Enabled, or
Disabled filter. The filter combines with the existing search and sorting.

## Stage 13.59 — Persist installed-mod status filter <completed>

- Save the main installed-mod status filter (All, Enabled, or Disabled) in the existing preferences file.
- Restore the saved filter when the main window starts.
- Validate stored values and fall back to All mods when the setting is missing or invalid.
- Keep filter persistence compatible with search, sorting, selection restoration, and the installed-mod count.
- Verify Windows and Ubuntu build/test CI.

**Status:** implemented. The main-window status filter is stored as
`MainWindow/StatusFilter` in `catalog/preferences.ini`. Valid values are
restored on startup; missing or out-of-range values select All mods.

## Stage 13.60 — Show installed-mod status totals <completed>

- Show enabled and disabled totals in the installed-mod heading.
- Keep the visible/total count tied to the current search and status filter.
- Calculate enabled/disabled totals from the complete installed-mod list so they remain stable while filtering.
- Preserve alphabetical ordering, selection restoration, and the saved status filter.
- Verify Windows and Ubuntu build/test CI.

**Status:** implemented. The heading displays the current visible/total count
plus the complete installed list's enabled and disabled totals.

## Stage 13.61 — Keyboard shortcuts for installed-mod status filters <completed>

- Add shortcuts for All, Enabled, and Disabled installed-mod filters.
- Keep shortcuts available while focus is anywhere in the main window, including the search field.
- Save the selected filter and refresh the list immediately after a shortcut.
- Preserve existing Ctrl+F, Escape, and F5 behavior.
- Verify Windows and Ubuntu build/test CI.

**Status:** implemented. Ctrl+1 selects All mods, Ctrl+2 selects Enabled,
and Ctrl+3 selects Disabled. Each shortcut persists the selection and refreshes
the installed-mod list immediately.

## Stage 13.62 — Show live totals in installed-mod status filter <completed>

- Display the number of installed mods in each status-filter choice.
- Recalculate All, Enabled, and Disabled totals whenever the installed list refreshes.
- Keep totals independent of the current search and preserve the selected filter.
- Preserve status-filter persistence and keyboard shortcuts.
- Verify Windows and Ubuntu build/test CI.

**Status:** implemented. The main status dropdown now displays live totals
for All mods, Enabled, and Disabled. Counts are calculated from the complete
installed-mod list, not the currently filtered search results.


## Stage 13.63 — Reset installed-mod view shortcut <completed>

- Add a keyboard shortcut to clear the installed-mod search and restore the All mods status filter together.
- Save the reset search and filter preferences.
- Refresh the installed-mod list immediately while preserving existing shortcut behavior.
- Document the shortcut and verify Windows and Ubuntu build/test CI.

**Status:** implemented. Pressing **Ctrl+0** in the main window clears the
installed-mod search, selects **All mods**, saves both preferences, and
refreshes the list. Existing Ctrl+1/2/3, Ctrl+F, Escape, and F5 shortcuts remain
available.

**CI:** Build and Test run `52929553623` (code), `52929562381` (README), and `52929573851` (roadmap) — all passed.


## Stage 13.64 — Keyboard focus shortcut for installed-mod list <completed>

- Add Ctrl+L to move keyboard focus directly to the installed-mod list.
- Keep all existing main-window shortcuts unchanged.
- Document the shortcut and verify Windows and Ubuntu build/test CI.

**Status:** implemented. Ctrl+L moves focus to the installed-mod list
whenever the main window is active, allowing keyboard navigation of entries
without first clicking the list.

**CI:** Build and Test run `52951233198` (code), `52951245235` (README), and `52951255964` (roadmap) — all passed.


## Stage 13.65 — Keyboard focus shortcut for installed-mod details <completed>

- Add Ctrl+D to move keyboard focus to the installed-mod details pane.
- Keep Ctrl+L and all existing main-window shortcuts unchanged.
- Document the shortcut and verify Windows and Ubuntu build/test CI.

**Status:** implemented. Ctrl+D moves focus to the installed-mod details
pane while the main window is active. Ctrl+L continues to focus the mod list.

**CI:** Build and Test runs `52953414663` (code), `52953424946` (README), and `52953436650` (roadmap) — all passed.


## Stage 13.66 — Keyboard focus shortcut for installed-mod status filter <completed>

- Add Ctrl+Shift+F to focus the installed-mod status filter.
- Preserve Ctrl+F as the shortcut for the search field.
- Document the shortcut and verify Windows and Ubuntu build/test CI.

**Status:** implemented. Ctrl+Shift+F focuses the All/Enabled/Disabled
status dropdown; Ctrl+F continues to focus and select the search text.

**CI:** Build and Test runs `52954097229` (code), `52954106877` (README), and `52954117624` (roadmap) — all passed.


## Stage 13.67 — Keyboard focus shortcut for the mod action button <completed>

- Add Ctrl+E to move keyboard focus to the Enable / Disable action button.
- Focus the button only when a mod is selected and the action is enabled.
- Preserve existing keyboard shortcuts and selection behavior.
- Document the shortcut and verify Windows and Ubuntu build/test CI.

**Status:** implemented. Ctrl+E focuses the Enable / Disable button when
the selected mod makes the action available. If no mod is selected, or the
button is disabled, focus is left unchanged.

**CI:** pending.
