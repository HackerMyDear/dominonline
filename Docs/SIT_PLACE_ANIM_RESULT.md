# Sit-down + second tile-place animation — result (2026-12-05)

Status: done, built, tested on PC. **Not committed, not packaged, not pushed. No phone test yet.**

## What was made
| Clip | Length | Compressed size (approx.) | Used by |
|---|---|---|---|
| `A_V2_SitDown_Young / _Mature / _Elder` | 3.2 s (97 frames, 30 fps) | ~17 KB each (the idle clip is ~8 KB) | each identity opponent, once per match |
| `A_V2_PlayDomino_B` | 1.0 s | ~3 KB (A is ~2.7 KB) | random swap with `A_V2_PlayDomino` |

All four are in `Content/Art/V2/Characters/MainOpponents/Animations/` and use the existing skeleton `SKEL_V2_CartoonGameMan`.

## Approach
- **Recreated by hand, not retargeted.** `ArtSource/DominoPlayer/DominoPlayer.fbx` is a crude take: a straight drop with sliding feet, on a different 50-bone rig. Retargeting it would have kept the foot sliding and pushed the knees into the table. I used its beats (stand, lean, lower, settle, reach) and rebuilt the motion on the CC_Base rig in Blender with fixed feet: `ArtSource/Blender/Scripts/create_sit_place_animations.py`.
- **Chair choreography.** The armchair's front edge is only about 15 cm from the table edge, so no one can stand between them. To make it work:
  1. The chair starts pulled out 30 cm.
  2. The man stands beside it, holds the armrests and sits down.
  3. He shuffles in with the chair in two pushes, stepping each foot forward. Code moves the chair with the curve `SitChairPullback(t)`, so it matches the clip.
- **The sit-down ends on the idle's first frame exactly** (error 0.0), and the idle then starts from position 0, so there is no pop. The body stays at least 79 cm high over the table edge (the table rim is 76 cm). The lowest point of the ankles stays within 0.06 cm of the rest pose.
- **PlayDomino_B:**
  - Higher lift (the hand peaks around 151 cm), a wrist flick, and a short tap with a pull-back.
  - It uses the same timing as A: release at 0.42 s, landing at 0.65 s.
  - At 0.42 s, B's hand is 3.6 cm from A's hand, so the tile leaves the hand in the right place.
  - The arm stays at least 77 cm high over the table rim.
- **Random choice:** no more than 2 of the same in a row. The selfie avatar always uses its own clip.

## Code wiring
- `Source/Dominonline/DominoCharacterPresentation.{h,cpp}`:
  - sit-down state: `SetSeatChair`, `TriggerSitDown`, `UpdateSitDown`, `CancelSitDown`, `SitChairPullback`
  - gesture choice: `ChoosePlayGesture`
- `Source/Dominonline/DominoPlayerController.cpp`: gives each opponent his own premium chair (Across = slot 1, Left = 2, Right = 3).
- Console variables:
  - `dom.PlayVariant`: -1 random (default), 0 = A only, 1 = B only.
  - `dom.SitDownIntro`: 1 on (default), 0 off.

## Limitations
- The sit-down starts when the opponent is first seen. If he has to shuffle or play a tile first, the sit-down is cancelled and the chair snaps back. In vs-computer matches the partner (Across) usually shuffles straight away, so most of the time only Left and Right sit down.
- PC only; not checked on a phone.

## Tests
- `Dominonline.CharacterPresentation.*`: 6/6 pass, including the 2 new tests in `DominoSitPlaceTest.cpp`:
  - assets, sizes and chair curve
  - sit flow, interrupt, forced A/B and random alternation
- Rendered capture test: `Dominonline.SitPlace.Visual.Captures` (`DominoSitPlaceVisualTest.cpp`), Success.
- `tools/validate_master108_theme.ps1 -Suite Regression`: **65/65 PASS** (log `Saved/SitPlace/regression.log`).

## Screenshots (`Saved/SitPlace/Screens/`)
- Standing to sitting:
  - `01_SitDown_Standing_PlayerView.png`
  - `02_SitDown_Standing_Side.png`
  - `03_SitDown_Lowering_Side.png`
  - `04_SitDown_Lowering_PlayerView.png`
  - `05_SitDown_ScootIn_Side.png`
- Seated:
  - `06_Seated_Side.png`
  - `07_Seated_PlayerView.png`
- Place tile A:
  - `08_PlaceTileA_Release_PlayerView.png`
  - `09_PlaceTileA_Release_Side.png`
- Place tile B:
  - `10_PlaceTileB_Lift_PlayerView.png`
  - `11_PlaceTileB_Release_PlayerView.png`
  - `12_PlaceTileB_Lift_Side.png`
  - `13_PlaceTileB_Release_Side.png`
- Blender checks: `Saved/SitPlace/BlenderShots/`

## Files
- New:
  - `ArtSource/Blender/Scripts/create_sit_place_animations.py`
  - `ArtSource/Blender/Scripts/import_sit_place_animations.py`
  - `ArtSource/Blender/Exports/Characters/FinalMax/A_V2_SitDown_*.fbx`
  - `ArtSource/Blender/Exports/Characters/FinalMax/A_V2_PlayDomino_B.fbx`
  - `ArtSource/Blender/Exports/Characters/FinalMax/sit_place_manifest.json`
  - the 4 `.uasset` clips
  - `Source/Dominonline/DominoSitPlaceTest.cpp`
  - `Source/Dominonline/DominoSitPlaceVisualTest.cpp`
- Changed:
  - `Source/Dominonline/DominoCharacterPresentation.h`
  - `Source/Dominonline/DominoCharacterPresentation.cpp`
  - `Source/Dominonline/DominoPlayerController.cpp`
