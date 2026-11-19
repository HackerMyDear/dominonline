# Landscape follow-up result

- `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp` checks that a non-matching tile is refused on the local turn and that all seven hand slots can be inspected while waiting without submitting a drag move. It restores the local turn after inspection. The fixture keeps its phase numbering and uses 1280×720 and 2000×920 landscape captures, plus a 1920×1080 capture in the Visual4 branch.
- `Source/Dominonline/DominoCafeHUD.cpp` moves DİL into the left column below the camera controls, preserving the language button names, labels, and handlers.

Static checks and `git diff --check` passed. Unreal build and runtime verification were left for Claude.
