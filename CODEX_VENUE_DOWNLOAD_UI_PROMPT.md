# Codex task 2: download / remove buttons in the venue selector (2026-11-19)

Your first selector (`CODEX_VENUE_SELECTOR_RESULT.md`) works in the editor. New owner decision: the three new venues are NOT in
the base game any more. The player downloads a venue on demand, and can delete it again. Only the classic café ships.

Claude wrote the download side. Read `Source/Dominonline/DominoVenueContent.h` first. API (game thread, never blocks):
- `FDominoVenueContent::Get()` — shared instance.
- `GetState(Id)` → `EDominoVenueInstall::{BuiltIn, Unavailable, NotInstalled, Downloading, Installed, Failed}`.
  Classic is always `BuiltIn`. In the editor every venue is `BuiltIn` (so your current test keeps passing).
- `IsVenueInstalled(Id)`, `GetDownloadSizeBytes(Id)` (-1 = unknown), `GetProgress(Id)` (0..1), `GetLastError(Id)`.
- `RefreshCatalog()` — fetch sizes; call when Settings opens.
- `RequestVenueDownload(Id)`, `CancelDownload(Id)`, `RemoveVenue(Id, GetWorld())` (selects classic first if needed).
- `OnChanged` — `FOnChanged` multicast `(FName Id, EDominoVenueInstall State, float Progress01)`; fires during download progress too.
- `DominoVenues::SetSelected(Id, World)` now returns false for a venue that is not installed. `GetSelected()` returns classic for those.
- Test hook: `FDominoVenueContent::OverrideForTest(Instance)` with a custom `FConfig` (`bRequireDownload = true`, `Mount`/`Unmount` lambdas).

## Hard rules
- Do NOT build or run Unreal (no UBT, no editor, no tests). Claude builds and tests.
- Do NOT edit `DominoVenues.*`, `DominoVenueContent*`, `DominoVenue*Test.cpp`, `DominoPlayerController.cpp`, `Config/`, `Content/`, `ArtSource/`, `tools/`.
- Other people's uncommitted changes are in these files: only add / change your own venue lines. Do not commit.

## Files you may change (only these)
`DominoCafeMenu.cpp`, `DominoMainMenuWidget.h`, `DominoMainMenuWidget.cpp`, `DominoTextCatalog.inl`, `DominoMainMenuTest.cpp`.

## Behaviour
1. `VenueToggle` (existing) now cycles a *browsed* venue through `DominoVenues::All()` (keep a `BrowsedVenue` FName member).
   If the browsed venue is installed (`IsVenueInstalled`), also `SetSelected` it (as today). If not, the selection stays as it is.
   Label: `"Venue: %s"` plus a status suffix when not installed: `" · %s MB"` (size, one decimal) or `" · not available"`.
2. New button `VenueAction` (same `ExtraButton` style, directly under `VenueToggle`). Hidden for classic and for `Unavailable`.
   - `NotInstalled` → `"Download (%s MB)"` (or `"Download"` if size unknown) → `RequestVenueDownload`.
   - `Failed` → `"Download failed - try again"` → `RequestVenueDownload`.
   - `Downloading` → `"Downloading %d%%"` → tap = `CancelDownload`.
   - `Installed` and browsed → `"Remove"` → `RemoveVenue(Id, GetWorld())`.
   When a download finishes (`OnChanged` → `Installed`) for the browsed venue, select it automatically (`SetSelected`).
3. Subscribe to `OnChanged` once (store the `FDelegateHandle`, remove it in `NativeDestruct`) and refresh both labels on every event.
   Call `RefreshCatalog()` when Settings opens. Nothing may block or show an error dialog; a failure only changes the label.
4. Text catalog (Azerbaijani): `"Download (%s MB)"`→`"Yüklə (%s MB)"`, `"Download"`→`"Yüklə"`, `"Downloading %d%%"`→`"Yüklənir %d%%"`,
   `"Download failed - try again"`→`"Yükləmə alınmadı - yenidən cəhd et"`, `"Remove"`→`"Sil"`, `" · %s MB"`→`" · %s MB"`,
   `" · not available"`→`" · əlçatan deyil"`. Follow the catalog's existing shape exactly.
5. Test (extend `DominoMainMenuTest.cpp`, keep `Dominonline.MainMenu.VenueSelector` passing as is): add
   `Dominonline.MainMenu.VenueDownloadButtons` that installs a test instance via `OverrideForTest` with
   `BaseUrl="http://127.0.0.1:1"`, `bRequireDownload=true`, a temp `InstallDir` under `Saved/Automation/Venues/`, no-op mount lambdas,
   then: browse to Atelye → selection stays Classic, action label shows `Download`; click action → label shows `Downloading 0%`;
   click again → cancelled, label back to `Download`. Restore with `OverrideForTest(nullptr)` and delete the temp folder.

Write `CODEX_VENUE_DOWNLOAD_UI_RESULT.md` with files and line ranges. Claude runs
`tools/run_automation_filter.ps1 -Filter 'StartsWith:Dominonline.MainMenu+StartsWith:Dominonline.Venues'`.
