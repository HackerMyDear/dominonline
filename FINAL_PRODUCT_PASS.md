# V2 product convergence pass

Implementation and runtime evidence: 2026-10-02. Final evidence review and report: 2026-10-05.

**NOT READY FOR FINAL PRESENTATION CHECKPOINT.** The playable presentation improved, but the supplied realistic cafe references remain the quality target. These are internal review captures, not final store/trailer artwork. No files were staged or committed.

## Requested 31-point report

| # | Topic | Result and evidence |
|---|---|---|
| 1 | Starting HEAD | `6d485edb4f20bd26218822541e8c2d1b9603726b`; implementation baseline `3cd5f5f`. HEAD remains unchanged. The recorded working-tree audit already contained eight modified presentation files and five new UI files from the continuing work; it was not a clean snapshot. |
| 2 | Biggest quality problems | P0: opaque eyelash cards, unreadable eyes, inconsistent exposure, leaked internal opening sentinel. P1: debug-style interface, plain felt, primitive tea service, sparse room and repeated opponents. P2: LOD/shadow cost, camera transition, result feedback. The sparse room/repeated-character P1 gaps remain. |
| 3 | Visual fixes | Shared green/brass/ivory UI, licensed serif brand, graphical owner hand, original felt/carpet details, armudu mesh, darker wood, skin/eye/hair textures, fixed lashes, public count racks, locked exposure, smooth V2 view transition. |
| 4 | Hero table | Existing Blender table retained; width expanded through presentation scale, recessed green felt and gold geometric border. Tea stays on wooden edges. Menu-only ten-tile decorative chain hides in gameplay. Furniture still needs richer wood/material detail. |
| 5 | Dominoes | Real 5 cm tile mesh retained. Black pips and ivory read in closeup; UI tiles use vector pip patterns and selection outline. V2 pips switch from 960-triangle spheres to 512-triangle flat cylinders, 46.7% less geometry per pip. V1 remains unchanged. Individual pip components still create draw overhead. |
| 6 | Main characters | Textured derivative: 50,279 rendered triangles at LOD0, 101 bones, five opaque slots. 520 opaque lash faces removed from derivative only. Named slot tinting fixes FBX material reorder. Faces now read, but all three opponents share one stylized model and clothing needs contact/seam polish. |
| 7 | Background cafe | Existing Fab table sets and four seated background patrons retained; woven carpet and warmer materials added. Primitive room architecture, repetitive patrons, sparse floor and limited cultural furnishing remain below the references. Background patrons remain static. |
| 8 | Lighting | Three rectangular lights and three point lights; only TableKey casts shadows. Cafe lighting is shared by placed editor environment and gameplay. Device renderer/GPU cost remains unmeasured. |
| 9 | Post-process | Editor/runtime exposure min=max=1, bias=1.15; motion blur, gameplay DOF and color fringe disabled; restrained bloom/vignette. Same saved V2 environment drives both views. V1 keeps its separate lighting. |
| 10 | Classic | Table-focused framing, full felt/board visible; seated bodies hidden while public backs and seat labels remain. Latest 22-tile board fits. Three visible opponent portraits/presentations requested by the original camera brief are still missing. Tiny world-space pips require the larger UI hand for readable mobile input. |
| 11 | Immersive | Three seated bodies, forward and ±30-degree captures; existing look clamp/recenter retained. V2 transitions blend over 0.32 seconds. Three lifecycle cycles confirm bodies return without respawning. |
| 12 | HUD | Owner-only graphical hand; legal left/right controls, public counts, actual team parity, timer, pass notice and score delta banner. Free opening says Open with any tile; match banner names the winning side. 1280×720 design scales inside SafeZone. Native tests/captures pass; physical Android touch, unusual aspect ratios, avatars/icons and final ornament need work. |
| 13 | Main menu | Same live cafe and palette; six action cards; Play vs Computer works. Online Match/Private Room explicitly Coming Soon. How to Play explains existing rules; Settings describes actual view controls and missing sound. Default local game map is V2; both maps and required art/fonts are cooked explicitly. |
| 14 | Animation | Existing 30 Hz breathing/glance/turn/pass/result presence and baked 0.9-second arm play retained. Seated derivative uses the original skeleton. No animation/network authority rewrite. Distinct expressions/character personalities remain limited. |
| 15 | Hand-to-domino | Real public-confirmed moves observed: 16 attached copies in a 30-second Immersive observation, peak 1. Existing release 0.42 s/landing 0.65 s retained. Full-match completion and menu travel leave zero attached copies. |
| 16 | Long-run gameplay | Two real matches completed: 421.59 s, sets 2:3, max 24 tiles; 417.31 s, sets 0:3, score 19:112, max 25 tiles, 17 human pass requests. Human driver uses only its own legal hand/RPCs; bots use normal timers, no board seed or time dilation. These full matches precede the last wording/flat-pip changes; the final binary additionally completed a fresh 22-tile hand, +21 points and 7/7/7/7 redeal. |
| 17 | Android geometry/draw/material audit | Final 22-tile Classic snapshot: 309 visible static components, 365 material sections, 154,132 static LOD0 triangles before culling/LOD. Immersive adds at most 150,837 main-character triangles/15 sections at LOD0, or 60,330 triangles at LOD1. Sections are an upper bound, **not measured RHI draw calls**. This is still substantial; no Android FPS/thermal claim. |
| 18 | LODs | Main opponent: 50,279/20,110 rendered triangles, 32,326/14,880 vertices, five sections per LOD, screen threshold 0.5. Chair: 1,188/654 triangles (0.22); background Patron003: 10,199/4,590 (0.5); background table/chairs: 4,948/2,721 (0.38). Automated contract checks base geometry, second LOD, rig and named materials. Device distance/quality evaluation remains. |
| 19 | Texture budget | 17 V2 textures audited: ten Fab maps capped at 1024; new skin 1024, hair/felt/carpet 512, eyes 256; old wood/weave 128. Fifteen stream, two old 128 textures do not. Approx. 63.17 MiB for **all** audited textures as RGBA8 plus full mip chains, including unused assets; this is a reference upper payload estimate, not resident/compressed GPU memory. No unnecessary 4K/8K output. Font glyph atlas/cook sizes/device memory remain to measure. |
| 20 | Shadow/light cost | Six local lights, one shadowed key. Final static snapshot has 79 shadow-enabled components before culling. Tea, racks, pips and background sets/patrons have no dynamic shadows; main bodies retain key-light shadows in Immersive. VSM/Lumen desktop settings and rectangular lights require mobile renderer profiling. |
| 21 | V1 regression | `/Game/Maps/GAME`: rendered Classic runtime test PASS on final binary, one success/no warning/no failure. Map SHA256 matches baseline: `D109C6A5AFA92A692BDEE270C47AC2B4693CEF96F0736C413D7F53BDFFE83B2E`. V1 cameras, backend and pip representation remain available. |
| 22 | Build | `DominonlineEditor Win64 Development` SUCCEEDED. Final build log: `Saved/Validation/FinalProductPass/build.log`. Intermediate material-import and test compilation/assertion errors were corrected; they are not presented as successful runs. |
| 23 | Automation exact count | `Automation RunTests Dominonline`: **56 PASSED / 0 FAILED / 0 NOT RUN** (55 clean successes + 1 success with existing World cleanup warning). Three meaningful new CafeV2 tests: ProductHUD, LightingContract, DetailedOpponentAsset. Additional ClientContext V1 rendered test: **1 PASSED / 0 FAILED**; do not count it as part of the Editor 56. Reports: AutomationReleasePass and AutomationV1ReleasePass. |
| 24 | Fresh screenshot results | Ten fresh 1600×900 final-binary captures listed below. Eyes/pips readable; menu and hand no longer overflow; long board fits; +21/redeal banner and free-opening hint visible. Room/characters/tea remain stylized and materially below the supplied references. Closeups temporarily move the real camera and restore it; all board/result captures arise through legal play. |
| 25 | ROADMAP | ACTIVE — NOT READY FOR FINAL PRESENTATION CHECKPOINT. Historical completed stages remain historical. Current art, sound and Android gaps are explicitly listed; no final shipping claim. |
| 26 | Git diff check | `git diff --check` exit 0. `git status --short --untracked-files=all`, `git diff --stat`, `git diff --name-only` recorded. Staging area empty; HEAD unchanged. |
| 27 | Exact changed files | Complete tracked modifications and new pass files are listed below and in `FINAL_PRODUCT_FILES.json`. That manifest also retains the complete protected user-untracked list. |
| 28 | Exact generated assets | 31 Unreal asset writes: 20 new assets and 11 existing material/LOD assets updated. CafeGameplay_V2 map is a separate modified file. Exact disk paths listed below; no original Fab/Stage5 source replaced. |
| 29 | Intentionally untracked source paths | Exact Blender exports/generators/working files/textures and licensed font sources are listed in the manifest. User ArtSource/Fab/**, Content/Polyphoria/** and c1/c2 helpers remain untouched and unstaged. Saved/** evidence/runtime tooling is ignored and unstaged. |
| 30 | Remaining limitations | Distinct believable Azerbaijani characters; richer cafe architecture/props/wood/glass; clothing and hand contact; final avatar/icon/ornament treatment including visible Classic opponent portraits; UI click, tile placement, cafe ambience and result audio. Audio audit found no implemented runtime cues; Settings says Coming Soon. Physical mobile input/profile, APK/AAB, production Host/Join, authentication, monetization, analytics and store release remain deferred. Android SDK SetupSDK fails in the final Editor log, so packaging readiness has not been established. Existing engine startup GameFeatureData/Python-toolset messages are separate from project test outcomes. |
| 31 | Checkpoint decision | **NOT READY** against the supplied final visual quality bar. Gameplay/Win64 checks and internal review artifacts pass; reference-quality art and device validation are outstanding. |

## Fresh captures

| File | Inspection |
|---|---|
| `Saved/Validation/FinalProductPass/01_MainMenu.png` | Menu fits six cards; live table decoration. |
| `Saved/Validation/FinalProductPass/02_ClassicGameplay.png` | Clear Classic table and owner hand. |
| `Saved/Validation/FinalProductPass/03_ImmersiveForward.png` | Three seated opponents; face/eye readability. |
| `Saved/Validation/FinalProductPass/04_ImmersiveLeft.png` | Left look; persistent HUD. |
| `Saved/Validation/FinalProductPass/05_ImmersiveRight.png` | Right look; persistent HUD. |
| `Saved/Validation/FinalProductPass/06_CharacterCloseup.png` | Readable iris/skin; stylized model and hair limitations visible. |
| `Saved/Validation/FinalProductPass/07_DominoCloseup.png` | Flat black pips; ivory body and border readable. |
| `Saved/Validation/FinalProductPass/08_BackgroundCafe.png` | Cafe dressing remains sparse and patrons repetitive. |
| `Saved/Validation/FinalProductPass/09_LongBoard.png` | Real 22-tile legal chain fits. |
| `Saved/Validation/FinalProductPass/10_ResultState.png` | Real +21 score banner, free opening and fresh deal. |

Capture hashes/timestamps are in the manifest. Additional evidence: `lifecycle.json`, `standalone_lifecycle.json`, `runtime_gestures.json`, `full_match_first_complete.json`, `full_match_before_hint_fix.json`, `final_hand.json`, `final_runtime_budget.json`, `performance.json`, `editor_parity.json` and build/automation logs under `Saved/Validation/FinalProductPass/`. The optional Python click-smoke probe could not reflect the native widget lookup; it is not counted as a passing UI/touch test.

## Exact tracked modifications

```text
BLENDER_PIPELINE.md
Config/DefaultEngine.ini
Config/DefaultGame.ini
Content/Art/V2/Fab/Characters/SittingPeople/Meshes/SM_Fab_Patron_003.uasset
Content/Art/V2/Fab/RoundTableAndChairs/Meshes/SM_Fab_RoundTableAndChairs.uasset
Content/Art/V2/Furniture/SM_V2_CafeChair_A.uasset
Content/Art/V2/Materials/Instances/MI_V2_ChairCushion.uasset
Content/Art/V2/Materials/Instances/MI_V2_ChairWood.uasset
Content/Art/V2/Materials/Instances/MI_V2_DominoGroove.uasset
Content/Art/V2/Materials/Instances/MI_V2_DominoIvory.uasset
Content/Art/V2/Materials/Instances/MI_V2_DominoSelected.uasset
Content/Art/V2/Materials/Instances/MI_V2_TableFelt.uasset
Content/Art/V2/Materials/Instances/MI_V2_TableWood.uasset
Content/Art/V2/Materials/M_V2_Surface_Master.uasset
Content/Maps/CafeGameplay_V2.umap
ROADMAP.md
Source/Dominonline/Domino3DPrototype.cpp
Source/Dominonline/DominoCafeEnvironmentV2.cpp
Source/Dominonline/DominoCafeEnvironmentV2.h
Source/Dominonline/DominoCharacterPresentation.cpp
Source/Dominonline/DominoCharacterPresentation.h
Source/Dominonline/DominoMainMenuWidget.cpp
Source/Dominonline/DominoMainMenuWidget.h
Source/Dominonline/DominoPlayerController.cpp
Source/Dominonline/DominoPlayerController.h
Source/Dominonline/DominoPrototypeHUDWidget.cpp
Source/Dominonline/DominoPrototypeHUDWidget.h
Source/Dominonline/DominoViewRig.cpp
Source/Dominonline/DominoViewRig.h
```

## Exact new pass files (unstaged)

```text
ArtSource/Blender/Exports/Characters/Final/SK_V2_Seated_Detailed.fbx
ArtSource/Blender/Exports/Characters/Final/T_V2_OpponentSkinAtlas.png
ArtSource/Blender/Exports/Characters/Final/detail_manifest.json
ArtSource/Blender/Exports/Domino/SM_V2_MenuChain.fbx
ArtSource/Blender/Exports/Domino/SM_V2_MenuChain.json
ArtSource/Blender/Exports/Props/SM_V2_ArmuduTea.fbx
ArtSource/Blender/Exports/Props/SM_V2_ArmuduTea.json
ArtSource/Blender/Scripts/create_final_cafe_props.py
ArtSource/Blender/Scripts/create_final_carpet.py
ArtSource/Blender/Scripts/create_final_character_detail.py
ArtSource/Blender/Scripts/create_final_felt_texture.py
ArtSource/Blender/Scripts/create_final_menu_chain.py
ArtSource/Blender/Scripts/import_final_cafe_identity.py
ArtSource/Blender/Scripts/import_final_product_assets.py
ArtSource/Blender/Textures/T_V2_HeroFeltDetail.png
ArtSource/Blender/Textures/T_V2_WovenCarpet.png
ArtSource/Blender/Working/Domino/SM_V2_MenuChain.blend
ArtSource/Blender/Working/Props/SM_V2_ArmuduTea.blend
ArtSource/Fonts/CormorantGaramond/CormorantGaramond-Bold.ttf
ArtSource/Fonts/CormorantGaramond/CormorantGaramond[wght].ttf
ArtSource/Fonts/CormorantGaramond/OFL.txt
ArtSource/Fonts/CormorantGaramond/provenance.json
ArtSource/Fonts/CormorantGaramond/upstream_info.md
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Eyes.uasset
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Hair.uasset
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Lower.uasset
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Skin.uasset
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Upper.uasset
Content/Art/V2/Characters/MainOpponents/Meshes/LOD_V2_Opponent.uasset
Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Detailed.uasset
Content/Art/V2/Characters/MainOpponents/Textures/T_V2_OpponentEyes.uasset
Content/Art/V2/Characters/MainOpponents/Textures/T_V2_OpponentHair.uasset
Content/Art/V2/Characters/MainOpponents/Textures/T_V2_OpponentSkinAtlas.uasset
Content/Art/V2/Domino/SM_V2_MenuChain.uasset
Content/Art/V2/Materials/M_V2_HeroFelt.uasset
Content/Art/V2/Materials/M_V2_TeaBrass.uasset
Content/Art/V2/Materials/M_V2_TeaGlass.uasset
Content/Art/V2/Materials/M_V2_TeaLiquid.uasset
Content/Art/V2/Materials/M_V2_WovenCarpet.uasset
Content/Art/V2/Materials/Textures/T_V2_HeroFeltDetail.uasset
Content/Art/V2/Materials/Textures/T_V2_WovenCarpet.uasset
Content/Art/V2/Props/SM_V2_ArmuduTea.uasset
Content/UI/V2/Fonts/FF_V2_Brand.uasset
FINAL_PRODUCT_FILES.json
FINAL_PRODUCT_PASS.md
Source/Dominonline/DominoCafeHUD.cpp
Source/Dominonline/DominoCafeMenu.cpp
Source/Dominonline/DominoCafeProductTest.cpp
Source/Dominonline/DominoPresentationStyle.h
Source/Dominonline/DominoTileFaceWidget.cpp
Source/Dominonline/DominoTileFaceWidget.h
```

## Exact Unreal asset outputs

```text
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Eyes.uasset
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Hair.uasset
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Lower.uasset
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Skin.uasset
Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Detailed_Upper.uasset
Content/Art/V2/Characters/MainOpponents/Meshes/LOD_V2_Opponent.uasset
Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Detailed.uasset
Content/Art/V2/Characters/MainOpponents/Textures/T_V2_OpponentEyes.uasset
Content/Art/V2/Characters/MainOpponents/Textures/T_V2_OpponentHair.uasset
Content/Art/V2/Characters/MainOpponents/Textures/T_V2_OpponentSkinAtlas.uasset
Content/Art/V2/Domino/SM_V2_MenuChain.uasset
Content/Art/V2/Fab/Characters/SittingPeople/Meshes/SM_Fab_Patron_003.uasset
Content/Art/V2/Fab/RoundTableAndChairs/Meshes/SM_Fab_RoundTableAndChairs.uasset
Content/Art/V2/Furniture/SM_V2_CafeChair_A.uasset
Content/Art/V2/Materials/Instances/MI_V2_ChairCushion.uasset
Content/Art/V2/Materials/Instances/MI_V2_ChairWood.uasset
Content/Art/V2/Materials/Instances/MI_V2_DominoGroove.uasset
Content/Art/V2/Materials/Instances/MI_V2_DominoIvory.uasset
Content/Art/V2/Materials/Instances/MI_V2_DominoSelected.uasset
Content/Art/V2/Materials/Instances/MI_V2_TableFelt.uasset
Content/Art/V2/Materials/Instances/MI_V2_TableWood.uasset
Content/Art/V2/Materials/M_V2_HeroFelt.uasset
Content/Art/V2/Materials/M_V2_Surface_Master.uasset
Content/Art/V2/Materials/M_V2_TeaBrass.uasset
Content/Art/V2/Materials/M_V2_TeaGlass.uasset
Content/Art/V2/Materials/M_V2_TeaLiquid.uasset
Content/Art/V2/Materials/M_V2_WovenCarpet.uasset
Content/Art/V2/Materials/Textures/T_V2_HeroFeltDetail.uasset
Content/Art/V2/Materials/Textures/T_V2_WovenCarpet.uasset
Content/Art/V2/Props/SM_V2_ArmuduTea.uasset
Content/UI/V2/Fonts/FF_V2_Brand.uasset
```

To review locally: open `Dominonline.uproject`, load `/Game/Maps/CafeGameplay_V2`, press Play, then Play vs Computer. At the table, Seated view switches to Immersive; the Menu button returns to a fresh local menu/world.
