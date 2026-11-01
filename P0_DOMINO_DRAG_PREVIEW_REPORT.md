# P0 — DOMINO DRAG PREVIEW ROOT-CAUSE FIX

18 October 2026 · Dominonline · Unreal Engine 5.8.3 · `CafeGameplay_V2`

## Acceptance status

**PASS — actual mouse dragging verified in Windows PIE/D3D11.** The final `Dominonline.P0.DragPreview.PIE` run passed with zero failures. All five required values were held, moved across both endpoint choices, and placed on both ends through the real Slate hand surface and authoritative request path. Thirty real PIE screenshots record free drag, endpoint preview and final placement. The `2|6` held face, normal size and final placement were inspected visually, as were `1|5`, `3|3` and `6|6`.

This is engine-driven desktop mouse automation using Slate's standard desktop cursor index, mouse capture and normal hand handlers. It is not a direct HUD selection call, an actor-only unit check or a physical Android test. A separate human repeat on the user's machine remains useful; the precise steps are below. The preceding Premium Visual 4.0 stationary-target checks alone did not establish this acceptance criterion.

## Confirmed source defect

The oversized blank tile in the user's screenshot is the **cursor-following UI `HandDragGhost`**, independently of the green outlined board destinations corrected in the preceding pass.

The old flow was:

1. `BuildCafeWidgetTree` creates `UDominoTileFaceWidget` named `HandDragGhost` with default `Top=0`, `Bottom=0` and fixed Canvas size **72×108 design units**.
2. Its `RebuildWidget` constructs `SDominoTileFace`. `Construct` copies the initial values into plain integer members. The leaf is already built before a later drag starts.
3. `SDominoHandGesture` captures the left mouse press and routes movement to `MoveHandPointer`.
4. Once classified as a board drag, the HUD correctly resolves `DisplayedPrivateHand[GestureHandIndex]` and calls `HandDragGhost->Configure(Tile.Left, Tile.Right, true)`.
5. `Configure` changes only the UWidget members. It neither updates the existing Slate leaf nor invalidates its cached painting. The leaf therefore continues painting **0|0**, while the HUD and legal destinations contain the real selected value.
6. The ghost follows the cursor at a fixed UI offset with its fixed Canvas size. It never uses the placed tile's board transform, authored mesh dimensions or perspective. That explains the oversized blank ivory body and divider.

The normal hand faces work because their values are configured **before** their Slate leaves are constructed. Confirmed table tiles work because they use the authored per-value `ADominoTileActor` path. No missing pip texture, bad mesh material slot or authority-side substitution is needed to cause this particular failure.

Relevant source references:

- [Original leaf copies constructor-time values](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/BeforeSource/DominoTileFaceWidget.cpp:15>) and [original `Configure` updates only the UWidget](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/BeforeSource/DominoTileFaceWidget.cpp:69>).
- [Original fixed-size ghost construction](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/BeforeSource/DominoCafeHUD.cpp:40>).
- [Corrected live face configuration](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoTileFaceWidget.cpp:71>) and [bound Slate attributes](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoTileFaceWidget.cpp:78>).
- [Current drag identity/position forwarding](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPrototypeHUDWidget.cpp:958>), [pointer movement](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPrototypeHUDWidget.cpp:1003>) and [shared world-space preview configuration](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPlacementWidget.cpp:133>).
- [Existing board placement transform/orientation](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/Domino3DPrototype.cpp:65>) is reused without changing rules.

## Why the previous fix missed it

The earlier fix addressed `UDominoPlacementWidget`'s **stationary legal destinations**, pre-BeginPlay tile initialization and equal-count physical-hand refresh. Its D3D11 fixture selected tiles by calling `TrySelectHandIndex`; the tests for drag classification/request routing did not hold and move a mouse through `SDominoHandGesture`. The independent `HandDragGhost` path was never shown by those screenshots.

The previous overall P0 claim was too broad. `PREMIUM_VISUAL_4_0_REPORT.md` has been corrected to distinguish those historical stationary-preview results from actual drag acceptance.

## Exact implementation changes

