# Final reference polish — NOT READY

Validation date: 2026-10-05. Scope: the user's final face/hair, glass/tea, phone-pip and shuffle request. The supplied reference images define the visual target. Earlier visual-gap evidence and original source assets are preserved. Technical success is separate from visual acceptance.

## 1. Starting HEAD

`6d485edb4f20bd26218822541e8c2d1b9603726b`. HEAD remains unchanged; nothing was staged or committed.

## 2. Face improvements

Adjusted brow/nose shape, reduced overly shiny skin and head-normal strength, and used exposed-body vertex alpha to remove mismatched head-atlas normals on neck/hands. Reimported the three seated identities and refreshed their UI portraits. The derivative authoring lives in `ArtSource/Blender/**/ReferencePolish`; original Fab sources were not edited. Faces still look stylized and synthetic. **Reference-quality gate FAIL, P0 remains.**

## 3. Hair improvements

Projected the hair layer closer to the scalp (0.45–0.60 cm), varied fibre vertex colour and reshaped/lowered Elder's cap. Young remains a solid hair shell and Mature a uniform buzz layer. No groom was introduced. **Realistic hair gate FAIL, P0 remains.**

## 4. Eye result

Existing eye geometry/material remains stable and the captured identities have visible eyes without a new material defect. Fixed wide-eyed expressions still reduce facial realism; no new eye rig or expression system was added.

## 5. Glass result

Added a closed lathed armudu tea-service mesh with Brass/Glass/Tea slots. Glass uses surface translucency, rim-weighted opacity (0.14–0.62), roughness 0.1 and specular 0.6; no refraction input or SceneTexture sampling. Four visible services each have one translucent slot. Contour/transparency improved; reflection quality remains weak. **Partial visual improvement, not a reference-quality pass.**

## 6. Tea liquid result

Separate opaque, depth-coloured tea volume with roughness 0.24 and specular 0.36. Liquid reads separately from the glass, but the final close-up is too pale/matte for convincing dark amber tea. P1 material/lighting work remains.

## 7. Mobile domino readability result

Board tiles scale from 5×2.5 cm to 8×4 cm, with consistent placed-copy scale and larger black pips. Native hand pips increase from 6 to 7.2 logical units; divider increases to 1.8 px. **Local UI hand PASS at the captured viewport; distant Immersive board FAIL for a reliable phone readability gate.** Automated geometric separation is not a perceptual pass.

## 8. Local hand result

Seven tiles fit the native bottom hand; selected tile is highlighted and legal side controls remain usable. Own 3D hand and hand/action UI hide while presentation is busy and return afterwards. `09_DominoMobileHand.png` documents the selected hand. No Android touch/device verification is claimed.

## 9. Long-board result

Actual ordinary matches reached 25 tiles. Real 15/20/25 captures are saved, including `LongBoardMobile_15.png`, `LongBoardMobile_20.png` and primary `10_LongBoardMobile.png`. The new layout test covers 900 generated 28-tile paths without overlap. The chain fits, but far-row pips remain too small at 960×540. P0 readability remains.

## 10. Initial shuffle architecture

`ADominoShufflePresentation` is a local, nonreplicated presentation actor. It reuses the tile mesh with a fixed 28-instance face-down pool, bounded planar slide/yaw motion, and two material instances. No collision, physics, random-stream use or dynamic shadows. The menu's genuine VS COMPUTER start waits for the initial 2.2-second presentation before invoking the existing server start RPC. Pool is cleared before gameplay reveal.

## 11. Initial shuffle visual result

`11_PreGameShuffle.png` captures 28 face-down stones and the across-table player reaching forward. Camera is stable; hand controls are hidden. Functional presentation PASS; motion remains mechanical and does not establish reference-quality animation.

## 12. Losing-team selection logic

Winner Team 1 selects losing Team 0 seats 2,0 alternately. Winner Team 0 selects losing Team 1 seats 1,3 alternately. If preferred seat is unavailable, use its losing teammate; if both are unavailable, return no seat rather than pick the winner. A tie uses an available seat without inventing a losing team. Unit tests cover alternating choices, fallback, both missing and ties; runtime logs record SeatId.

## 13. Team 0/2 validation

Latest completed ordinary match logged losing-Team-0 seats `[2,0,2,0,2,0,2,0,2,0,2,0,2,0]`. Final-build local-owner smoke reached the second Team-0 loss naturally and selected seat 0, then returned to Idle with pool 0 and owner hidden. `owner_smoke.json`, `owner_cleanup.json` and `12_LoserShuffle.png` provide evidence. PASS for selection and cleanup.

