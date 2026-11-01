# GAME-002B rendered visual QA

Date: 2026-10-16 UTC / 2026-10-17 Asia/Baku. Engine: 5.8.3. Real Windows game session using Direct3D11; NullRHI is refused by this fixture.

## Final evidence

**PASS — rendered automation and reviewed UI layout**, with the explicit 3D/live-integration limits below.

- Test: `Dominonline.GAME002B.Rendered.Review`.
- Final binary: successful `Saved/Logs/GAME002B_Build_Acceptance.log` build, before this run.
- Test log: `Saved/Logs/GAME002B_Rendered_Acceptance.log`.
- Completion: `Result={Success}`, 2026-10-16 20:00:25 UTC; one test performed, zero automation-controller errors.
- Original screenshots: `Saved/GAME002B/Rendered_20261016_195750/`.
- Exact file list: [manifest](Saved/GAME002B/Rendered_20261016_195750/manifest.md).
- PNG dimensions, byte sizes and SHA-256 hashes: [inventory](Saved/GAME002B/Rendered_20261016_195750/inventory.json).
- 43 PNGs: 14 at 1280×720, 14 at 1600×900, 14 at 1920×1080, one native windowed-fullscreen capture at 1680×1050. PNG header dimensions were read independently of the automation viewport assertions.

At each of the three windowed resolutions, the 11 screen types are:

- `00_MainMenu`
- `01_Profile`
- `02_MainSettings`
- `03_OverheadHUD`
- `04_SeatedHUD`
- `05_InGameSettings`
- `06_HandEnd`
- `07_Victory`
- `08_Defeat`
- `09_LevelUp`
- `10_QAControlCenter`

Profile, game settings and hand-end also have `_Scrolled` captures at each resolution. The standalone fullscreen filename is `1680x1050_QA_WindowedFullscreen.png`.

## Inspection results

- **PASS — main menu:** preserved illustrated logo, balanced play card, distinct lower navigation, readable profile name/level/XP/Coin. No critical menu label or action lies outside the rendered viewport.
- **PASS — profile:** full Azerbaijani glyph sample is visible without missing-glyph boxes. Fixed Back remains visible while scrolling. Reopening starts at the top; the previously clipped 1920 heading was re-rendered after the fix. The current composite body font still uses the existing serif fallback for Ə/ə; it is not a newly unified sans-serif font family.
- **PASS — main settings:** heading/content/fixed Back are separated; sound, compact volume controls and both languages are visible at the reviewed desktop sizes. Unsupported Android orientation choices are hidden on Windows.
- **PASS — in-game settings:** content clips inside its ScrollBox; scroll-to-end reveals language actions while Resume/Main Menu remain visible. Reopening resets the scroll offset and reveals the timer notice.
- **PASS — HUD layout:** score, private hand, turn information and camera controls remain in bounds; the board remains visible. Enlarged turn bounds retain the timer/open-end information. Full 3D chain clarity is a separate failure below.
- **PASS — hand-end layout:** winner/reason, both teams, player tiles, awarded/carry explanation and updated score retain a clear hierarchy. Scrolling reveals the next-starter text. The single-line confirmation caption fits its button. The fixture's Continue action has no real controller and is not a pointer-click match-flow test; the actual flow is covered by HandEnd unit tests.
- **PASS — developer rewards:** the actual GAME-001 widget shows test markings, 107:88 +50 XP/+20 Coin, 88:107 +20 XP/+5 Coin, and level-up to Level 2 with 40/100 XP and 60 XP remaining. XP progress and navigation remain in the fixed footer. Screenshots show completed animations; logic tests cover progression, and no video or frame-time benchmark is claimed.
- **PASS — QA layout:** sidebar/workspace have bounded scrolling and the footer stays visible. Selected module, environment/profile restrictions and test/activity status are readable. The actual dashboard correctly displays BLOCKED outside PIE; this is not acceptance of every QA module workflow.
- **PASS — tested keyboard behavior:** a real Slate Escape event closes focused game settings. Normal focus restoration is implemented. Mouse callbacks/focusable controls were inspected and covered by relevant unit contracts; exhaustive manual pointer/gamepad traversal is NOT VERIFIED.