- **`DominoCafeHUD.cpp`:** Removes the fixed-size `HandDragGhost` Canvas child. Existing hand faces, HUD layout, Azerbaijani text, Pass and camera controls remain.
- **`DominoPrototypeHUDWidget.h/.cpp`:** Stores the exact physical `GestureTile` at mouse-down. Board drag forwards that identity and the current absolute pointer position to the placement presenter. Private-hand changes cancel stale gestures. Release, invalid drop, capture loss, settings and widget destruction clear the held preview. The removed UI ghost's return/fade is replaced by immediate cleanup of the world preview.
- **`DominoPlacementWidget.h/.cpp`:** Adds one local transient, nonreplicated, noncolliding pooled drag actor using the same spawn/material setup as stationary destination actors. During dragging, candidate faces are hidden and the green legal outlines remain. Away from an endpoint, the pointer ray intersects the felt plane obtained from the board's own opening presentation pose; normal scale/double orientation come from that same pose. The position is constrained to the board's safe felt bounds. At a legal endpoint, the exact destination transform and ordered pips are used. Both preview types and final placement therefore share the authored tile actor/assets; no UI face is painted over the dragged tile.
- **`DominoTileFaceWidget.cpp`:** Also fixes the underlying live-configuration defect: Slate values are weakly bound attributes, and `Configure` invalidates paint. An existing leaf now reads updated pips/selection instead of retaining constructor-time `0|0`. This also protects future legitimate uses of the common hand-face widget.
- **`DominoDragPIETest.cpp`:** Adds a Windows Editor-only real PIE regression, invoked explicitly with `-DominoDragPIE`. It sends Slate mouse down/move/up and capture-loss events through the actual hand surface; it never calls `BeginHandPointer`, `MoveHandPointer`, `EndHandPointer` or `TrySelectHandIndex` directly to simulate a successful drag.
- **`DominoGameMode.h`:** Adds development-test-only friend access for deterministic fixture setup. **No GameMode rule/action implementation changes.**
- **`Dominonline.Build.cs`:** Adds the `UnrealEd` dependency only when `Target.bBuildEditor`, for PIE automation. Android/runtime targets do not link this editor test dependency.
- **Assets:** None changed or added by this follow-up. Existing domino meshes, UVs, material slots, textures, lighting, characters, furniture and animations are reused.

The PIE fixture starts a real local match through the existing menu, then installs a controlled development-only board/hand state in that PIE world. It uses each of the 28 physical tiles exactly once: a legal three-tile cycle with both ends equal, seven known owner tiles, and the remaining 18 tiles spread across opponents. It clears only that isolated fixture's timers between observations and immediately after a submitted move, preventing bots from advancing the frame under inspection. Actual confirmation still travels through the production input/request/authority path. Scoring and bot behavior are covered separately by existing regressions.

## Interactive evidence and regression results

### Final interactive run

- **PASS:** Windows Editor build, normal `UnrealEditor-Dominonline.dll`; [build log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Logs/P0_Drag_Build_Final.log>).
- **PASS:** `Dominonline.P0.DragPreview.PIE`: **1 succeeded, 0 failed, 0 not run**; [automation JSON](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Automation/P0DragPIEAcceptance/index.json>), [D3D11/PIE log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Logs/P0_Drag_PIE_Acceptance.log>).
- **PASS:** **40 regression tests, 0 failed, 0 not run** on the final module; [automation JSON](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Automation/P0DragRegression/index.json>), [regression log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Logs/P0_Drag_Regression.log>). Includes the three prior deterministic preview tests, tile pack/material presentation, placement/touch routing, bots, scoring/initial-13-point cases, turn/game flow, auto-move, hand ordering/drag routing, HUD, cameras, premium furniture, lighting scalability, menu navigation/responsiveness, QA safety, three transport protocol/mock lifecycle tests and replication regression. These transport/replication tests do not establish a live remote UDP session.
- The test asserts `WorldType == PIE`, starts the normal match flow, and dispatches mouse-down, held moves and mouse-up through `FSlateApplication`, `SDominoHandGesture` and the real HUD. Each successful release routes exactly one actual request, adds exactly one tile to the authoritative board, retains the selected physical values and advances the turn to seat 1.
- This is **New Editor Window PIE inside the Editor process**, started with `FStartPIEForAutomationCommand`; there is no `-game` argument. The visible `NetMode: Standalone 0` window label describes the single-player network mode inside PIE, not a substitute standalone-game verification.
- For **`0|0`, `1|5`, `2|6`, `3|3`, `6|6` × left/right**, assertions cover selected identity, authored mesh, initialized material, normal placed scale, exact snapped transform and ordered pips, cleanup after release and subsequent selection/reuse. During every hold the pointer visits the other end before returning to the tested end, exercising rotation/endpoint changes without losing identity.
- Illegal `6|6` on an open-2 board submits no request and leaves the board unchanged. Capture loss cancels the real hand input surface, hides the preview and submits no request.
- The engine screenshots include the actual PIE window title/chrome: **1286×760 image**, with the configured 1280×720 gameplay client. They are not relabeled as clean 1280×720 exported frames. No image editing or compositing was used.

### Screenshot evidence