## 14. Team 1/3 validation

Latest completed ordinary match logged losing-Team-1 seats `[1,3,1,3,1,3,1,3,1,3,1,3,1,3,1,3]`. A separate tie selected seat 2. Both losing teams were exercised through real completed hands, not forced visual triggers. PASS.

## 15. Shuffle animation result

Authored a 67-frame clip at 30 fps (2.2 seconds) on the existing 101-bone skeleton, with baked arm reach/elbow motion and torso lean. No runtime IK/Control Rig. Selected player plays the clip and resumes idle. Local seat uses a dedicated head/torso-free, two-LOD arm mesh (7,329 rendered LOD0 triangles, two opaque slots), hidden after mixing. The pool is offset 30 cm toward the selected player for reachable placement. **Open upper sleeve ends remain visible in the local view**, and motion needs natural hand contact polish; P1 remains.

## 16. Shuffle audio

Added deterministic 24 kHz mono 16-bit `SW_V2_ShuffleScrape` (1.6 s) and `SW_V2_ShuffleSettle` (0.23 s), routed through existing Effects preferences/caps. Mixing also uses existing placed-tile clacks every 0.4 s. Actual runtime `ShuffleActiveOutput.wav`: 48 kHz stereo, 2.837 s, peak 3,591, RMS 293.02, 205,606 nonzero samples, zero clipped samples. This establishes numerical output, not subjective listening approval. Temporary offscreen app-volume override and user preferences were restored. Earlier muted export produced no data and is preserved as a failed capture; it is not a mute-recording pass. No ambient bed added.

## 17. Result-to-shuffle timing

Public completed-hand snapshot holds the actual final chain, winner, awarded points and remaining counts for 1.2 s, then 2.2 s mixing. Duplicate serial is ignored; final match cancels shuffle and retains the completed board. Result banner was repositioned to avoid the across-seat badge. `13_ResultBeforeShuffle.png` shows actual Opponents +20 and 22 final stones; the ordinary final match retained 18 stones without shuffle.

## 18. Deal transition

Presentation pool/owner arms clear before current gameplay is revealed. **The server keeps its existing immediate redeal:** timers and bots advance beneath the local 3.4-second result/mix overlay. Reveal may already contain next-hand bot placements and fewer than seven remaining tiles. No server-synchronized pause/deal barrier was added. Initial start waits locally; subsequent hand transitions do not postpone the authoritative deal. This is a P1 limitation against a strict result → shuffle → server deal contract.

## 19. Performance impact

Runtime budget reports six local lights with one shadowed light, four visible tea services and one translucent slot per service. Shuffle is fixed at 28 instances, updates at 30 Hz only while presenting, and has no physics/collision/shadows. Three main characters retain two LODs (~99k combined LOD0 triangles); local arms add 7,329 LOD0 triangles only while visible instead of another full body. No grooms, runtime IK or new dynamic lights. This is a resource audit, not a measured Android FPS/memory pass.

## 20. Mobile viewport result

Classic, Immersive, selected hand, long board, loser shuffle and result captures use a 960×540 desktop render. Native hand/buttons fit; distant chain pips do not meet the final readability target. Face/hair/glass close-ups and main menu use 1600×900. No physical phone, APK, thermal or Android shader verification in this pass.

## 21. Gameplay regression

Two complete ordinary menu → VS COMPUTER matches used legal local RPC plays/passes, three normal bots and normal timers: first 20 hands, sets 1:3, points 35:116, 109 accepted local plays; latest 31 hands, sets 3:1, points 121:7, 168 accepted local plays and 24 pass requests. Both reached 25 tiles. A final-build partial smoke separately validated local-owner shuffle. The two full matches preceded the final owner-arm mesh; build/63-test suite/V1/owner smoke were rerun after it.

The selected authority audit finds 44/47 files unchanged; the other three only add the public completed-hand projection (`GameMode.cpp`, `GameState.cpp/h`). Removing that block makes GameMode equal HEAD after line-ending normalization. RNG, deal, scoring and turn rules were not modified. Projection includes public played tiles/counts, never private hand tiles.

An intermediate validation session crashed after a full-editor material job was accidentally consumed by a game-mode Python bridge. It is retained as **partial/failed harness evidence**, not a completed match or passing import. A separate full Editor retry succeeded. Editor and game job queues are now isolated; details are in `harness_failure_note.json`.

