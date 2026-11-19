# Codex task: landscape follow-up (2026-11-19)

Context: your uncommitted landscape-only / menu / frosted HUD work from 2026-11-18 was reviewed.
Editor build OK, regression 57/57, GAME002B and Master10 rendered fixtures pass. Two small things remain.
Do NOT build or run Unreal; Claude builds and tests. Do not commit. Touch only the files named below.

## 1. Stale PremiumGameplay fixture (Source/Dominonline/DominoAndroidHotfixVisualTest.cpp, UpdatePremiumGameplay)

`Dominonline.PremiumGameplay.Visual.Runtime` (run with `-PremiumGameplayVisual`) fails at Phase 10:
"All seven visible hand slots accept selection" / "Selected hand slot is the requested tile ... was -1" for every slot.

Cause: Phase 7 makes it the local player's turn (SeatIndex=2, CurrentPlayerIndex=2). In the café layout,
`UDominoPrototypeHUDWidget::TrySelectHandIndex` refuses a non-playable tile on the local turn (shake + "does not match"),
so none of the 7 tiles is selectable. Phases 9+ also still switch to Portrait 540x960, but the game is now landscape-only.

Fix the fixture, not the HUD rule:
- Make the hand-inspection check run when it is NOT the local player's turn (set CurrentPlayerIndex to another seat
  before the loop and restore it after), so every slot is selectable while waiting; keep the "no drag move submitted" check.
- Add one check that on the local turn a non-matching tile is refused (TrySelectHandIndex returns false) — that is the intended rule.
- Replace the portrait phases (Portrait orientation + 540x960 / 540x1200 resizes and their captures) with landscape
  equivalents (e.g. 1280x720 and a phone-like 2000x920), renaming the captures accordingly. Keep phase numbering consistent.

## 2. In-game frosted menu balance (Source/Dominonline/DominoCafeHUD.cpp)

At 2000x920 the left column "KAMERA VƏ İDARƏETMƏ" holds only 2 buttons and is half empty, while the right column
holds SƏS (3 rows) + DİL. Move the DİL (language) group into the left column under the camera buttons so both
columns are roughly equal height. No new texts; keep existing widget names used by tests.

## Done when
- Both changes are made; any test referencing moved widgets/capture names is updated.
- Write a short summary of changed files to CODEX_LANDSCAPE_FOLLOWUP_RESULT.md.
