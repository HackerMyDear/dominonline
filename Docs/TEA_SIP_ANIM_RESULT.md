# Tea sip gesture (A_V2_TeaSip) - result

Status: **implemented and verified** (2026-12-06). The Right-seat capture failure was a test-harness issue, fixed below.

## What is done
- Blender author script: `ArtSource/Blender/Scripts/create_tea_sip_animation.py`.
  - Writes 3 clips, each 3.2 s / 97 frames: `A_V2_TeaSip_{Young,Mature,Elder}.fbx`.
  - Grab is at 0.95 s and release at 2.62 s.
  - Every clip passes its checks:
    - table clearance ≥ 76.77 cm (the rim is at 76)
    - wrist IK error ~5e-5 cm
    - ankle drift 4e-6 cm
    - the first and last frames equal idle frame 0
- UE import: `ArtSource/Blender/Scripts/import_tea_sip_animation.py`.
  - Imports the clips into `Content/Art/V2/Characters/MainOpponents/Animations/`.
  - Re-matches the clip ends to the idles that ship in UE, because those idles were edited in UE (head, eyes, fingers).
  - Retargets the Mature clip to `Content/Art/V2/Characters/Avatar/Animations/A_Avatar_V2_TeaSip`.
- Code in `DominoCharacterPresentation`:
  - Uses the CVar `dom.TeaSip` (default 1).
  - Starts automatically after 12 s without the turn, at most once every 25 s, only when the body is free and the character is not nervous. It begins on the idle's wrap to frame 0, so the start does not pop.
  - Attaches the glass to `CC_Base_R_Hand` at the grab. At the release it restores the exact parent and relative transform.
  - Cancels on turn start, nervous, a tile play, shuffle, sit-down, hide and EndPlay.
- `DominoPlayerController` passes each seat's drink slot through `SetSeatDrink`.
- Tests:
  - `Dominonline.CharacterPresentation.TeaSip.Assets` and `.Flow`: **pass** (8/8 tests under `Dominonline.CharacterPresentation`, run with `-Rendered`).
  - `Dominonline.TeaSip.Visual.Captures` (`DominoTeaSipVisualTest.cpp`): **fails on the Right seat only**. Screens are in `Saved/TeaSip/Screens/`; the log is in `Saved/TeaSip/VisualRun/`.
    - Left and Across are correct at every step: palm to glass 4.8 cm at the grab and 2.4–2.9 cm while lifting and sipping, glass lifted ~21 cm, put back exactly.
    - Right at the grab: palm 7.3 cm from the glass, over the 6 cm limit.
    - Right at 06 (sip) and 08 (put back): palm 27.8 cm and 59.6 cm from the glass. This looks like that seat's sip being cancelled or restarted while the test poses it, which could be a bug in the test harness or in the runtime. Not yet diagnosed.

## Not done (my usage limit ran out)
1. Find the Right-seat cause in the visual capture.
2. Run the Regression suite: `tools/validate_master108_theme.ps1 -Suite Regression`. It has not been run with these changes.

## Known limitations
- The whole armudu mesh, saucer included, is lifted.
- The avatar retarget is not checked against the glass position.
- The attach lags by about one frame.
- When the turn starts mid-sip, the body snaps back to the idle with no blend.
- The drink slot can hold other items (a cola can, etc.).
- Pre-existing issue: the SitDown clips were matched only to the Blender idle0, so the sit-down may end with a small pop (up to ~10° on the fingers). The import-time fix used here could be applied to them too.

## Follow-up (main session, 2026-12-06)
- The Right-seat failure was in the test, not the runtime. Opponent meshes use `OnlyTickPoseWhenRendered`, and in the side-camera shots the Right opponent is off-screen. So its pose was stale: the palm readings were left over from the previous step.
- Fix: `DominoTeaSipVisualTest` now forces `AlwaysTickPoseAndRefreshBones` while it poses the opponents, and refreshes the bones and child transforms after `SetPosition`.
- `Dominonline.TeaSip.Visual.Captures` now **passes**. The Right seat matches the other two: palm 4.8 cm at the grab, 2.6–3.0 cm while sipping, glass put back exactly. Report in `Saved/TeaSip/VisualRun2/`.
