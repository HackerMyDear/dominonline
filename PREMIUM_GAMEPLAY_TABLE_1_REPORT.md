# DOMINONLINE — Premium Gameplay Table 1.0

Verified in Windows Editor on 2026-10-18 (Asia/Baku), Unreal Engine 5.8.3.

## Implemented result

Gameplay now uses the same walnut table, emerald felt with its existing gold ornament, and four upholstered wooden armchairs as Premium Menu 3.1. The furniture remains active when entering gameplay and returning to the menu. Both presentations use the same exposure and shared lighting profile, with more neutral fills to reduce the previous orange cast.

The existing menu interface, wide-to-table sequence, board coordinate space, player-seat mapping, placement and input code were preserved. Wall artwork was left for the later user-provided replacement task. No new assets were downloaded for this pass.

## Exact assets reused

- Table: `/Game/Art/V2/Furniture/SM_V2_DominoTable_Hero.SM_V2_DominoTable_Hero`.
- Table wood: `/Game/Art/V2/Premium31/Materials/M_PM31_Walnut.M_PM31_Walnut`.
- Felt and its existing decorative appearance: `/Game/Art/V2/Materials/Instances/MI_V2_TableFelt.MI_V2_TableFelt`.
- All four hero chairs: `/Game/Art/V2/Premium31/Meshes/SM_PM31_LoungeChair.SM_PM31_LoungeChair`.
- Chair materials: `/Game/Art/V2/Premium31/Materials/M_PM31_ChairLegs.M_PM31_ChairLegs` and `M_PM31_ChairPillow.M_PM31_ChairPillow` in the same folder.
- Existing parquet, timber panels, sconces, tea props, textile wall decorations and background furnishings remain part of the same cafe.

The actual table was already shared by the menu and game. The previous discrepancy was the front-end visibility swap that hid the premium chairs during a match. This pass replaces that swap with one shared furniture configuration. Existing third-party provenance remains in [THIRD_PARTY_ASSET_CREDITS.md](THIRD_PARTY_ASSET_CREDITS.md).

## Alignment, chairs and input safety

`DominoPremiumTablePresentation.h` defines the shared visual asset paths and chair transforms. It does not change logical board or player-seat values.

The table remains floor-centered at local position `(0,0,0)`, rotation `(0,0,0)`, scale `(0.96,1.248,1)`. The existing felt top is at Z=74.9 cm. Tile layout adds half the existing 0.9 cm tile height, so placed tile centers remain at Z=75.35 and tops at Z=75.8. The unchanged input projection plane is Z=75.8. Felt extents are approximately 47.04 × 61.152 cm on each side of the center; the existing long-chain layout fits inside that surface.

The logical local/across seat distance remains 85.76 cm; left/right remains 101.888 cm. The larger imported chairs sit 24 cm farther outward, at local/across X=±109.76 and left/right Y=±125.888, with yaw -90/90/0/180 degrees. Their imported +Y front faces inward. This moves visual furniture without moving character anchors, authoritative seat indices or team relationships.

All four premium chairs remain visible in menu and gameplay. The legacy hero chairs are hidden when all four imported chairs load. The table and chairs use NoCollision, ignore trace channels and generate no overlap events, so they cannot intercept tile selection, placement rays or camera sweeps. The existing camera remains above the chair backs. No chair fade or local seat-ownership change was needed in the inspected views.

## Lighting and scalability

Menu and gameplay now share fixed exposure bias +1.85 EV. Previously the menu used +1.52 and gameplay +1.15, causing an obvious drop when entering a match. Vignette was reduced to 0.055 and bloom to 0.04.

The table key is 1600 at 5200 K. Background fill is 1900 at 5400 K, seated fill 900 at 6200 K, and the shared shadowless table bounce is 500 at 5600 K. Niche/background practical temperatures are 4100 K. The desktop sconce glows are 450 at 3300 K, and the menu pendant glow is 450 at 4000 K. These settings lift the room while reducing the direct table/character wash; the initial render's bright character highlights were reviewed and the direct fills reduced.

`domino.PremiumLightingQuality` provides two profiles, applied on construction or presentation change:

- `1`: Windows default, existing rect key/fills, shadowless point bounce and sconces; the four premium chairs cast shadows from the existing key.
- `0`: Android default, rect lights and added sconce glows disabled, chair shadows disabled, existing mobile point-fill component enabled at 1450 / 5100 K / 760 cm radius.

