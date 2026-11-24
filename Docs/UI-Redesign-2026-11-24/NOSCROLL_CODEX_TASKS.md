# No-scroll pass — Codex tasks (2026-11-24)

The user (Azerbaijani): "some pages need scrolling because text does not fit — I don't want that, fix it and make it more usable."
Goal: **no screen needs scrolling** at either design size: landscape 1280×720 and portrait 720×1280 (`DominoMobilePresentation::DesignSize`). Everything visible at once, readable, touch-friendly.

## Rules
1. Keep existing `UScrollBox` members and widget names (tests and code reference them), but the content inside must fit: after layout `Scroll->GetScrollOffsetOfEnd() < 1.f`. Hide the scroll bar (`SetScrollBarVisibility(Collapsed)`).
2. **Lists of variable length (shop cards, tournaments, friends, requests, gifts) → paging, not scrolling.** Show a fixed number per page (pick by orientation so it fits) and a pager row: `‹` button, text `1 / 3`, `›` button. Hide the pager when there is only one page. Changing tab/category resets to page 1. Buttons ≥ 56 px touch height.
   Put one shared helper in `DominoUiKit.h/.cpp` (you own these two files in this pass): e.g. `UHorizontalBox* DominoUi::MakePager(UWidgetTree&, FName Prefix, UButton*& Prev, UTextBlock*& Label, UButton*& Next)` using the existing glass icon button style.
3. Compact text instead of shrinking it: remove duplicated lines (e.g. shop card repeats rarity/level/price in a meta line *and* chips; the player name preview is repeated), keep body fonts ≥ 15 px, titles ≥ 20 px. One-line meta, ellipsis is OK for secondary lines (`SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis)` on non-wrapping text).
4. Use the width: in landscape prefer 2–3 columns over one long column.
5. Do not change gameplay, economy, network or account logic. Do not change texts' meaning; new UI strings go through `DominoText::Text` like the existing ones (add AZ/EN entries in `DominoTextCatalog.inl` only by appending new keys — do not edit existing keys).

## Your files (only these)
- `Source/Dominonline/DominonlineInventoryWidget.h/.cpp` — **Shop / Əşyalarım / Hədiyyələr.** Compact cards (icon + name + one meta line + price/state chip + action buttons), fixed card height, paged grid: landscape 3 or 4 per page in one row, portrait 2×2 or 4 rows. Coin chip must stay one line in portrait. "Geyinilib" chip must hug its text, not stretch.
- `Source/Dominonline/DominonlineTournamentWidget.h/.cpp` — filter chips in one row, the "BİLDİRİŞLƏR" and "SİYAHINI YENİLƏ" become compact header icon/buttons, tournament cards paged (landscape 2 per page side by side, portrait 2–3 stacked). Bracket view must fit (scale the bracket columns to the width). Keep `ScrollForTest` compiling (make it a no-op or map it to page index).
- `Source/Dominonline/DominonlineSocialWidget.h/.cpp` — friends list / requests paged.
- `Source/Dominonline/DominonlineAccountWidget.h/.cpp` — login/register (`AuthScroll`) and profile utility (`UtilityScroll`) must fit: landscape uses two columns (profile summary left, actions right), tighter rows (≤ 64 px). Keep the keyboard behaviour for inputs.
- `Source/Dominonline/DominonlineRewardWidget.h/.cpp`, `DominonlineRewardPreviewPanel.h/.cpp` — result/reward panels fit without scroll.
- `Source/Dominonline/DominoUiKit.h/.cpp` — pager helper (+ any compact row helper you need).
- Tests that exercise those widgets: `DominoSocialWidgetTest.cpp`, `DominoSocialVisualTest.cpp`, `DominonlineMatchRoutingVisualTest.cpp`, `DominoPaletteVisualTest.cpp` (only the Tournament/Shop capture lines) — update expectations from "scrolls" to "fits / pages".
- Add a new test file `Source/Dominonline/DominoNoScrollPagesTest.cpp`: for each of your widgets at 1280×720 and 720×1280 with realistic data (e.g. 9 shop items, 5 tournaments, 12 friends), assert scroll end offset < 1 and that the pager page count is right.

## Not your files — do NOT edit (Claude is editing them in parallel)
`DominoCafeMenu.cpp`, `DominoMainMenuWidget.h/.cpp`, `DominoCafeHUD.cpp`, `DominoHandEndWidget.*`, `DominoSeatLobbyWidget.*`, `DominoPresentationStyle.h`, `DominoGame002BVisualTest.cpp`, `DominoAndroidHotfixVisualTest.cpp`, `DominoPremiumMenuTest.cpp`, `DominonlineFriendRoomVisualTest.cpp`, `DominoAdsWidgetTest.cpp`.

## Limits
- You cannot run UnrealBuildTool in the sandbox; Claude builds and runs tests. Write code that compiles against UE 5.8 (watch name hiding such as a local named `Slot`).
- No git commit. Do not delete assets. Do not break existing tests on purpose — pozma.
- When done, write `Docs/UI-Redesign-2026-11-24/RESULT_NOSCROLL_CODEX.md`: what changed per screen, page sizes chosen, tests added/changed, anything unsure.