**Before:** [user's manual PIE reproduction](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/Before_User_PIE.png>), copied unchanged from the supplied screenshot. This is the pre-fix visual baseline; no successful independently automated pre-fix capture is claimed.

**After, actual held mouse drag and release:**

- **`1|5`, left:** [free drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_15_Left_FreeDrag.png>), [endpoint](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_15_Left_Endpoint.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_15_Left_Placed.png>).
- **`2|6`, left:** [free drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Left_FreeDrag.png>), [endpoint, oriented `6|2`](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Left_Endpoint.png>), [placed, same orientation](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Left_Placed.png>).
- **`2|6`, right:** [free drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Right_FreeDrag.png>), [endpoint](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Right_Endpoint.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Right_Placed.png>).
- **`3|3`, right:** [free drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_33_Right_FreeDrag.png>), [crosswise endpoint](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_33_Right_Endpoint.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_33_Right_Placed.png>).
- **`6|6`, right:** [free drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_66_Right_FreeDrag.png>), [crosswise endpoint](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_66_Right_Endpoint.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_66_Right_Placed.png>).
- **`0|0`, left:** [free drag at normal table scale](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_00_Left_FreeDrag.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_00_Left_Placed.png>). A blank face is correct for this identity only.

The same three stages for the remaining sides are present in `Saved/P0DragPreview/PIE` (30 images total). Both the selected hand face and held tile are visible in free-drag captures. At endpoints, the actor uses the final tile pose; it does not keep an artificially large hand-rack size.

### Earlier fixture attempts

Earlier unsuccessful runs are not counted as acceptance passes. The initial PIE setup lost transient play settings during map-loading GC; strong ownership corrected that. A sparse test hand immediately locked the `0|0` board under the real rules; the fixture was changed to a full unique 28-tile distribution rather than altering those rules. The initial mouse helper used pointer index 0, while native desktop mouse input uses `FSlateApplication::CursorPointerIndex`; that mismatch caused spurious reorder events. The accepted run uses the proper desktop index. The mock token response was also completed with the required `token_type` field. Earlier logs/reports and partial screenshots are retained under `Saved/Logs`, `Saved/Automation` and `Saved/P0DragPreview/Attempts`.

## Manual verification

1. Close any older standalone game window. Load the rebuilt Editor module; if the Editor was open during the build, restart it so an old DLL or hot-reload class cannot mask the change.
2. Open `/Game/Maps/CafeGameplay_V2`, start **Play in Editor**, enter a playable match through the existing menu, and wait until dealing/shuffling finishes.
3. During your turn, press a nonzero hand tile and **keep the left button held**. Move upward beyond the hand row. Inspect the held preview before release: both values and the divider must remain visible, at normal table-tile dimensions.
4. While holding, move across the legal left and right destinations. The preview must adopt the corresponding final board pose and ordered face orientation without changing physical identity. A double rotates crosswise where the board layout requires it.
5. Release on a legal destination. Exactly one tile must leave the hand, exactly one correct tile must enter the board, and normal turn progression must continue.
6. Repeat for `0|0`, `1|5`, `2|6`, `3|3`, `6|6`. Use the deterministic PIE automation fixture described in the final verification section when those values are absent from a normal random hand.
7. Start another drag and release away from legal destinations. Verify no move occurs and no preview remains. Repeat after changing the selected tile. Cancel by losing mouse capture or opening the existing game settings; verify cleanup.
8. Check that a tile that matches neither open end cannot be placed. Confirm camera controls, local hand reorder, Pass and Azerbaijani labels still work.

### Repeat the exact deterministic mouse fixture

From PowerShell, with no active PIE session in this new Editor process:

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' `
  'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' `
  -d3d11 -DominoDragPIE -NoAutoSave `
  '-ExecCmds=Automation RunTests ^Dominonline.P0.DragPreview.PIE$'
```

The fixture controls the mouse while running, uses only its isolated local PIE match and overwrites the same 30 evidence filenames. It ends PIE when finished and leaves the Editor open. Review the Automation result and `Saved/P0DragPreview/PIE` screenshots. The acceptance run additionally used `-unattended`, `-nosound`, a report-export path and `-TestExit=Automation Test Queue Empty` to close its dedicated test process.

## Scope and remaining platform limits

Work is confined to this Unreal project. Development-only fixtures use an in-memory mock account and an isolated PIE match, with no production account/session writes. No production service, backend, secret, networking protocol or domino rule change is required. Android packaging and live deployment are excluded; physical Android visuals/touch and a remote UDP match require separate testing. Existing uncommitted/untracked files are preserved and no Git staging/commit is performed.

- **PASS:** Visible desktop held-drag acceptance, build and the final 40+1 tests described above. No remaining blank/nonzero or oversized-preview defect was observed in the accepted run.
- **PASS:** Touched tracked-source whitespace checks report no errors; all 77 local report links resolve; the Git index contains zero staged files. No Editor test process remains running.
- **NOT TESTED:** Physical Android, device touch/gyroscope, mobile renderer performance, actual remote UDP multiplayer and a separate human repeat after loading the new module.
- **Not claimed:** All 28 combinations were not individually captured during mouse drag. The five requested representative values were exercised on both ends; all combinations use the same non-hardcoded actor/asset selection path and the existing 28-asset pack regression passes.
- **Known interaction limit retained:** A release outside the existing legal target radius cancels placement; this fix does not broaden that input or bypass legality checks. Free drag is constrained to the felt's existing safe bounds. Releasing/cancelling hides the preview immediately.