No new shadow-casting light or expensive required post effect was added. The reused chair already has LOD0 plus a reduced LOD1 and 1K streaming textures. Material shaders and Unreal asset files were not changed in this pass. Android appearance, frame time, texture residency, draw calls and thermal behavior still require device measurements.

## Read-only QA category

The existing `DominoQA` control center now contains **PREMIUM TABLE / GAMEPLAY VISUALS**. It displays actual table/chair paths, active wood/felt bindings, matching and visible chair counts, material consistency, table transform alignment, collision/overlap safety, lighting profile, exposure, local seat, camera mode, near-hand anchor, viewport/aspect and public chain count. The category adds no mutation controls. Its snapshot is also included in the existing sanitized JSON export.

The screenshot fixture constructs this category in a standalone game process. Its general safety banner correctly remains blocked outside Standalone PIE; the read-only diagnostic text is still visible. Normal dashboard authorization was not relaxed.

## Build and test evidence

Windows Editor Development build: **SUCCEEDED**. See [PGT1_Build_Final.log](Saved/Logs/PGT1_Build_Final.log).

The first unrestricted build exhausted the host's paging capacity. Restricting compilation to two parallel actions completed the C++ compilation. An already-open Unreal Editor then prevented overwriting its loaded base DLL. The final build used Unreal's supported numbered module output, `UnrealEditor-Dominonline-61020.dll`. New verification processes loaded that module through `UnrealEditor.modules`; the user's existing editor session was left open. Save existing editor work and restart that editor before manually reviewing the new presentation.

Final automation: **24 passed, 0 failed** in [PremiumGameplayTable1Final/index.json](Saved/Automation/PremiumGameplayTable1Final/index.json), with log [PGT1_Regression_Final.log](Saved/Logs/PGT1_Regression_Final.log). This includes three new premium tests (furniture/transitions, placement alignment, lighting profiles), the existing four-seat camera and drag/reorder/menu tests, GAME-003 initial-13 regressions, touch placement/preview, camera modes, game flow, auto-move, bot decisions and QA safety gates.

Real-map validation: **PASSED**. [scene_validation.json](Saved/PremiumGameplayTable1/scene_validation.json) records actual loaded assets, four chair transforms, visibility, collision, materials and light values. [PGT1_SceneValidation_Final.log](Saved/Logs/PGT1_SceneValidation_Final.log) contains `PGT1_SCENE_VALIDATED`.

Final rendered Windows D3D11 fixture: **1 passed, 0 failed**, D3D11 SM5, Intel UHD Graphics 770. See [PremiumGameplayTable1VisualFinal/index.json](Saved/Automation/PremiumGameplayTable1VisualFinal/index.json) and [PGT1_D3D11_Final.log](Saved/Logs/PGT1_D3D11_Final.log). The fixture verifies all seven hand-slot selection routes, both local seat presentations, actual projected corners of the 28-tile chain inside the viewport/HUD margins, collision safety, score/timer preservation and the return to menu.

All verification used local transient fixtures, mocked account transport and memory session storage. No production profile, balance or service writes were made. Short and long boards are explicit paused presentation fixtures rendered by the real gameplay board visualizer; the long board is a synthetic 28-tile layout stress case. This is not a recorded online match or a physical touch-device test.

## Reviewed Unreal captures

All 11 images are actual screenshots in [Saved/PremiumGameplayTable1/Screens](Saved/PremiumGameplayTable1/Screens). Both requested viewport sizes, 1280×720 and 540×960, were achieved; no resolution constraint occurred in this run.

