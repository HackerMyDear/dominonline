# Heavy visual quality pass — NOT READY

Date: 2026-10-05. This pass is limited to faces, hair, distant/mobile pips, glass/tea, exposed sleeve edges and their presentation support. Build and regression checks pass. The visual gate remains **NOT READY** because faces/hair still read as synthetic, distant immersive pips remain marginal, and the glass/tea closeup is not convincing enough.

The prior `FINAL_REFERENCE_POLISH.md`, `FINAL_REFERENCE_FILES.json` and `FinalReviewContactSheet.png` were reviewed. Original game renders define acceptance; procedural authoring, topology counts and tests do not establish realism.

## 1. Starting HEAD

`6d485edb4f20bd26218822541e8c2d1b9603726b`. HEAD and the starting staged diff remain unchanged. No stage, commit or git clean was performed. The existing dirty tree is preserved as the baseline; only hash differences from `starting_inventory.json` are attributed to this pass.

## 2. Face fixes

Reauthored the three derivative seated meshes with smoother facial normals, relaxed medial brows/upper eyelids and quieter mouth corners. Added a 512 × 512 packed response atlas with independently controlled roughness (authored clamp 0.48–0.72), weak pore XY detail and subtle complexion variation. Existing face normals blend at 0.44 strength, skin specular is 0.24, and neck/hands retain the exposed-body normal mask. Eyes use a refreshed radial iris texture, roughness 0.27 and specular 0.30. No subsurface system was introduced. All three retain the existing 101-bone skeleton and animation assets.

Fresh settled-shader closeups show softer facial planes and less stark eye contrast. Orange skin, painted eyebrow/facial-hair detail, heavy sockets and a fixed stern expression still produce a mannequin impression. **Partial improvement; realism P0 remains.**

## 3. Hair fixes

Young has a swept opaque shell with a part, uneven hairline and directional fibre response. Mature has an exposed/receding crown with side/back hair. Elder retains a cloth cap and grey side hair. A 256 × 256 texture varies colour and roughness; specular is restrained to 0.20. No groom or transparent strand cards were added. Hair uses the existing opaque material contract.

The three silhouettes separate more clearly. Young still resembles a helmet, recession edges are too simple, and Elder's side locks/cap brim look rigid. **Partial improvement; realistic-hair P0 remains.**

## 4. Character diversity result

Young: swept dark hair, narrower head, teal shirt. Mature: receding crown, moustache, broader face, cream shirt. Elder: grey facial/side hair, cap, age lines and muted light shirt. Existing per-identity idle clips and seated silhouettes are preserved. The identities remain distinguishable in gameplay, although their shared eye/brow/mouth construction still reduces facial individuality. **Diversity maintained; no claim of reference-quality identity realism.**

## 5. Distant pip readability

Only V2 presentation changes: larger pip cylinders, near-black unlit ink, a separate clear centre divider, reduced ivory specular/detail response and a modestly higher, steeper immersive camera. Pip diameter is 0.68 cm before placed-board XY scale (1.088 cm at scale 1.6). Six-pattern geometric spacing keeps approximately 0.10 cm minimum unscaled clearance. Board tile footprint/layout and logical values are unchanged. New `/Game/Art/V2/Materials/M_V2_PipInk` has no texture mip dependency. V1 follows its existing material/geometry branch.

Native captures contain a real 20-tile chain, with public values recorded in `runtime_match.json`; ordinary legal requests and normal bots reached 25 tiles. Contrast/dividers improve, especially in Classic view. Far dense patterns still merge in immersive view. **Phone-scale immersive gate FAIL.**

## 6. Mobile readability result

Tested native desktop viewport captures at 800 × 450, 960 × 540 and 1280 × 720. The table below records the smallest projected pip minor axis in near/mid/far screen-Y groups; 19 nonblank board tiles are measured, with one blank tile excluded. Geometry measurements support the diagnosis and do not substitute for visual review.

