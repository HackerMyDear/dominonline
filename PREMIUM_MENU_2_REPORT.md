# DOMINONLINE — Premium Menu 2.0 implementation report

Date: 17 October 2026. Target: Unreal Engine 5.8.3, Windows Editor. Scope: the main menu and its immediate navigation in `CafeGameplay_V2`.

## Implementation

- The existing 3D cafe, table, patrons, warm lighting, and official logo texture are reused. The V2 menu now has a restrained translucent scrim, a prominent `OYNA` control, compact secondary navigation, and a profile header showing the existing account subsystem's real level, XP, and Coin values. The account header remains in the existing account widget.
- `OYNA` opens an actual play mode panel: `KOMPÜTERLƏ OYNA`, `OTAQ AÇ`, and `DOSTA QOŞUL`. The secondary route also retains direct room actions. Rules, settings, tournaments, cosmetics, and exit use their existing handlers and destinations. Room play, tournament, and cosmetics routes continue to respect existing authentication gates. No placeholder backend or economy route was introduced.
- Short play mode and settings panels are centered and compact. Longer rules and room content retains its scrollable panel. Back or Escape closes a panel and restores focus to `OYNA`. Menu entry and panel reveal use short fades/translations; button feedback continues through the existing presentation style and audio system.
- A controlled front-end camera composition frames the existing cafe and table. It is enabled on the main menu and disabled when gameplay begins. The subtle output-view drift is limited to about 0.85 cm horizontally, 0.45 cm vertically, and 0.16° yaw. `domino.MenuIdleMotion 0` disables it; Android defaults to static. Gameplay camera transforms, board input mapping, and Domino 101 rules are unchanged.
- Portrait and landscape layouts use the existing safe-zone design canvas. Portrait navigation is arranged as a large primary button and a two-column secondary grid; landscape uses a centered primary card and a bottom navigation strip. The logo reserves space below the profile header. Tested buttons and panels stay within the design canvas at 540×960, 540×1070, 1280×720, and 854×480.
- Visible new labels use the existing `DominoText` Azerbaijani catalog. The existing English language choice remains available in settings.

## Changed files for this task

| File | Purpose |
| --- | --- |
| `Source/Dominonline/DominoCafeMenu.cpp` | V2 layout, actions, play mode panel, responsive sizing |
| `Source/Dominonline/DominoMainMenuWidget.cpp`, `.h` | Routing, panel lifecycle, focus and reveal |
| `Source/Dominonline/DominonlineAccountWidget.cpp`, `.h` | Reuse existing tournament/cosmetics actions; test-only account panel inspection |
| `Source/Dominonline/DominoViewRig.cpp`, `.h` | Front-end camera composition and optional idle drift |
| `Source/Dominonline/DominoTextCatalog.inl` | Azerbaijani strings for new menu labels |
| `Source/Dominonline/DominoPremiumMenuTest.cpp` | Navigation, responsive layout, and camera separation tests |
| `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp` | Isolated D3D11 menu capture and round-trip fixture |
| `PREMIUM_MENU_2_REPORT.md` | This report |

No `.uasset` was added or changed for this menu task. The project already has unrelated dirty and untracked files; they were left in place.

## Verification

- `Build.bat DominonlineEditor Win64 Development ... -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=1`: **Succeeded** after the final code changes.
- Windows Editor automation: **25 passed, 0 failed**, including Premium Menu 2.0, MASTER FIX-001, GAME-003 Initial 13-Point Rule, main menu, input, camera, bot, and reward preview regression. Report: `Saved/Automation/PremiumMenu2FinalRegression/index.json`.
- Account subsystem unit tests: **12 passed, 0 failed**. Report: `Saved/Automation/PremiumMenu2FinalAccount/index.json`.
- D3D11 rendered runtime fixture: **1 passed, 0 failed**. It uses a mock account transport and memory-only session store, captures actual V2 menu widgets at portrait and landscape sizes, opens/closes the account panel, and completes two local menu → game → menu cycles. Report: `Saved/Automation/PremiumMenu2FinalRuntime/index.json`.

Visual evidence:

1. `Saved/PremiumMenu2/Screens/01_Lounge_Portrait_540x960.png`
2. `Saved/PremiumMenu2/Screens/02_PlayModes_Portrait_540x960.png`
3. `Saved/PremiumMenu2/Screens/03_Settings_Portrait_540x960.png`
4. `Saved/PremiumMenu2/Screens/04_Lounge_Landscape_1280x720.png`
5. `Saved/PremiumMenu2/Screens/05_PlayModes_Landscape_1280x720.png`

These are Windows D3D11 renders at mobile-like dimensions. Actual Android GPU rendering, touch behavior, orientation changes, and physical safe insets still require testing on a device. No Android build, cook, package, or signature was produced.

## Manual PIE checklist

1. Open `CafeGameplay_V2` and choose **Play → Standalone Game**. Sign in or use the existing guest flow to reach the menu.
2. In portrait and landscape window sizes, check the cafe frame, logo/profile separation, actual level/XP/Coin header, and fully visible navigation. On Windows the optional drift can be disabled with `domino.MenuIdleMotion 0` in the console.
3. Select **OYNA**. Open each of the three game modes; use **GERİ** and Escape to return. Check that `KOMPÜTERLƏ OYNA` starts the existing game, then return through the game menu.
4. Open and close **HESAB**, **AYARLAR**, **QAYDALAR**, **TURNİRLƏR**, and **Kosmetika**. Confirm focus and pointer input return to the root menu. Tournament and cosmetics content depends on existing authenticated services.
5. Repeat menu → local game → menu twice and verify the gameplay HUD, hand interaction, initial 13-point behavior, and camera view remain normal.

No Cloudflare deployment, Supabase data change, multiplayer pilot enablement, or Git stage/commit was performed.
