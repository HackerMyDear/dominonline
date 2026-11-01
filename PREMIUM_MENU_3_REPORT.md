# DOMINONLINE — Premium Menu 3.0 report

## Result and architecture

The menu uses the existing V2 cafe as a real Unreal scene, `ADominoViewRig` for a menu-only camera sequence, `ADominoCafeEnvironmentV2` for menu-only dressing and light, and native UMG for reliable mouse and touch controls. The menu layer continues to call the existing game, room, account, tournament, cosmetic, rules, audio and language handlers. Gameplay tile state, match authority, rewards, authentication and multiplayer code were not changed for this pass.

This is a visible reconstruction of the menu presentation. The current stylized cafe assets still fall short of the supplied photorealistic private-club concept; see **Remaining visual limitations**.

## Cinematic camera and input

`EDominoMenuCameraState` explicitly tracks Off, Establishing, Approaching, Idle and ModeSelection. A first menu visit holds a wide room view for 1.05 seconds, then travels to the table over 2.9 seconds. The player can interact throughout. A click during the intro starts a 0.24-second completion; opening game modes starts a 0.42-second move toward the table. Closing the panel returns the camera to its table composition. The intro begins when the authenticated menu becomes visible and does not replay on ordinary game-to-menu returns for the same game instance.

The menu-only interpolation is in `CalcCamera`; gameplay navigation, four-seat anchors and authoritative board placement remain separate. Existing UMG panel closing keeps the fading panel hit-test invisible, and the existing controller restores UI focus after gameplay.

## Cafe, table, materials and lighting

The existing Blender hero table, emerald felt, walnut material, furniture, background patrons and room dressing remain the base scene. The front end now shows three separate static domino-chain meshes; they are hidden in gameplay and have no match state or collision. The menu has a dedicated shadowless table fill and desktop-only warm pendant light. The menu exposure bias is 1.52, returning to 1.15 in gameplay. The existing mobile table fill remains available; the extra pendant light is disabled on Android.

The UI palette uses obsidian `#111411`, emerald `#123F32`, walnut `#302017`, brass `#B58B4E`, champagne `#E1C28B` and ivory `#F4E8D2`. The existing physically shaded table and cafe materials were reused; this pass does not claim a new photorealistic material set. Original branding assets were preserved.

## UMG redesign

OYNA is a deep emerald button with a brass edge, ivory/champagne text, a touch-size target and press scale. The DOMINONLINE wordmark now includes a restrained DOMINO 101 subtitle. Portrait and landscape retain separate positions for the wordmark, table, primary action, navigation and modal. The existing account header still uses authenticated name, level and Coin data. Six secondary actions plus the existing account and settings shortcuts remain reachable.

Oyun növləri now has three distinct cards: KOMPYUTERLƏ OYNA, OTAQ AÇ and DOSTA QOŞUL. Their computer, lock, group and domino motifs are drawn from project vector widgets; no external art was introduced. The cards call the existing play, host and join handlers. The settings panel retains only implemented master sound/volume and language controls. The account panel presents a compact profile symbol, display name, username, Coin balance, level, XP progress and the existing account actions. No economy or persistence behavior was changed.

## Mobile strategy

The menu uses screen-space UMG for touch controls and the existing responsive portrait/landscape design canvas. New scene meshes have no collision or shadows. The menu camera idle drift defaults off on Android; the new pendant light is desktop-only. These are implementation choices, not measured mobile performance results. Android safe-area behavior, frame rate, lighting and touch precision remain unverified on a device. No Android package was built.

## Changed source files

- `Source/Dominonline/DominoViewRig.h`, `.cpp` — camera state machine and transitions.
- `Source/Dominonline/DominoCafeEnvironmentV2.h`, `.cpp` — menu-only 3D chain, pendant and lighting.
- `Source/Dominonline/DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp` — branding, primary action, mode cards and camera routing.
- `Source/Dominonline/DominonlineAccountWidget.cpp` — compact account layout.
- `Source/Dominonline/DominonlineQAControlCenter.cpp` — read-only cinematic state, transition progress, focus, viewport, DPI and quality-tier diagnostics.
- `Source/Dominonline/DominoPremiumMenuTest.cpp`, `DominoAndroidHotfixVisualTest.cpp` — state assertions and rendered captures.

