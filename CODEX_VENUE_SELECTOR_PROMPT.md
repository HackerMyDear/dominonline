# Codex task: venue selector button in Settings (2026-11-19)

Owner added three new café venues (Atelye, Göl Sahili, Nar Həyəti). Claude wrote the engine side and is building/testing it:

- `Source/Dominonline/DominoVenues.h/.cpp` — read the header first. API you use:
  - `DominoVenues::All()` — list of `FVenueInfo{Id, DisplayName, MeshPath}`; index 0 = `Classic` (the default café).
  - `DominoVenues::GetSelected()` — saved choice, falls back to `Classic`.
  - `DominoVenues::SetSelected(FName Id, UWorld* World)` — saves and applies live (pass `GetWorld()`).
- Venue is **local and cosmetic only**: no server, no gameplay, no rules. Default stays `Classic`.

Your job: let the player pick the venue in the main-menu **Settings** screen.

## Hard rules
- Do NOT build or run Unreal (no UnrealBuildTool, no UnrealEditor, no automation tests). Claude builds and tests; a build may be running.
- Do NOT edit `DominoVenues.h/.cpp`, `DominoVenuesTest.cpp`, `DominoPlayerController.cpp`, anything in `Config/`, `Content/`, `ArtSource/`.
- These files already contain other people's uncommitted changes. Only ADD your lines; never revert, reformat or reorder existing code.
- Do not commit. Do not package.

## Files you may change (only these)
1. `Source/Dominonline/DominoCafeMenu.cpp` — in the Settings block where `ExtraButton(TEXT("TableClothToggle"), TableClothLabel)` is built
   (around line 390), add one more: `ExtraButton(TEXT("VenueToggle"), VenueLabel)->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleVenueClicked);`
2. `Source/Dominonline/DominoMainMenuWidget.h` — `UPROPERTY(Transient) TObjectPtr<UTextBlock> VenueLabel;`, `UFUNCTION() void HandleVenueClicked();`,
   a private `void RefreshVenueLabel();`, and a test hook next to the others: `FText GetVenueLabelForTest() const;` (or similar, under the existing
   `#if WITH_DEV_AUTOMATION_TESTS` pattern if the header uses it for test hooks).
3. `Source/Dominonline/DominoMainMenuWidget.cpp` — `#include "DominoVenues.h"`.
   - `HandleVenueClicked()`: cycle to the next entry of `DominoVenues::All()` after `GetSelected()` (wrap around), call
     `DominoVenues::SetSelected(Next, GetWorld())`, then `RefreshVenueLabel()`. Play the same click/feedback sound the TableCloth button uses, if any.
   - `RefreshVenueLabel()`: text = `DominoText::Format(TEXT("Venue: %s"), DominoText::String(Info.DisplayName))` (follow how `TableClothLabel`
     is formatted/refreshed — copy that pattern exactly, including where it is refreshed when Settings opens and when the language changes).
4. `Source/Dominonline/DominoTextCatalog.inl` — Azerbaijani entries, same format as neighbours:
   - `"Venue: %s"` → `"Məkan: %s"`
   - `"Classic Café"` → `"Klassik kafe"`
   - `"Atelye"` → `"Atelye"`
   - `"Lake Shore"` → `"Göl Sahili"`
   - `"Pomegranate Courtyard"` → `"Nar Həyəti"`
   (If the catalog has other languages per entry, follow its exact shape.)
5. `Source/Dominonline/DominoMainMenuTest.cpp` — add one new automation test `Dominonline.MainMenu.VenueSelector` that: guards
   `GGameUserSettingsIni` to a temp ini (copy the `TempIni` pattern from `DominoAdsWidgetTest.cpp`), opens Settings
   (`ShowSettingsForTest()`), checks the label shows the classic café first, clicks the handler 4 times and checks it cycles
   Classic → Atelye → GolSahili → NarHeyeti → Classic via `DominoVenues::GetSelected()`. Do not change existing tests.

## Done when
- Code is written exactly within the files above; nothing else touched.
- Write `CODEX_VENUE_SELECTOR_RESULT.md`: files changed, line ranges, anything unsure. Claude will build and run
  `tools/run_automation_filter.ps1 -Filter 'Dominonline.MainMenu+Dominonline.Venues'`.
