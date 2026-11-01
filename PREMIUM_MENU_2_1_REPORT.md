# DOMINONLINE — Premium Menu 2.1 implementation report

## Scope and visual decisions

Premium Menu 2.0 was the baseline. Its portrait and landscape captures used a large illustrated logo, a persistent XP/profile card, button captions and decorative outlines on every navigation action. Menu 2.1 uses the existing cafe as the main visual surface: an ivory/bronze text hierarchy, restrained translucent controls, more space around the table, and fewer permanent labels.

The main-menu wordmark is native UMG `DOMINONLINE` text in the project's existing OFL Cormorant Garamond brand font. It has no image background, uses modest letter spacing, and is sized separately for portrait and landscape. The original `Content/UI/V2/Branding/T_Official_Dominonline.uasset` remains available and was not changed. No font or image asset was imported for this task.

## Layout and account presentation

- Portrait: a compact player header at the top, serif wordmark below it, cafe/table visible in the middle, OYNA above a two-column set of room, friend, rules, tournament, cosmetics and exit controls.
- Landscape: left wordmark, centered OYNA, compact profile at upper right, restrained navigation strip along the bottom.
- The real account subsystem still supplies player name, level and Coin balance. Detailed profile data and the existing XP progress bar now appear in HESAB, accessible from the header. The header also provides the existing AYARLAR route.
- The compact header uses the project's Azerbaijani-capable body typeface for its small labels; portrait name, level and Coin text are sized independently for legibility.
- The HESAB actions and menu panels use dark translucent surfaces, thin bronze edges and clearer spacing. OYUN NÖVLƏRİ presents KOMPYUTERLƏ OYNA first. AYARLAR retains the real audio, volume and language handlers.
- Menu destinations and gameplay transition handlers are retained. OYNA still opens the game-mode selection; the other menu shortcuts still invoke their functional routes.

## Camera, motion and input

The existing cafe camera and warm scene lighting are retained. Removing the large logo/profile blocks gives the table and patrons more screen space. No gameplay camera, four-seat framing, cafe light asset or expensive post-process setting was changed. The existing menu-only idle camera drift pauses while a menu or account modal is open and resumes on return. The gameplay camera path is unchanged.

The menu has a short entry fade/wordmark reveal, a restrained OYNA press scale, and short panel open/close fades. Closing a panel changes it to hit-test-invisible during its fade, then collapses it; this avoids an invisible input blocker. Portrait navigation is explicitly kept visible when the root menu is active and hidden while a modal is open. Account modal opening/closing invalidates the cached menu layout so the underlying menu controls hide and return correctly.

## Developer diagnostics

The existing editor-only DominoQA **MASTER FIX / MOBİL UX** page now includes a read-only `PREMIUM MENU 2.1` section. It displays root/panel state, active panel, layout orientation, Slate focus type, DPI/viewport information and transition state. Windows PIE cannot measure an Android device's physical safe-area margins, and the page says so. These diagnostics do not mutate a match or account.

## Files and assets

Source changes for this phase:

- `Source/Dominonline/DominoCafeMenu.cpp`
- `Source/Dominonline/DominoMainMenuWidget.cpp`, `.h`
- `Source/Dominonline/DominonlineAccountWidget.cpp`, `.h`
- `Source/Dominonline/DominoViewRig.cpp`, `.h`
- `Source/Dominonline/DominonlineQAControlCenter.cpp`
- `Source/Dominonline/DominoPremiumMenuTest.cpp`
- `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp`

Original art assets, gameplay rules, economy, profile persistence, multiplayer authority and production service configuration were not changed by this phase. Existing unrelated working-tree changes were preserved; nothing was staged or committed.

## Build and automated validation

Windows Editor target: `DominonlineEditor Win64 Development`, Unreal 5.8 installed at `C:\Program Files\Epic Games\UE_5.8`. Command: `Engine\Build\BatchFiles\Build.bat DominonlineEditor Win64 Development -Project=<project>/Dominonline.uproject -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=1`.

| Check | Actual result | Evidence |
| --- | --- | --- |
| Windows Editor compilation | PASS | Final UnrealBuildTool result `Succeeded` |
| Final combined menu, GAME-003, MASTER FIX-001, reward safety and account suite | 37 PASS, 0 FAIL (25 selected regressions + 12 account unit tests) | `Saved/Automation/PremiumMenu21FinalSuite/index.json` |
| D3D11 rendered visual fixture, mocked account and in-memory store | 1 PASS, 0 FAIL; nine capture phases and two game/menu/game cycles | `Saved/Automation/PremiumMenu21VisualFinal/index.json` |

The menu regression asserts seven bound top-level routes, the bound header settings route, wordmark text, repeated panel navigation, visibility and responsive geometry. The rendered fixture checks the actual mocked name/level/Coin header, opens settings through its button, opens/closes HESAB, performs two local menu/game/menu trips, and verifies the fixture remains at 425 XP and 2000 Coins. The visual fixture has no live account transport or persistent store.

## Screenshot checks

Before/after comparisons can be opened side by side:

| View | Premium Menu 2.0 | Premium Menu 2.1 |
| --- | --- | --- |
| Portrait root | `Saved/PremiumMenu2/Screens/01_Lounge_Portrait_540x960.png` | `Saved/PremiumMenu21/Screens/01_Lounge_Portrait_540x960.png` |
| Portrait game modes | `Saved/PremiumMenu2/Screens/02_PlayModes_Portrait_540x960.png` | `Saved/PremiumMenu21/Screens/02_PlayModes_Portrait_540x960.png` |
| Portrait settings | `Saved/PremiumMenu2/Screens/03_Settings_Portrait_540x960.png` | `Saved/PremiumMenu21/Screens/03_Settings_Portrait_540x960.png` |
| Landscape root | `Saved/PremiumMenu2/Screens/04_Lounge_Landscape_1280x720.png` | `Saved/PremiumMenu21/Screens/04_Lounge_Landscape_1280x720.png` |
| Landscape game modes | `Saved/PremiumMenu2/Screens/05_PlayModes_Landscape_1280x720.png` | `Saved/PremiumMenu21/Screens/05_PlayModes_Landscape_1280x720.png` |
| Account | No matching baseline capture | `Saved/PremiumMenu21/Screens/06_Account_Portrait_540x960.png` |

Additional portrait capture: `Saved/PremiumMenu21/Screens/07_Lounge_TallPortrait_540x1070.png`. The PNGs for 540×960, 540×1070 and 1280×720 were inspected and their actual dimensions checked. A request for 720×1280 was constrained by this Windows display to **720×1070**, even when the game launched with `-ForceRes -ResX=720 -ResY=1280`. The file `Saved/PremiumMenu21/Screens/08_Lounge_Constrained_720x1070.png` is evidence of that limitation, **not** a 720×1280 pass. Responsive geometry assertions for 720×1280 pass, but actual rendered 720×1280 acceptance remains **BLOCKED** here.

## Remaining verification

- Run the menu on an Android device to confirm physical safe areas, DPI, touch targets, keyboard behavior and performance. No Android package or device validation was performed in this phase.
- Capture a real 720×1280 render in a display/device environment that supports the full height. The current Windows viewport was constrained.
- Inspect a live signed-in account in PIE or on device if required; the rendered fixture used mocked profile data by design.

No Android APK/AAB/OBB was built, cooked, packaged or signed. No Cloudflare or Supabase production operation was performed.
