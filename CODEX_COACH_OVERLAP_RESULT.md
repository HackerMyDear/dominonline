# First-turn coach overlap

- `Source/Dominonline/DominoCafeHUD.cpp` gives the opaque coach bubble a 600-design-pixel width and content-sized height. Its bottom edge sits 16 design pixels above the hand in landscape. The hand instruction collapses while the coach is visible, and the camera gesture guard follows the new bubble bounds.
- `Source/Dominonline/DominoPrototypeHUDWidget.cpp` and `Source/Dominonline/DominoPrototypeHUDWidget.h` share the duplicate-feedback check between immediate feedback and the HUD refresh. Distinct errors stay visible, and unexpired feedback can reappear when the coach hides.
- `Source/Dominonline/DominoOnboarding.cpp` and `Source/Dominonline/DominoTextCatalog.inl` shorten all three coach messages in English and Azerbaijani.
- `Source/Dominonline/DominoGame002BVisualTest.cpp` checks the rendered coach against the hand, hand tiles, score, turn indicator, and visible seat panels at 1280×720 and 2000×920. It checks all three steps in both languages for text fit, a two-line maximum, and hint and feedback visibility.

Run the existing Windows D3D11 fixture on `/Game/Maps/CafeGameplay_V2` with `-Game002BVisual -game -d3d11` and automation test `Dominonline.GAME002B.Rendered.Review`. It writes the three Azerbaijani captures under `Saved/GAME002B/Rendered_<timestamp>/`.

- `2000x920_Coach_ChooseTile.png`
- `2000x920_Coach_PlaceTile.png`
- `2000x920_Coach_WellDone.png`

`git diff --check` passed. A static check using the project’s Plus Jakarta Sans font estimated that each message fits on one line and confirmed the layout clears the named panels at both sizes with room for two lines. Unreal build, automation, and screenshot generation are pending Claude’s run.