No `.uasset` or `.umap` was overwritten as part of this implementation. The project already had extensive unrelated uncommitted source and asset changes before this task; they were preserved. Nothing was staged or committed.

## Verification

| Check | Status | Evidence |
| --- | --- | --- |
| Windows Editor Development build, Unreal 5.8 | PASS | `Build.bat DominonlineEditor Win64 Development` returned `Result: Succeeded` after the final source change. |
| Menu, MASTER FIX-001, GAME-003 and DominoQA safety selected regression suite | PASS | 15 succeeded, 0 failed in `Saved/Automation/PremiumMenu3Acceptance/index.json`. The camera test includes establishing, skip, mode transition and gameplay separation assertions. |
| Rendered D3D11 menu fixture with mocked account and memory-only store | PASS | 1 succeeded, 0 failed in `Saved/Automation/PremiumMenu3VisualVerified/index.json` after the final scene change. It captured both orientations, the three panels and the menu return flow. |
| Android rendering, input and performance | UNVERIFIED | No device test or package. |
| Requested 720×1280 render | BLOCKED | The Windows display constrains the actual captured viewport to 720×1070. The 720×1280 responsive geometry test passed, but is not a rendered acceptance pass. |

## Actual Unreal screenshots

These PNGs come from the rendered Unreal D3D11 fixture, not the supplied concept image:

| View | Capture |
| --- | --- |
| Wide establishing camera, portrait | [00_Wide_Lounge_Portrait_540x960.png](Saved/PremiumMenu3/Screens/00_Wide_Lounge_Portrait_540x960.png) |
| Hero table, portrait | [01_Hero_Table_Portrait_540x960.png](Saved/PremiumMenu3/Screens/01_Hero_Table_Portrait_540x960.png) |
| Game-mode cards, portrait | [02_PlayModes_Portrait_540x960.png](Saved/PremiumMenu3/Screens/02_PlayModes_Portrait_540x960.png) |
| Settings, portrait | [03_Settings_Portrait_540x960.png](Saved/PremiumMenu3/Screens/03_Settings_Portrait_540x960.png) |
| Hero table, landscape | [04_Lounge_Landscape_1280x720.png](Saved/PremiumMenu3/Screens/04_Lounge_Landscape_1280x720.png) |
| Game-mode cards, landscape | [05_PlayModes_Landscape_1280x720.png](Saved/PremiumMenu3/Screens/05_PlayModes_Landscape_1280x720.png) |
| Account, portrait | [06_Account_Portrait_540x960.png](Saved/PremiumMenu3/Screens/06_Account_Portrait_540x960.png) |
| Tall portrait | [07_Lounge_TallPortrait_540x1070.png](Saved/PremiumMenu3/Screens/07_Lounge_TallPortrait_540x1070.png) |
| Return from gameplay | [09_Lounge_ReturnPortrait_540x960.png](Saved/PremiumMenu3/Screens/09_Lounge_ReturnPortrait_540x960.png) |

The fixture also requested 720×1280 and saved [08_Lounge_Constrained_720x1070.png](Saved/PremiumMenu3/Screens/08_Lounge_Constrained_720x1070.png) at its actual constrained size.

## Remaining visual limitations

The rendered room retains a stylized, sparse cafe wall and furniture set. It does not yet match the concept image's photorealistic leather lounge, architectural detail, or rich practical-light hierarchy. The current menu camera is real 3D and the table is recognizable, but this art-direction gap requires higher-quality authored environment assets and additional scene composition. Android appearance and performance need real device evidence before acceptance. The screenshots above are the accurate current result.
