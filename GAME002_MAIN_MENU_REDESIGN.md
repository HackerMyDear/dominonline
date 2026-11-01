# GAME-002 Main Menu Redesign

## Changes

- Separated “Play vs Computer” from the secondary navigation row into a larger center hero card on landscape screens.
- Moved the logo card to the left, leaving the authenticated profile card at the upper right.
- Kept Create Room, Join Friend, How to Play, Settings and Exit in the bottom band and preserved their existing handlers.
- On portrait viewports, safely moves the hero action back into the two-column action grid; no menu option is removed.
- Hides the hero CTA whenever a menu subpanel is shown, preventing a hidden action from receiving clicks.
- Applied the existing destructive-action color token to Exit.

## Validation

Layout assertions were added to `Dominonline.AndroidHotfix.Unit.ResponsiveLayout` for desktop, wide-screen, short-landscape and portrait viewport presets. The test has not run in this phase yet; see [GAME002_TEST_RESULTS.md](GAME002_TEST_RESULTS.md).