- [00 — Menu reference](Saved/PremiumGameplayTable1/Screens/00_Menu_Reference_Landscape_1280x720.png).
- [01 — Short-chain gameplay, landscape](Saved/PremiumGameplayTable1/Screens/01_Gameplay_ShortChain_Landscape_1280x720.png).
- [02 — Local seat 0, seated landscape](Saved/PremiumGameplayTable1/Screens/02_Gameplay_Seat0_Landscape_1280x720.png).
- [03 — Local seat 2, seated landscape](Saved/PremiumGameplayTable1/Screens/03_Gameplay_Seat2_Landscape_1280x720.png).
- [04 — Short-chain gameplay, portrait](Saved/PremiumGameplayTable1/Screens/04_Gameplay_ShortChain_Portrait_540x960.png).
- [05 — Local seat 2, seated portrait](Saved/PremiumGameplayTable1/Screens/05_Gameplay_Seat2_Portrait_540x960.png).
- [06 — Long-chain gameplay, portrait](Saved/PremiumGameplayTable1/Screens/06_Gameplay_LongChain_Portrait_540x960.png).
- [07 — Long-chain gameplay, landscape](Saved/PremiumGameplayTable1/Screens/07_Gameplay_LongChain_Landscape_1280x720.png).
- [08 — All four gameplay chairs and brighter cafe](Saved/PremiumGameplayTable1/Screens/08_Gameplay_FourChairs_BrightCafe_1280x720.png). This inspection view uses the existing wide camera in the paused gameplay world with the HUD hidden; normal gameplay cameras were preserved.
- [09 — Read-only QA category](Saved/PremiumGameplayTable1/Screens/09_QA_PremiumGameplayVisuals_1280x720.png).
- [10 — Return to menu, close table reference](Saved/PremiumGameplayTable1/Screens/10_Menu_Return_Landscape_1280x720.png).

Comparison with the prior [Premium Menu 3.1 capture](Saved/PremiumMenu31/Screens/04_Lounge_Landscape_1280x720.png) confirms the same table design and upholstery. The shared exposure removes the darker gameplay switch, while the updated fills make wood and leather more readable and less orange.

## Changed project files

- `Source/Dominonline/DominoPremiumTablePresentation.h`: shared visual configuration.
- `Source/Dominonline/DominoCafeEnvironmentV2.h` and `.cpp`: shared premium chairs, trace safety, runtime material/alignment diagnostics, common lighting and scalable fallback.
- `Source/Dominonline/DominonlineQAControlCenter.h` and `.cpp`: read-only category and exported diagnostic.
- `Source/Dominonline/DominoPremiumGameplayTest.cpp`: three focused automated tests.
- `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp`: isolated premium gameplay D3D11 route and screenshot coverage.
- `ArtSource/ThirdParty/validate_premium_gameplay.py`: read-only validation of the placed cafe actor.
- This report. Logs, captures, validation output and pre-edit source snapshots are under `Saved/PremiumGameplayTable1`, `Saved/Logs` and `Saved/Automation`.

No map or `.uasset` was saved or replaced by this pass. Existing local modifications and untracked files were preserved. No Git changes were staged or committed. Production configuration, pilot mode, rules, rewards and authentication were not changed. No Android build, cook, package or signing operation ran.

## Windows Editor manual QA checklist

1. Save current editor work and restart the editor, then open `CafeGameplay_V2` and use Standalone PIE.
2. Observe the wide-to-table menu sequence and skip it immediately. Check the walnut, felt, gold border and upholstered chairs.
3. Start an offline bot match. Confirm the table and all chair designs remain consistent and the scene stays bright.
4. Switch table/seated views, inspect ±30-degree look, and check the local hand stays at the bottom in portrait and landscape.
5. Select all seven hand slots, reorder first/last tiles, tap a legal endpoint, and drag a legal tile once. Check one move is submitted, with no furniture interception.
6. Use a long-chain fixture or a sufficiently long local hand, invoke Fit Table, and check both endpoints and all hand controls.
7. Open `DominoQA`, choose PREMIUM TABLE / GAMEPLAY VISUALS, and inspect 4/4 chairs, PASS material/alignment states and safe collision. Scroll to camera/viewport diagnostics.
8. Return to the menu and enter another match. Check furniture and lighting continuity.
9. For a desktop preview of the simple lighting path, set `domino.PremiumLightingQuality 0`, change presentation, inspect readability, then restore `1` and change presentation again.

## Remaining unverified items

Physical Android touch, device rendering/performance and a real multiplayer session with multiple clients are **UNVERIFIED**. Four-seat mapping has local automated coverage, with seat 0 and seat 2 rendered examples. Mouse/touch gesture injection was not performed in the screenshot fixture; selection routes and existing input regressions were exercised automatically, and the manual pointer checklist remains above.

The scene remains stylized. Existing character geometry and some small decor are simpler than the premium chair assets, and portrait table framing deliberately gives most space to the playing surface. No photorealistic claim is made.
