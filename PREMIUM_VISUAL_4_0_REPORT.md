# DOMINONLINE UNREAL — PREMIUM VISUAL 4.0

Verified 18 October 2026 (Asia/Baku), Unreal Engine 5.8.3, Windows Editor target and real D3D11 standalone rendering.

## Status

- **PASS — subsequent drag-preview correction verified in actual PIE:** The user's screenshot exposed the independent oversized blank `HandDragGhost` path missed by the initial tests. It is now replaced by a normally scaled authored tile actor. Five required values × both endpoints passed routed desktop mouse dragging and actual placement, with 30 real PIE images; 40 regressions also passed. See the [P0 drag root-cause report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/P0_DOMINO_DRAG_PREVIEW_REPORT.md>) for the corrected acceptance evidence and manual steps. The historical stationary-preview checks below alone did **not** establish drag acceptance.
- **PASS (stationary destination previews only):** Selected-tile destination rendering for deterministic `0|0`, `1|5`, `2|6`, `3|3`, `6|6`; both board ends; exact authored faces, orientation, final pose and authoritative state.
- **PASS:** Windows `DominonlineEditor Win64 Development` compilation; 36 relevant automated regressions, zero failures; two final D3D11 fixtures, two successes and zero failures.
- **PASS:** Corrected face illumination, shared menu/game exposure, four matching chairs, compact 540×960 portrait and 1280×720 landscape HUD. Seven portrait hand targets measure 54×75 physical pixels each.
- **BLOCKED:** Exact 720×1280 rendering. This Windows display constrains the viewport to 720×1070; that image is explicitly named as constrained.
- **NOT TESTED / UNVERIFIED:** Physical Android appearance, touch/gyroscope behavior, GPU performance, notches and device safe areas; live host/client networking and production services.
- **FAIL:** None in the final completed build, regression suite or either D3D11 run. Earlier fixture failures from measuring newly rebuilt Slate controls before layout were corrected by measuring on the next frame; the 44-pixel minimum was retained.

## CRITICAL FIX — DOMINO TILE PLACEMENT PREVIEW

### Follow-up — cursor-following drag preview

The initial investigation below concerned stationary board destinations and did not reproduce the cursor-following defect. A later user-supplied PIE screenshot confirmed it. The independent `HandDragGhost` Slate leaf copied default `0|0` values when constructed; its later `Configure` call changed UWidget data without updating that leaf. Its fixed 72×108 Canvas size also differed from board-tile dimensions.

The follow-up removes that UI ghost, passes the exact press-time `GestureTile` to the shared authored world tile actor, derives the felt plane/normal dimensions from the board presenter, and uses the exact oriented destination pose at either legal endpoint. Live Slate face bindings are also corrected. No game rule, backend or domino asset was changed. The new Editor-only regression dispatches the standard desktop mouse cursor's down/move/capture/up events through the real hand surface in `WorldType::PIE`, confirms through the authority and records free-drag, endpoint and placed frames.

**Current result: PASS in Windows PIE/D3D11, 1 interactive test plus 40 regressions, zero failures.** Representative actual `2|6` evidence: [held drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Left_FreeDrag.png>), [left endpoint `6|2`](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Left_Endpoint.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/P0DragPreview/PIE/After_26_Left_Placed.png>). Full source references, all five cases, limits and repeat instructions are in [P0_DOMINO_DRAG_PREVIEW_REPORT.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/P0_DOMINO_DRAG_PREVIEW_REPORT.md>).

### Investigation and root cause

The reported giant white/blank preview was **not reproduced verbatim** in the captured baseline. In the deterministic baseline, HUD selection and the generated `2|6` target already held the correct values. Therefore, there is no evidence that the domino rule engine substituted `0|0`, and this report does not attribute the original screenshot to one conclusively reproduced fault.

The trace found three presentation problems worth correcting:

1. **Independent preview renderer:** The previous placement widget painted a filled Slate quad with separately drawn fixed-size dots and divider. Confirmed tiles used an authored per-value mesh and material. The preview had a different representation and screen-space sizing behavior from the final tile. It now renders the same `ADominoTileActor` and exact board transform used by confirmed tiles; Slate draws only the green legal-destination outline.
2. **Initialization lost tile identity:** `SetPips` did not preserve an explicit visual identity before `BeginPlay`, and V2 initialization selected the `00` face. An early/deferred value assignment could be replaced during initialization. The actor now stores ordered pip values immediately and reapplies them after its assets are ready. A dedicated regression exercises this ordering for all five required cases.
3. **Stale physical hand faces:** Physical hand actors were refreshed only when the hand count changed. Replacing a hand with another hand of equal length could preserve old visual values. Each reused actor now compares its displayed values with the current private hand and updates when necessary.

This is a **presentation/lifecycle and stale-state correction**. No domino legal-placement, scoring or turn-progression implementation was changed for this fix.

### Pipeline verified

- **Identity:** The hand widget's selected index resolves to the exact `DisplayedPrivateHand` entry. The destination carries that identity, ordered negative/positive pips, input revision and world transform.
- **Selection transfer:** Both legal sides receive values from `GetPlacementPreview`; swapping selected tiles refreshes their faces. Invalid values, mismatched identity and invalid transforms cannot initialize a preview actor.
- **Mesh and orientation:** The preview uses the existing `SM_Domino_00` through `SM_Domino_66` authored assets. `SetPips` selects the correct normalized asset and preserves ordered face orientation. The cube body and duplicate procedural dots/divider are hidden on the pack path.
- **Scale and position:** The actor receives the actual board-preview transform, including `PlacedTileScale`. Tests compare the full transform with the final board tile, rather than accepting an independently sized white rectangle.
- **Materials/UVs:** The pack path uses its existing default material; previews reset selected state. Existing authored pip geometry/UV/material-slot regression passes. No missing pip texture or incorrect UV/material slot was established, and no domino mesh, texture or material asset was changed in this pass. The pack path does not generate a fresh dynamic material instance on every selection.
- **Reuse/cancel:** At most two local transient, nonreplicated, noncolliding preview actors are reused. Every update hides the previous actors and sets current ordered pips and pose. Empty targets hide both; releasing the widget destroys them. HUD destruction also clears targets.
- **Confirmation:** Existing input-revision and legality rechecks still run immediately before the left/right request. Illegal confirmation leaves board and turn unchanged. The authority receives the original hand index; the preview actors do not submit moves or alter state.
- **Desktop/mobile:** The same actor identity/mesh/transform code is shared. Tile primitives retain lighting channel 0, with an additional table-fill channel on desktop. Android rendering itself remains unverified; Windows aspect-ratio screenshots are not Android evidence.

### Deterministic results

All of the following passed for **each of `0|0`, `1|5`, `2|6`, `3|3`, `6|6`**:

- Selected index and both selected values remain correct.
- Pre-`BeginPlay` values select the exact authored face after initialization.
- Both left and right destinations carry the exact identity and correctly ordered pips.
- Rendered preview has the authored mesh, normal board scale and exact destination transform.
- Both sides confirm through `ADominoGameMode::TryPlayTile` in a separate authoritative fixture.
- Exactly one tile leaves the hand; public board state retains the physical values; final pose and pips equal the preview; the turn advances to the next seat.
- A bot with that tile as its only legal move places the correct identity.
- Repeated pooled selections update values without stale faces. Double tiles use the proper crosswise board orientation; actual `0|0` correctly has no pips.

Additional passing assertions cover cancel/hide, equal-count hand replacement, wrong-end rejection, no preview for an illegal tile, unchanged board/turn on rejection, and existing scoring/initial-13-point rules.

The D3D11 screenshots use a paused presentation fixture with the fixed seven-tile hand `[00,15,26,33,66,11,44]`. Each case exposes both ends around a matching seed double. These synthetic presentation boards are not claimed as complete unique-tile deals. The separate authoritative matrix uses nonduplicate legal board contexts and actual GameMode placement/bot methods. The long-chain visibility fixture is also synthetic and tests rendering, not a legal 28-tile deal.

### Real Unreal before/after evidence

These are direct engine screenshots, without paint-over or generated imagery. `Before` preserves the original preview renderer; `P0After` preserves the correction **before** the later lighting/HUD changes, allowing a comparable preview-only comparison. The final images also include Premium Visual 4.0 lighting/HUD changes.