## 22. V1 regression

Final rendered D3D11 V1 run on `/Game/Maps/GAME`: one clean success, zero failures (`AutomationV1Final/index.json`, `v1_final.log`). `Content/Maps/GAME.umap` remains SHA-256 `d109c6a5afa92a692bdee270c47ac2b4693cef96f0736c413d7f53bdffe83b2e`. PASS for this regression scope.

## 23. Build

Final DominonlineEditor Win64 Development build on UE 5.8.3: **SUCCEEDED**, 27.27 s (`build10.log`). Existing EngineFontFace deprecation warning remains. Earlier failed builds/logs remain preserved; only the final build is reported as passing.

## 24. Automation exact count

`Automation RunTests Dominonline`: **63 PASSED / 0 FAILED / 0 NOT RUN** = 62 clean successes + one success with warning (`AutomationFinal63/index.json`). Warning test: `Dominonline.CharacterPresentation.ConfirmedTile`; world cleanup reports missing EndPlay for `CafeGameplay_V2_GestureTest`. Four meaningful new tests cover loser choice, pool/result/cleanup/authority isolation, 900 board layouts, and owner-arm shared-skeleton/LOD/triangle budget. Existing GameFlow assertions also verify real completed-hand projection. Technical PASS; this does not close visual P0 issues.

## 25. Screenshots

All 13 required fresh primary captures are in `Saved/Validation/FinalReferencePolish` and were visually reviewed. Their exact dimensions, timestamps and hashes are in `FINAL_REFERENCE_FILES.json`. Original capture pixels are not retouched; the contact sheet arranges resized previews only.

1. `01_MainMenu.png`
2. `02_ClassicMobile.png`
3. `03_ImmersiveMobile.png`
4. `04_Seat1Face.png`
5. `05_Seat2Face.png`
6. `06_Seat3Face.png`
7. `07_HairCloseup.png`
8. `08_TeaGlass.png`
9. `09_DominoMobileHand.png`
10. `10_LongBoardMobile.png`
11. `11_PreGameShuffle.png`
12. `12_LoserShuffle.png`
13. `13_ResultBeforeShuffle.png`

Additional real 15/20-tile, both-team shuffle, final-match captures, logs and audio are retained. See `FINAL_SELF_CRITIQUE.md` and `FinalReviewContactSheet.png` for the direct visual assessment.

## 26. Remaining P0/P1 issues

**P0:** synthetic faces/expressions, solid/simple hair, unreliable far-row phone pips. **P1:** weak glass reflections/pale tea; mechanical hand contact; open owner-arm sleeve ends; live server deal/timer advancement under local transition; darker/repetitive cafe lighting. Android performance and production multiplayer remain unverified/deferred. The supplied realistic cafe reference has not been reached.

## 27. git diff --check

Final audit: exit 0, no whitespace errors. Staged paths: zero. No stage, commit or git clean. All 482 protected baseline files retain recorded size/mtime; the baseline contains metadata, so this is not a content-hash proof for those protected files. Earlier Saved evidence and user helper scripts are retained.

## 28. Exact changed files

The table below is this pass's reconciled delta against its starting hash baseline and explicit authoring provenance. It is distinct from the cumulative dirty worktree. `FINAL_REFERENCE_FILES.json` supplies absolute paths, current SHA-256, starting hash where available and change classification; Saved validation artifacts have a separate complete evidence inventory. `ROADMAP.md` was already dirty and received this pass's status entry. The manifest's own hash is intentionally omitted to avoid self-reference.

<!-- PASS_FILES_START -->

82 paths: 40 modified, 42 new (including report/manifest).

