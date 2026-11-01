# GAME-002 UI Audit

## Scope and baseline

- Source architecture inspected: `DominoMainMenuWidget` / `DominoCafeMenu.cpp`, account/profile overlay, `DominoPrototypeHUDWidget` / `DominoCafeHUD.cpp`, `DominoHandEndWidget`, `UDominonlineRewardWidget`, GAME-001 preview subsystem, text catalog, presentation style, and current responsive/reward automation tests.
- The current workspace already contains extensive unrelated user edits and generated art. Those files were left untouched. No `AGENTS.md` was found in the project file inventory.
- The supplied screenshot shows an active standalone match with the output log open; it is not a main-menu or reward-screen baseline. Baseline screenshots for those screens: **NOT VERIFIED**.
- `DefaultEngine.ini` specifies the Standard font-DPI preset (72); no project-specific UI DPI scale curve or custom application scale was found. The menu's composition problem came from one shared row and fixed design-canvas coordinates, not a demonstrated DPI override.

## Findings

| Area | Finding / root cause | Status |
|---|---|---|
| Main menu | V2 menu is constructed in C++ on a 1280×720 design canvas, with absolute positions and a `ScaleToFit` wrapper. The primary computer action shared a bottom wrap row with every secondary action. | Fixed in source; build pending |
| Responsive sizing | Portrait layout already recalculates a tall design canvas and room panel around the Android keyboard. Non-16:9 landscape views use a centered 16:9 design canvas, so wide layouts can retain side space and short landscape screens scale down. | Existing behavior retained; tested logically, rendered **NOT VERIFIED** |
| Profile | The profile is a separate account-widget overlay, backed by the server-fetched account profile and progression. It already used the live level, XP, Coin and XP percentage, but did not state remaining XP or identify the source as a server profile. | Updated in source |
| Match HUD | V2 HUD is generated in C++; it has its own safe-zone canvas and viewport-specific layout. | Inspected; gameplay layout not changed |
| Hand result | `DominoHandEndWidget` displays authoritative public hand summaries and is distinct from the match reward presentation. | Inspected; rules/result ownership unchanged |
| Reward result | GAME-001's `UDominonlineRewardWidget` is the real reward surface. Its preview uses the same widget; its server reward event does not carry a victory/defeat score payload. | Updated in source; integration limit documented |
| Persistence | GAME-001 profile/progression and claimed balances are server-owned. The local account subsystem stores session material, not offline reward balances. | No economy authority changes |
| Fast Match | No `DominoFastMatch` command or local reward SaveGame pipeline exists. Existing full-match automation runs real GameMode rules in a transient `GamePreview` world; it does not persist reward receipts. | **BLOCKED** for persistent fast reward integration |
| Localization | UI strings resolve through `DominoTextCatalog.inl`. `DominoPresentationStyle::Text` already supplies the bundled font as an Azerbaijani `Ə/ə` fallback. Some V2 menu labels are English source strings with Azerbaijani translations. | New labels catalogued; visual glyph check **NOT VERIFIED** |

## Implementation baseline

No source changes were made to game rules, table/character assets, match scoring, online transport, Supabase data, Cloudflare configuration, or Android packaging. Build and automated test results are recorded in [GAME002_TEST_RESULTS.md](GAME002_TEST_RESULTS.md).