- `1|5`: [before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/Before/Preview_15_Landscape_1280x720.png>), [P0 after](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/P0After/Preview_15_Landscape_1280x720.png>), [final preview](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/Preview_15_Landscape_1280x720.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/Placed_15_Landscape_1280x720.png>).
- `2|6`: [before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/Before/Preview_26_Landscape_1280x720.png>), [P0 after](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/P0After/Preview_26_Landscape_1280x720.png>), [final preview](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/Preview_26_Landscape_1280x720.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/Placed_26_Landscape_1280x720.png>).
- `6|6`: [before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/Before/Preview_66_Landscape_1280x720.png>), [P0 after](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/P0After/Preview_66_Landscape_1280x720.png>), [final preview](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/Preview_66_Landscape_1280x720.png>), [placed](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/Placed_66_Landscape_1280x720.png>).

`Preview_00`, `Preview_33` and matching `Placed_00`, `Placed_33` are also present in each evidence folder. In preview screenshots, both highlighted end choices are visible; they are candidate destinations, not two committed copies of the tile.

**Remaining P0 limitations:** The exact initial giant-white symptom was not reproduced as reported. Windows deterministic assertions and rendered cases pass; physical Android and a remote multiplayer client have not been verified.

## Face/lighting investigation and changes

### Findings

The actual Young/Mature/Elder skeletal mesh skin slots resolve to `M_P0_*_Skin` under `FinalP0Closure2/Characters/Materials`. Inspection found proper sRGB skin albedo textures and linear normal/response textures, opaque Default Lit shading, specular 0.16 and moderately rough skin response. Albedo contains eyebrows, lips, stubble and warm skin color. Runtime tint values are close to neutral. There was no flat-white replacement albedo or missing-face texture to repair.

The previous combination of overlapping table/room/seat illumination and +1.85 exposure compensation washed out the faces. The original normal contribution of 0.08 also suppressed facial relief. The correction targets lighting overlap and modest surface detail; it does not darken every skin base color or replace the character architecture.

### Shared lighting

- Shared menu/game exposure compensation is now **+1.35**, reduced from +1.85. No camera-specific brightening profile was introduced. Bloom remains 0.04 and vignette 0.055.
- Existing desktop key: 1100 intensity, 5200 K. Existing seat fill: 450, 5800 K.
- Existing background fill: 2500, 5100 K on **room-only channel 1**. Environment surfaces and chairs receive this fill; the separate gameplay characters do not.
- Existing front-end table fill is repurposed as **table-only channel 2** at 1000, 5200 K, radius 445. Hero felt/wood, dominoes and relevant tea props receive it; faces do not. It is shared by menu and gameplay.
- Practical sconces use 3300 K, the pendant glow 4000 K, and niche/background points 4100 K. These preserve warm practical accents while reducing the overall orange cast.
- Mobile quality retains the existing channel-0 point fallback at 1200, 5100 K, radius 760; desktop rect fills and additional desktop glows are disabled there. Mobile does not depend on channels 1/2 for basic visibility.
- No new light components, shadow-casting lights, GI systems, translucent overlays or larger textures were introduced. Existing desktop chair shadows remain; the mobile profile disables those chair shadows.

### Character materials

Only the normal-response blend constant in the three existing skin materials changed: **0.08 → 0.18**. Albedo, runtime tint, texture sizes, UVs, specular, roughness, character meshes, animations and seat anchors remain unchanged by this pass. No new subsurface or expensive character system was added. Clothing readability improved through the shared lighting; no clothing material asset needed alteration.

The final images retain a stylized character presentation. They demonstrate warmer skin, readable facial contours and controlled highlights; this is not a photorealism claim.

Audit artifacts:

- [Baseline material audit](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/Before/material_audit.json>).
- [Final material/light audit](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/material_audit.json>) — confirms +1.35 exposure, actual assignments, textures, light intensities, channels and shadow flags.
- [Skin adjustment manifest](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/skin_adjustments.json>); original three material assets retained in `Saved/PremiumVisual4/BaselineAssets`.

## Portrait HUD

At the existing 720-unit portrait design width:

- Score panel height reduced 90 → 62; turn panel 106 → 90. The status stack now ends at design Y=254 rather than 324, recovering 70 design units (52.5 pixels at 540-pixel width).
- Across-table seat card moved Y=330 → 262; portrait seat cards reduced 66 → 54 high.
- Hand panel reduced 216 → 200 high; Pass/camera control region moved down by 16 design units. All seven faces remain readable.
- Initial-13-point detail shares the portrait status line; landscape keeps its existing line break. Score, set/target information, timer/turn, player identity, Pass and camera controls remain.
- V2 tile buttons receive explicit padding around the existing face. The rendered 540×960 geometry check reports **54×75 physical pixels for every one of the seven targets**, with all targets inside the viewport.
- Cancelling clears selection feedback and preview targets. Empty feedback is collapsed, removing the stray `OK:` line.

Existing protected UI regions and camera gesture routing remain active. Desktop aspect tests verify layout and selection routes; device safe-area insets and physical touch comfort remain unverified until device testing.

## QA diagnostics

The existing read-only **PREMIUM TABLE / GAMEPLAY VISUALS** panel now includes the actual three character skin base-material assignments and runtime color tints, alongside lighting profile, exposure, camera mode, desktop/mobile quality and menu/game furniture consistency. No diagnostic action mutates a match or account. The existing QA safety-gate regression passes.

## Source files and assets modified by this pass

The checkout already contained extensive unrelated tracked and untracked work. This list describes this pass, not the full repository diff.

- `Source/Dominonline/Domino3DPrototype.h` and `.cpp` — retained visual identity, initialization order, shared tile lighting channel.
- `Source/Dominonline/DominoPlacementWidget.h` and `.cpp` — selected identity/world pose in targets; pooled actual tile previews; outline-only Slate painting; cleanup.
- `Source/Dominonline/DominoPlayerController.cpp` — equal-count physical hand refresh; `.h` — test-only friend access.
- `Source/Dominonline/DominoGameMode.h` — test-only friend access. No rule or server action implementation changed.
- `Source/Dominonline/DominoCafeHUD.cpp` — target identity/transform transfer, portrait layout/feedback spacing.
- `Source/Dominonline/DominoPrototypeHUDWidget.cpp` — selection cleanup, empty feedback handling, V2 button padding.
- `Source/Dominonline/DominoCafeEnvironmentV2.cpp` and `DominoPremiumTablePresentation.h` — shared lighting/exposure configuration.
- `Source/Dominonline/DominonlineQAControlCenter.cpp` — read-only skin diagnostics.
- `Source/Dominonline/DominoPreviewVisualTest.cpp` — three new deterministic P0 tests.
- `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp` — deterministic D3D11 preview/placed evidence, face angles, constrained-resolution reporting, portrait hit-target checks.
- `ArtSource/ThirdParty/inspect_pv4_materials.py` and `configure_pv4_skin.py` — auditable material inspection and targeted adjustment.
- `Content/Art/V2/FinalP0Closure2/Characters/Materials/M_P0_Young_Skin.uasset`, `M_P0_Mature_Skin.uasset`, `M_P0_Elder_Skin.uasset` — normal blend only.
- This report. Generated screenshots, logs, original-source/material backups and automation exports are under `Saved/PremiumVisual4`, `Saved/Logs` and `Saved/Automation`.

## Verification and evidence

### Completed runs

- **PASS — Windows Editor build:** `Build.bat DominonlineEditor Win64 Development`, `-NoHotReloadFromIDE -NoXGE -MaxParallelActions=2`. Normal `UnrealEditor-Dominonline.dll` linked successfully. [Build log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Logs/PV4_Build_Final.log>).
- **PASS — 36 automated regressions, 0 failed:** [JSON report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Automation/PV4Final/index.json>), [log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Logs/PV4_Regression_Final.log>). Includes all three new preview tests, pack presentation, touch destination/revision routing, placement alignment, furniture/transitions, lighting scalability, initial-13-point/scoring scenarios, bots, auto-move, game flow, HUD, drag routing, local-seat camera mapping, menu routes/responsiveness, orientation and QA safety.
- **PASS — final gameplay D3D11, 1 test, 0 failed:** `-PremiumGameplayVisual -Visual4`, real `-d3d11 -game`, 25 screenshots. [JSON report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Automation/PV4VisualFinal/index.json>), [log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Logs/PV4_D3D11_Final.log>). Covers five preview/placed pairs, short/long chains, local seat mappings, portrait/landscape, faces, four chairs, QA and menu return. Synthetic account transport and memory session storage preserve the fixture Coin balance and XP.
- **PASS — final menu D3D11, 1 test, 0 failed:** `-PremiumMenu31Visual`, real `-d3d11 -game`, 11 screenshots copied to `Saved/PremiumVisual4/MenuAfter/Screens`. [JSON report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Automation/PV4MenuFinal/index.json>), [log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Logs/PV4_D3D11_MenuFinal.log>). Covers wide/hero menu views, play modes, settings/account shortcuts, two local menu/game/menu cycles and preserved mocked XP/coins. Original Premium Menu 3.1 screenshots were backed up to `Saved/PremiumVisual4/BeforeMenu/Screens` and restored to their original folder after copying the new evidence.
- **PASS — final material/light audit:** `PV4_MATERIAL_AUDIT_READY`, +1.35 exposure assertion. [Audit log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Logs/PV4_MaterialAudit_Final.log>).
- **PASS — working-copy checks:** `git diff --check` for touched tracked sources reports no whitespace errors; the Git index contains zero staged files.