| Change | Exact project-relative path |
|---|---|
| new | `ArtSource/Audio/ReferencePolish/SW_V2_ShuffleScrape.wav` |
| new | `ArtSource/Audio/ReferencePolish/SW_V2_ShuffleSettle.wav` |
| new | `ArtSource/Audio/ReferencePolish/generate_shuffle.py` |
| new | `ArtSource/Audio/ReferencePolish/import_shuffle.py` |
| new | `ArtSource/Audio/ReferencePolish/shuffle_audio_manifest.json` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Idle_Elder.fbx` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Idle_Mature.fbx` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Idle_Young.fbx` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Shuffle.fbx` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_Ref_ShuffleArms.fbx` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_Ref_ShuffleArms.json` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_V2_Seated_Elder.fbx` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_V2_Seated_Mature.fbx` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_V2_Seated_Young.fbx` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_Elder_Skin.png` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_Mature_Skin.png` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_OpponentNormalAtlas.png` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_Young_Skin.png` |
| new | `ArtSource/Blender/Exports/Characters/ReferencePolish/reference_character_manifest.json` |
| new | `ArtSource/Blender/Exports/ReferencePolish/SM_Ref_ArmuduTea.fbx` |
| new | `ArtSource/Blender/Exports/ReferencePolish/SM_Ref_ArmuduTea.json` |
| new | `ArtSource/Blender/Scripts/create_reference_polish.py` |
| new | `ArtSource/Blender/Scripts/create_shuffle_animation.py` |
| new | `ArtSource/Blender/Scripts/create_shuffle_arms.py` |
| new | `ArtSource/Blender/Scripts/import_reference_polish.py` |
| new | `ArtSource/Blender/Working/Characters/ReferencePolish/SK_Ref_ShuffleArms.blend` |
| new | `ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_Elder.blend` |
| new | `ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_Mature.blend` |
| new | `ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_Young.blend` |
| new | `ArtSource/Blender/Working/ReferencePolish/SM_Ref_ArmuduTea.blend` |
| modified | `ArtSource/UI/V2/Portraits/T_V2_Seat1.png` |
| modified | `ArtSource/UI/V2/Portraits/T_V2_Seat2.png` |
| modified | `ArtSource/UI/V2/Portraits/T_V2_Seat3.png` |
| modified | `Content/Art/V2/Characters/MainOpponents/Animations/A_V2_Idle_Elder.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Animations/A_V2_Idle_Mature.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Animations/A_V2_Idle_Young.uasset` |
| new | `Content/Art/V2/Characters/MainOpponents/Animations/A_V2_Shuffle.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Elder_Skin.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Eyes.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Hair.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Lower.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Mature_Skin.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Upper.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Young_Skin.uasset` |
| new | `Content/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Elder.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Mature.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Young.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Textures/T_V2_Elder_Skin.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Textures/T_V2_Mature_Skin.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Textures/T_V2_OpponentNormalAtlas.uasset` |
| modified | `Content/Art/V2/Characters/MainOpponents/Textures/T_V2_Young_Skin.uasset` |
| new | `Content/Art/V2/ReferencePolish/Materials/M_Ref_AmberTea.uasset` |
| new | `Content/Art/V2/ReferencePolish/Materials/M_Ref_Glass.uasset` |
| new | `Content/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.uasset` |
| new | `Content/Audio/V2/SW_V2_ShuffleScrape.uasset` |
| new | `Content/Audio/V2/SW_V2_ShuffleSettle.uasset` |
| modified | `Content/UI/V2/Portraits/T_V2_Seat1.uasset` |
| modified | `Content/UI/V2/Portraits/T_V2_Seat2.uasset` |
| modified | `Content/UI/V2/Portraits/T_V2_Seat3.uasset` |
| new | `FINAL_REFERENCE_FILES.json` |
| new | `FINAL_REFERENCE_POLISH.md` |
| modified | `ROADMAP.md` |
| modified | `Source/Dominonline/Domino3DPrototype.cpp` |
| modified | `Source/Dominonline/Domino3DPrototype.h` |
| modified | `Source/Dominonline/DominoCafeEnvironmentV2.cpp` |
| modified | `Source/Dominonline/DominoCafeHUD.cpp` |
| modified | `Source/Dominonline/DominoCharacterPresentation.cpp` |
| modified | `Source/Dominonline/DominoCharacterPresentation.h` |
| modified | `Source/Dominonline/DominoGameFlowTest.cpp` |
| modified | `Source/Dominonline/DominoGameMode.cpp` |
| modified | `Source/Dominonline/DominoGameState.cpp` |
| modified | `Source/Dominonline/DominoGameState.h` |
| modified | `Source/Dominonline/DominoPlayerController.cpp` |
| modified | `Source/Dominonline/DominoPlayerController.h` |
| modified | `Source/Dominonline/DominoPresentationAudio.cpp` |
| modified | `Source/Dominonline/DominoPresentationAudio.h` |
| modified | `Source/Dominonline/DominoPrototypeHUDWidget.cpp` |
| new | `Source/Dominonline/DominoShufflePresentation.cpp` |
| new | `Source/Dominonline/DominoShufflePresentation.h` |
| new | `Source/Dominonline/DominoShufflePresentationTest.cpp` |
| modified | `Source/Dominonline/DominoTileFaceWidget.cpp` |

<!-- PASS_FILES_END -->

## 29. Generated assets

Seven new cooked-asset sources, under existing Art/V2 and Audio/V2 cook coverage:

- `/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_Shuffle`
- `/Game/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms`
- `/Game/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea`
- `/Game/Art/V2/ReferencePolish/Materials/M_Ref_Glass`
- `/Game/Art/V2/ReferencePolish/Materials/M_Ref_AmberTea`
- `/Game/Audio/V2/SW_V2_ShuffleScrape`
- `/Game/Audio/V2/SW_V2_ShuffleSettle`

Existing three character meshes/idles, four textures, seven materials and three UI portrait assets were refreshed. LOD settings were processed but remain byte-identical. FBX/Blend/texture/WAV derivatives and their generators are included in the exact source inventory. No original Fab/Polyphoria asset was edited and no map asset changed in this pass.

## 30. Intentionally untracked source paths

New source, derivative art and generated assets remain untracked by instruction. Existing untracked files from earlier passes remain in place. The manifest lists every current untracked path separately from this pass's new paths; Saved validation files remain ignored evidence. No cumulative user file is classified as newly created solely because it lacks a selected starting hash.

<!-- UNTRACKED_START -->

Cumulative untracked paths: 705. Newly created in this pass and still untracked: 42.

- `ArtSource/Audio/ReferencePolish/SW_V2_ShuffleScrape.wav`
- `ArtSource/Audio/ReferencePolish/SW_V2_ShuffleSettle.wav`
- `ArtSource/Audio/ReferencePolish/generate_shuffle.py`
- `ArtSource/Audio/ReferencePolish/import_shuffle.py`
- `ArtSource/Audio/ReferencePolish/shuffle_audio_manifest.json`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Idle_Elder.fbx`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Idle_Mature.fbx`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Idle_Young.fbx`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Shuffle.fbx`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_Ref_ShuffleArms.fbx`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_Ref_ShuffleArms.json`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_V2_Seated_Elder.fbx`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_V2_Seated_Mature.fbx`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/SK_V2_Seated_Young.fbx`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_Elder_Skin.png`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_Mature_Skin.png`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_OpponentNormalAtlas.png`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_Young_Skin.png`
- `ArtSource/Blender/Exports/Characters/ReferencePolish/reference_character_manifest.json`
- `ArtSource/Blender/Exports/ReferencePolish/SM_Ref_ArmuduTea.fbx`
- `ArtSource/Blender/Exports/ReferencePolish/SM_Ref_ArmuduTea.json`
- `ArtSource/Blender/Scripts/create_reference_polish.py`
- `ArtSource/Blender/Scripts/create_shuffle_animation.py`
- `ArtSource/Blender/Scripts/create_shuffle_arms.py`
- `ArtSource/Blender/Scripts/import_reference_polish.py`
- `ArtSource/Blender/Working/Characters/ReferencePolish/SK_Ref_ShuffleArms.blend`
- `ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_Elder.blend`
- `ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_Mature.blend`
- `ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_Young.blend`
- `ArtSource/Blender/Working/ReferencePolish/SM_Ref_ArmuduTea.blend`
- `Content/Art/V2/Characters/MainOpponents/Animations/A_V2_Shuffle.uasset`
- `Content/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms.uasset`
- `Content/Art/V2/ReferencePolish/Materials/M_Ref_AmberTea.uasset`
- `Content/Art/V2/ReferencePolish/Materials/M_Ref_Glass.uasset`
- `Content/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.uasset`
- `Content/Audio/V2/SW_V2_ShuffleScrape.uasset`
- `Content/Audio/V2/SW_V2_ShuffleSettle.uasset`
- `FINAL_REFERENCE_FILES.json`
- `FINAL_REFERENCE_POLISH.md`
- `Source/Dominonline/DominoShufflePresentation.cpp`
- `Source/Dominonline/DominoShufflePresentation.h`
- `Source/Dominonline/DominoShufflePresentationTest.cpp`

<!-- UNTRACKED_END -->

## 31. NOT READY

**NOT READY FOR CHECKPOINT.** Build, 63-test automation, rendered V1, ordinary matches and shuffle selection/cleanup pass. Face/hair realism and distant phone readability remain P0 failures; glass and animation need further art work. Tests alone do not satisfy the requested visual gate. No readiness claim, stage or commit was made.