| Capture | Near min px | Mid min px | Far min px |
| --- | ---: | ---: | ---: |
| LongBoard_800x450 | 1.465 | 1.425 | 1.269 |
| 06_LongBoardMobile | 1.758 | 1.71 | 1.522 |
| LongBoard_1280x720 | 2.344 | 2.28 | 2.03 |
| 10_ClassicMobile | 3.095 | 3.058 | 2.875 |

Own UI hand remains readable. Classic 960 × 540 is substantially clearer. Immersive 800 × 450 and 960 × 540 are not reliable for every 5/6 value; 1280 × 720 helps without closing the small-phone gate. These are Windows D3D11 SM5 viewport tests, not Android hardware, APK, touch, thermal or mobile-shader validation.

## 7. Glass fix

Rebuilt the armudu wall as a continuous rounded thin profile with welded poles and corrected normals. The existing glass material now uses Surface ForwardShading, roughness 0.065, specular 0.50, Fresnel exponent 4.2/base 0.035 and rim-weighted opacity about 0.035–0.554. A bounded ambient Fresnel edge response (maximum 0.22 linear) supports the rim without visible bloom. It is an artisted edge response, not physical refraction. No refraction, SceneTexture sampling, extra dynamic light, SSR or Two Sided fallback was introduced.

The upper glass is clearer than the prior milky volume, but its rim remains dark and reflections weak against the felt. **Glass realism P1 remains.** Surface translucency choices follow [Epic's lit-translucency documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/lit-translucency-in-unreal-engine).

## 8. Tea fix

Liquid is a separate closed opaque volume, with linear amber base `(0.080, 0.018, 0.0018)`, depth factor 0.30–1.00, wall roughness 0.17, surface roughness 0.085 and specular 0.48. It has no emission. Tea now reads as dark amber rather than pale orange and is distinct from the upper clear glass. The flat opaque top and hard segmented highlight still resemble a solid fill. **Colour improvement; believable liquid P1 remains.**

## 9. Armrest root cause

The active hero chair `SM_V2_CafeChair_A` is closed and has no armrests. The apparent exposed armrest defect was the local-shuffle arm/sleeve mesh: weight-filter extraction removed adjacent faces without capping its cuts. Three extracted parts contained 95 + 266 + 134 = **495 open boundary edges**. The old tea mesh also had duplicated pole seams. This was a mesh boundary issue, not a lighting or Two Sided issue.

## 10. Armrest fix

Closed 34 cap regions, retained boundary weights and averaged added cap-centre weights. Skeleton/rest pose and existing shuffle clip remain unchanged. Generic Unreal LOD reduction initially reopened a cap seam; an authored watertight LOD1 replaces that reduction and detaches the shared reduction policy for this mesh.

Actual Unreal rendered-LOD export, welded only at UV/material seams using 0.00001 m tolerance, reports **zero boundary edges, zero nonmanifold edges and zero zero-area faces** for arms LOD0/LOD1, tea LOD0/LOD1 and chair LOD0/LOD1. Arms have 7,824 / 4,066 rendered triangles; tea 4,096 / 1,720; chair 1,188 / 654. Materials remain one-sided. Evidence: `props_rendered_lod_topology.json`, original LOD screenshots and authored derivative FBX/Blend files. This closes the topology defect; wrist/cap silhouette and natural hand contact still require visual judgement.

The owner mesh is configured to evaluate its pose even when starting below the raised camera frame, and stops mesh ticking when hidden. This is local presentation behavior only. The ordinary owner LOD captures show arms below the table, with recorded animation positions [0.0, 0.0] seconds (`BeforeGameTimeLODRefresh/runtime_owner_lods.json`). Paused LOD switching exposed a pose/capture limitation; these images do not establish correct animated hand contact or fully expose every upper cut. Closed rendered-LOD topology is verified, while the animated visual gate remains open. A later capture attempt completed an ordinary match 3:0 without another owner shuffle and then failed its next-match harness call; `capture_owner_lods_error.txt` is retained as failed evidence.

## 11. Lighting adjustments

No broad café relight or new light actors. The improvement comes from smoother normals, independent roughness, restrained specular, ink contrast and glass surface response under existing lights. Map/environment assets remain unchanged. Existing light/translucency budget is retained; no measured phone FPS or memory claim is made. Three character DCC LOD0 budgets remain below 35k each (34,721 / 33,505 / 34,657; 102,883 combined) with two imported LODs each.

## 12. Screenshots created

All ten required original screenshots exist under `Saved/Validation/HeavyVisualPass`. Pixel data is unretouched. Closeups were refreshed after shader compilation settled. Long-board captures use ordinary match state, not fabricated logical values.

| Original capture | Dimensions |
| --- | --- |
| [01_Seat1Face.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/01_Seat1Face.png>) | 1600 × 900 |
| [02_Seat2Face.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/02_Seat2Face.png>) | 1600 × 900 |
| [03_Seat3Face.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/03_Seat3Face.png>) | 1600 × 900 |
| [04_HairCloseup.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/04_HairCloseup.png>) | 1600 × 900 |
| [05_FarDominoMobile.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/05_FarDominoMobile.png>) | 960 × 540 |
| [06_LongBoardMobile.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/06_LongBoardMobile.png>) | 960 × 540 |
| [07_TeaGlass.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/07_TeaGlass.png>) | 1600 × 900 |
| [08_ArmrestFix.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/08_ArmrestFix.png>) | 1600 × 900 |
| [09_ImmersiveForward.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/09_ImmersiveForward.png>) | 960 × 540 |
| [10_ClassicMobile.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/10_ClassicMobile.png>) | 960 × 540 |

Additional originals: `Hair_Seat2.png`, `Hair_Seat3.png`, `LongBoard_800x450.png`, `LongBoard_1280x720.png`, `Classic_800x450.png`, `Armrest_LOD1.png`, `ChairTopology.png`, DCC previews and fresh rendered regression captures. [Review contact sheet](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/HeavyVisualPass/HeavyReviewContactSheet.png>) only arranges resized previews; native files define readability. `HEAVY_VISUAL_FILES.json` records dimensions/hashes and all generated evidence paths. Failed pause/camera/LOD experiments remain in separate diagnostic folders.

## 13. Self-critique

Faces still look mannequin-like: warm uniform colour, heavy shared brows, fixed stern mouth and flat dark eyes outweigh improved smoothness/roughness. Hair still looks artificial: Young's mass is too continuous, Mature's recession is abrupt and Elder's side locks/brim are rigid. Distant immersive pips have stronger ink but inadequate pixel height for dense values at phone scale. Glass is clearer but too dark around its upper rim, with insufficient reflection cues. Tea has the correct darker amber family but an opaque flat top. Mesh boundaries are closed at both render LODs; topology success alone does not certify natural-looking cuff/cap shape or believable shuffling contact.

## 14. V1 result

Final rendered `/Game/Maps/GAME` run: **1 clean PASS / 0 FAILED / 0 NOT RUN**, report created `2026.10.05-11.09.11` UTC. `Content/Maps/GAME.umap` remains SHA-256 `d109c6a5afa92a692bdee270c47ac2b4693cef96f0736c413d7f53bdffe83b2e`. See `AutomationV1/index.json` and `v1.log`. Fresh root test captures were copied into `FinalRenderedRegressionRootCaptures`; 26 historical root PNGs were restored from backups with matching hashes and baseline modification times.

## 15. Build

`DominonlineEditor Win64 Development`: **SUCCEEDED**, final `build_complete.log`, 18.45 seconds. This build includes the four final presentation C++ files. Failed intermediate builds (compiler/API correction and an Editor DLL lock) remain as diagnostic evidence; they are not reported as successes.

## 16. Automation exact count

Final `Automation RunTests Dominonline`: **63 PASSED / 0 FAILED / 0 NOT RUN** = 62 clean successes + 1 success with warning. Report created `2026.10.05-11.06.27` UTC, `Automation/index.json`, `automation.log`. The warning remains `Dominonline.CharacterPresentation.ConfirmedTile`: missing EndPlay cleanup for the gesture-test world. No tests were added in this pass. Animation/skeleton/LOD, board-layout, game-flow and authority checks retain their existing suite coverage.

## 17. git diff --check

**PASS**, exit code 0, empty stdout; existing LF→CRLF advisory warnings are recorded in `pass_delta.json`. HEAD, index bytes and staged diff are unchanged. All **482 protected ArtSource/Fab, Content/Polyphoria and c1/c2 script files** are byte-identical to the pass baseline. All **47 selected gameplay-authority files** are unchanged. The four modified C++ files affect only visual tile components, V2 camera composition and local owner-mesh ticking; deal, RNG, scoring, timers, turn rules and logical pips are untouched.

Historical PNG evidence was restored. The prior manifest supplies 177 Saved evidence hashes; mismatches: []. **Saved-wide preservation exception:** Unreal/UBT startup rewrote/rotated existing `Saved/Logs` automatically and refreshed runtime cache/Editor state metadata. The final audit reports missing historical paths: `Saved/Logs/AutoSDKInfo-backup-2026.09.22-22.32.00.json`, `Saved/Logs/AutoSDKInfo-backup-2026.09.22-22.32.00.txt`. There was no complete original Saved/log-content backup, so byte-for-byte preservation of all Saved files cannot be claimed. No fake replacement logs were created. Exact metadata changes are in `saved_preservation_audit.json`; this limitation is separate from the visual/regression verdict.

## 18. Exact changed files

Pass-only content delta: **18 modified / 34 new / 0 deleted**. The two report deliverables are included. Intermediate, Binaries, DerivedDataCache, Saved and .vs are excluded from project-content hashing and listed as evidence/generated locations separately. Existing changes before this pass are not counted. Two new script `__pycache__` files are incidental authoring outputs and are listed explicitly.

| Change | Exact project path |
| --- | --- |
| new | [ArtSource/Blender/Exports/Characters/HeavyVisualPass/SK_V2_Seated_Elder.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/HeavyVisualPass/SK_V2_Seated_Elder.fbx>) |
| new | [ArtSource/Blender/Exports/Characters/HeavyVisualPass/SK_V2_Seated_Mature.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/HeavyVisualPass/SK_V2_Seated_Mature.fbx>) |
| new | [ArtSource/Blender/Exports/Characters/HeavyVisualPass/SK_V2_Seated_Young.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/HeavyVisualPass/SK_V2_Seated_Young.fbx>) |
| new | [ArtSource/Blender/Exports/Characters/HeavyVisualPass/T_Heavy_Eyes.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/HeavyVisualPass/T_Heavy_Eyes.png>) |
| new | [ArtSource/Blender/Exports/Characters/HeavyVisualPass/T_Heavy_HairResponse.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/HeavyVisualPass/T_Heavy_HairResponse.png>) |
| new | [ArtSource/Blender/Exports/Characters/HeavyVisualPass/T_Heavy_SkinResponse.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/HeavyVisualPass/T_Heavy_SkinResponse.png>) |
| new | [ArtSource/Blender/Exports/Characters/HeavyVisualPass/heavy_character_manifest.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/HeavyVisualPass/heavy_character_manifest.json>) |
| new | [ArtSource/Blender/Exports/HeavyVisualPass/SK_Ref_ShuffleArms.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/HeavyVisualPass/SK_Ref_ShuffleArms.fbx>) |
| new | [ArtSource/Blender/Exports/HeavyVisualPass/SK_Ref_ShuffleArms_LOD1.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/HeavyVisualPass/SK_Ref_ShuffleArms_LOD1.fbx>) |
| new | [ArtSource/Blender/Exports/HeavyVisualPass/SM_Ref_ArmuduTea.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/HeavyVisualPass/SM_Ref_ArmuduTea.fbx>) |
| new | [ArtSource/Blender/Exports/HeavyVisualPass/arms_lod1_topology.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/HeavyVisualPass/arms_lod1_topology.json>) |
| new | [ArtSource/Blender/Exports/HeavyVisualPass/heavy_visual_props_manifest.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/HeavyVisualPass/heavy_visual_props_manifest.json>) |
| new | [ArtSource/Blender/Scripts/__pycache__/create_heavy_visual_characters.cpython-314.pyc](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/__pycache__/create_heavy_visual_characters.cpython-314.pyc>) |
| new | [ArtSource/Blender/Scripts/__pycache__/import_heavy_visual_characters.cpython-314.pyc](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/__pycache__/import_heavy_visual_characters.cpython-314.pyc>) |
| new | [ArtSource/Blender/Scripts/audit_heavy_visual_render_lods.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/audit_heavy_visual_render_lods.py>) |
| new | [ArtSource/Blender/Scripts/create_heavy_visual_arms_lod.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/create_heavy_visual_arms_lod.py>) |
| new | [ArtSource/Blender/Scripts/create_heavy_visual_characters.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/create_heavy_visual_characters.py>) |
| new | [ArtSource/Blender/Scripts/create_heavy_visual_props.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/create_heavy_visual_props.py>) |
| new | [ArtSource/Blender/Scripts/export_heavy_visual_props_audit.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/export_heavy_visual_props_audit.py>) |
| new | [ArtSource/Blender/Scripts/import_heavy_visual_characters.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_heavy_visual_characters.py>) |
| new | [ArtSource/Blender/Scripts/import_heavy_visual_props.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_heavy_visual_props.py>) |
| new | [ArtSource/Blender/Scripts/import_heavy_visual_readability.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_heavy_visual_readability.py>) |
| new | [ArtSource/Blender/Working/Characters/HeavyVisualPass/SK_V2_Seated_Elder.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/HeavyVisualPass/SK_V2_Seated_Elder.blend>) |
| new | [ArtSource/Blender/Working/Characters/HeavyVisualPass/SK_V2_Seated_Mature.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/HeavyVisualPass/SK_V2_Seated_Mature.blend>) |
| new | [ArtSource/Blender/Working/Characters/HeavyVisualPass/SK_V2_Seated_Young.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/HeavyVisualPass/SK_V2_Seated_Young.blend>) |
| new | [ArtSource/Blender/Working/HeavyVisualPass/SK_Ref_ShuffleArms.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/HeavyVisualPass/SK_Ref_ShuffleArms.blend>) |
| new | [ArtSource/Blender/Working/HeavyVisualPass/SK_Ref_ShuffleArms_LOD1.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/HeavyVisualPass/SK_Ref_ShuffleArms_LOD1.blend>) |
| new | [ArtSource/Blender/Working/HeavyVisualPass/SM_Ref_ArmuduTea.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/HeavyVisualPass/SM_Ref_ArmuduTea.blend>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Elder_Skin.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Elder_Skin.uasset>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Eyes.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Eyes.uasset>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Hair.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Hair.uasset>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Mature_Skin.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Mature_Skin.uasset>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Young_Skin.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Materials/M_V2_Identity_Young_Skin.uasset>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms.uasset>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Elder.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Elder.uasset>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Mature.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Mature.uasset>) |
| modified | [Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Young.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Young.uasset>) |
| new | [Content/Art/V2/Characters/MainOpponents/Textures/T_Heavy_Eyes.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Textures/T_Heavy_Eyes.uasset>) |
| new | [Content/Art/V2/Characters/MainOpponents/Textures/T_Heavy_HairResponse.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Textures/T_Heavy_HairResponse.uasset>) |
| new | [Content/Art/V2/Characters/MainOpponents/Textures/T_Heavy_SkinResponse.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Characters/MainOpponents/Textures/T_Heavy_SkinResponse.uasset>) |
| modified | [Content/Art/V2/Materials/Instances/MI_V2_DominoIvory.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Materials/Instances/MI_V2_DominoIvory.uasset>) |
| modified | [Content/Art/V2/Materials/Instances/MI_V2_DominoSelected.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Materials/Instances/MI_V2_DominoSelected.uasset>) |
| new | [Content/Art/V2/Materials/M_V2_PipInk.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Materials/M_V2_PipInk.uasset>) |
| modified | [Content/Art/V2/ReferencePolish/Materials/M_Ref_AmberTea.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/ReferencePolish/Materials/M_Ref_AmberTea.uasset>) |
| modified | [Content/Art/V2/ReferencePolish/Materials/M_Ref_Glass.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/ReferencePolish/Materials/M_Ref_Glass.uasset>) |
| modified | [Content/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.uasset>) |
| new | [HEAVY_VISUAL_FILES.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/HEAVY_VISUAL_FILES.json>) |
| new | [HEAVY_VISUAL_PASS.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/HEAVY_VISUAL_PASS.md>) |
| modified | [Source/Dominonline/Domino3DPrototype.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/Domino3DPrototype.cpp>) |
| modified | [Source/Dominonline/DominoCharacterPresentation.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoCharacterPresentation.cpp>) |
| modified | [Source/Dominonline/DominoPlayerController.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPlayerController.cpp>) |
| modified | [Source/Dominonline/DominoViewRig.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoViewRig.cpp>) |

See [HEAVY_VISUAL_FILES.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/HEAVY_VISUAL_FILES.json>) for starting/final hashes, sizes, absolute paths, generated Saved evidence, protected integrity, authority audit and test counts. It omits its own digest to avoid a self-referential hash.

## 19. Generated assets

New Unreal assets: `T_Heavy_SkinResponse`, `T_Heavy_HairResponse`, `T_Heavy_Eyes` under `Content/Art/V2/Characters/MainOpponents/Textures`, plus `Content/Art/V2/Materials/M_V2_PipInk.uasset`. Existing seated Young/Mature/Elder meshes and five skin/hair/eye materials are refreshed in place; existing owner-arm mesh, tea mesh, glass/tea materials and two V2 ivory/selected instances are refreshed in place. No map, skeleton or animation `.uasset` changed.

Derivative sources include three character FBXs/Blends, three packed/image PNGs, owner-arm LOD0/LOD1 FBXs/Blends, tea FBX/Blend, manifests and eight authoring/import/audit scripts. Actual asset paths appear in `heavy_character_import_assets.json`, `heavy_props_import_assets.json` and the exact delta above. Original Fab/Polyphoria sources and previous pass derivatives are retained.

## 20. Remaining P0/P1 visual issues

- **P0 — face realism:** synthetic facial colour/features and fixed expressions remain visible in all three closeups.
- **P0 — hair realism:** continuous Young shell and rigid recession/grey-side-lock silhouettes remain artificial.
- **P0 — phone distant pips:** dense far-row values remain unreliable at immersive 800 × 450 and 960 × 540.
- **P1 — glass/tea realism:** weak dark rim/reflections and opaque flat liquid top remain unconvincing.
- **P1 — local shuffle presentation:** mesh closure is verified; cuff/cap silhouette and natural hand contact still need polish. This pass does not certify reference-quality shuffle motion.

No unrelated gameplay redesign was included.

## 21. READY FOR NEXT PHASE or NOT READY

**NOT READY.** Build, 63-test automation, rendered V1 regression, protected project-source integrity and closed render-LOD topology pass. Remaining face/hair, distant immersive pips and glass/liquid issues prevent the requested visual gate from passing. Nothing was staged or committed.