The earlier P0-only checkpoint also passed 21 regressions plus one rendered fixture before cosmetic work (`Saved/Automation/PV4P0` and `PV4P0Visual`).

### Screenshot guide

- **Before lighting/faces:** [previous matching seated gameplay](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumGameplayTable1/Screens/02_Gameplay_Seat0_Landscape_1280x720.png>), at the previous +1.85 exposure.
- **After same gameplay angle / three opponents:** [seat 0](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/02_Gameplay_Seat0_Landscape_1280x720.png>). Camera composition matches the earlier task; exposure intentionally changes as documented above.
- **Face inspection:** [left](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/12_Faces_Left_Landscape_1280x720.png>), [right](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/13_Faces_Right_Landscape_1280x720.png>), [close, HUD temporarily hidden](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/14_Faces_Close_Landscape_1280x720.png>).
- **Four chairs / wide environment inspection:** [gameplay environment](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/08_Gameplay_FourChairs_BrightCafe_1280x720.png>) with gameplay furniture active and HUD temporarily hidden.
- **Menu hero view and return:** [menu reference](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/00_Menu_Reference_Landscape_1280x720.png>), [menu after gameplay](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/10_Menu_Return_Landscape_1280x720.png>).
- **Wide menu and close menu table:** [wide café with menu](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/MenuAfter/Screens/00_Wide_Lounge_Portrait_540x960.png>), [hero table with menu](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/MenuAfter/Screens/01_Hero_Table_Portrait_540x960.png>), [wide environment detail](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/MenuAfter/Screens/10_Environment_Details_Landscape_1280x720.png>). Equivalent previous images are retained under `Saved/PremiumVisual4/BeforeMenu/Screens`.
- **Overhead / landscape HUD:** [short chain](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/01_Gameplay_ShortChain_Landscape_1280x720.png>), [long chain](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/07_Gameplay_LongChain_Landscape_1280x720.png>).
- **Portrait HUD:** [540×960 short](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/04_Gameplay_ShortChain_Portrait_540x960.png>), [540×960 long](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/06_Gameplay_LongChain_Portrait_540x960.png>), [constrained 720×1070](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/11_Gameplay_Constrained_720x1070.png>).
- **Read-only QA:** [diagnostic screen](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PremiumVisual4/After/09_QA_PremiumGameplayVisuals_1280x720.png>).

### Limits and preserved systems

No Android build, cook, package or signing operation was performed. Android performance and appearance remain **UNVERIFIED**. There was no live matchmaking/host-client session, production account/reward operation or deployment. Backend configuration, secrets, Supabase data and the multiplayer-pilot state were not changed by this pass. Existing uncommitted/untracked project work was preserved; no Git staging or commit was performed.

Windows rendered fixtures use the existing real menu/game/HUD with isolated mocked authentication. They validate presentation and selected input routes, not every possible account, cosmetics, tournament or remote-service flow. Scoring, bot and turn confidence comes from the named authoritative/unit regressions, not from a synthetic screenshot alone.

Recommended device follow-up: select the five fixed tile cases, alternate ends and cancel repeatedly on an Android device; confirm correct preview/placed faces and usable hand targets with actual safe-area insets; compare mobile lighting and GPU cost before approving Android visuals.