Examples:

![1280×720 main menu](Saved/GAME002B/Rendered_20261016_195750/1280x720_00_MainMenu.png)

![1280×720 game settings](Saved/GAME002B/Rendered_20261016_195750/1280x720_05_InGameSettings.png)

![1920×1080 level-up preview](Saved/GAME002B/Rendered_20261016_195750/1920x1080_09_LevelUp.png)

## Defects found and repaired through rendering

Early review found an oversized empty main-settings modal, profile Back below the scroll fold, wrapped hand confirmation, hidden level-up XP remainder, narrow camera captions, overflowing turn hints and retained scroll positions after reopening. These were repaired and the final build was re-rendered.

The first two 1920 requests were clamped to 1680×1050 and failed actual-size assertions. Their historical folders/logs are retained but are not final 1920 evidence. The test now expands only its own native SWindow maximum size and uses ForceRes; the 1920×1080 client render can extend beyond the physical 1680×1050 monitor. No OS display change, image upscaling or production window-policy change was used. Native borderless fullscreen was separately rendered at the actual desktop size.

## Remaining defects and coverage limits

- **FAIL — full board-face visual clarity:** the synthetic D3D11 14-tile chain shows green/dark breakup around some dense pip faces, especially in the seated view. It remains visible in final screenshots. Only one board visualizer was present; duplicated fixture visualizers were ruled out. The exact asset/rendering cause is NOT VERIFIED. This phase preserved the requested domino meshes/materials and does not claim a full 3D art-quality PASS.
- **BLOCKED — complete live result navigation/outcome:** current GAME-001 receipts lack verified final scores/win-loss/rematch context. Preview animation replay is implemented; production rematch integration is not. See `GAME002B_REWARD_UI.md`.
- **NOT VERIFIED — all QA actions in actual PIE:** final dashboard rendering is from the real widget in the isolated game test world. Safety gates are separately tested. Existing partial modules remain partial.
- **NOT VERIFIED — physical mobile, controller hardware, exclusive fullscreen, 1366×768/2560×1440/3440×1440 rendered images and live online timer:** responsive logical tests cover the desktop/mobile design presets; they are not physical-device or rendered acceptance.

## Isolation and test meaning

`-Game002BVisual` is an explicit Windows Editor automation flag. It suppresses normal protected-store creation and account restoration before the fixture installs in-memory transport/store services. The displayed account is fake Əli Şahin · QA. Login/profile/progression responses are local fixtures. Final assertions confirm unchanged profile XP/Coins, unchanged store write count and unchanged network-send count after fixture setup.

The test starts an actual offline match to verify that opening settings does not pause its clock or alter its authoritative turn deadline. Only afterward does it pause its disposable world and substitute a connected chain built with the real pure board-placement rules for visual review. This is not a real 14-move multiplayer integration run. Hand-end and reward screens reuse the actual widgets; simulated values remain presentation inputs.

## Reproduce the complete rendered review

Close other Editor instances before rebuilding. From the project directory, run the following after a successful Editor build. It opens a visible temporary rendered game window and exits when the automation queue finishes:

```powershell
$game002bArgs = '"C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject" /Game/Maps/CafeGameplay_V2 -game -d3d11 -windowed -ForceRes -unattended -nop4 -nosplash -Game002BVisual -ExecCmds="Automation RunTests Dominonline.GAME002B.Rendered.Review" -TestExit="Automation Test Queue Empty" -abslog="C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Saved\Logs\GAME002B_Rendered_Recheck.log"'
Start-Process -FilePath 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -ArgumentList $game002bArgs -WindowStyle Normal -Wait
```

A new timestamped folder appears in `Saved/GAME002B/`. Check `Test Completed. Result={Success}` and the actual screenshot dimensions; an exit code alone is insufficient. Keep `-Game002BVisual` on this automated fixture launch so it cannot restore the developer's ordinary account.

For interactive developer controls, use **New Editor Window (PIE)** with **Net Mode → Play Standalone**, then `DominoQA` or `DominoPreview` as described in the master report. The separate-process Standalone Game mode is not PIE and intentionally does not authorize QA controls.
