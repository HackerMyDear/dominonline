# Codex task: first-turn coach hints overlap (2026-11-19)

Owner report (Azerbaijani): "At the start of the game, in the first turns, the helper texts overlap badly and nothing is readable."
The game is landscape-only now (SensorLandscape). Do NOT build or run Unreal; Claude builds and tests. Do not commit.

## What is on screen during the first turns (café HUD, `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget`)
- `CafeCoach` (coach bubble, `UpdateCoach`, messages in `DominoOnboarding.cpp`) — landscape slot in `UpdateResponsiveLayout`:
  position `((W-584)/2, H-260)`, fixed size 512x68, 17pt auto-wrapped centred text. The Azerbaijani text
  ("Sənin növbəndir. İşıqlı daşlar masaya uyğundur: birinə toxun.") needs 2-3 lines and spills out of the 68px box,
  over the hand panel (`CafeHand` at H-184) and the table tiles.
- The hand panel's own caption/hint line ("Daşa, sonra masadakı yerinə toxun", "Növbənizi gözləyərkən...") and the
  feedback line (`SetFeedbackText`, e.g. "Bu daş heç bir uca uyğun gəlmir") inside / under `CafeHand`.
- `CafeTurn` top-left status, `CafeResult` toast, placement targets on the table.
So in the first turns 2-4 hint texts say nearly the same thing at once, in the same area.

## Fix
1. One voice at a time: while the coach bubble is visible, hide (collapse) the hand panel's duplicate instruction line
   and do not show a feedback toast that repeats it; restore them when the coach hides/finishes.
2. Give the coach bubble a size that fits its text: let height follow content (e.g. SizeToContent / auto-size slot or a
   min-height box with padding) and a readable width (~560-640 design px), max 2 lines at the current font; shorten the
   Azerbaijani and English coach messages if needed (catalog in `DominoTextCatalog*.inl`) so each fits in 2 lines.
3. Place it so it never overlaps the hand panel, the hand tiles, the top score/turn panels or the side seat panels:
   e.g. bottom-centre directly above `CafeHand` with a clear gap, its bottom edge above `CafeHand`'s top.
   Check both 1280x720 and the phone aspect 2000x920 (HudDesignSize widens W).
4. Clear background: the bubble must have an opaque-enough backing so text is readable over the table.
5. Tests: extend `DominoOnboardingTest.cpp` (or a HUD test) to assert in landscape at 1280x720 and 2000x920 that the
   coach rect does not intersect `CafeHand`, `CafeTurn`, `CafeScore`, seat panels, and that the text fits (desired size
   <= slot size). Add a rendered capture of each coach step (ChooseTile, PlaceTile, WellDone) to an existing rendered
   fixture (e.g. GAME002B rendered review or PremiumGameplay visual) at 2000x920 so Claude can look at them.

## Done when
- Changes made, tests added, and a short summary in CODEX_COACH_OVERLAP_RESULT.md (files changed, which fixture
  flag + test name produce the new captures and their file names).
