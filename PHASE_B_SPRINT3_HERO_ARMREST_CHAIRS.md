# Phase B / Sprint 3 — Hero armrest chairs

Date: 2026-10-11. Project: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline`. UE 5.8.3; Blender 5.2.1 LTS. Map: `/Game/Maps/CafeGameplay_V2`. Starting and final HEAD: `3ed2dd61f3aa012fcdcece692beeace65dad1d6d`.

The four hero seats now use an isolated walnut armchair derivative with restrained brown seat/back upholstery. The original floor pivot, seat height, depth and overall back height are preserved. Desktop builds, regression tests, rendered comparisons and sampled seated contact checks passed. Actual forearm-rest animations and physical Android validation remain pending.

## Preservation and exact task inventory

Preflight recorded 15 already-modified tracked files and 1,046 untracked files. All prior work was retained. The original chair mesh/source, table mesh, hero walnut parent/instance, green felt/gold border, Domino Pack Rev 1, maps, skeletons, animation clips, gameplay/backend/network/scoring/timers, cameras and lights match their preflight bytes. No asset was staged or committed.

Exactly **13 versionable task files: 2 modified, 11 created**:

| Change | File | Purpose |
|---|---|---|
| Modified | [Source/Dominonline/DominoCafeEnvironmentV2.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoCafeEnvironmentV2.cpp>) | Four hero chairs only; named-slot validation and original chair fallback. |
| Modified | [ROADMAP.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ROADMAP.md>) | Sprint 3 outcome, limitations and next sprint. |
| Created | [PHASE_B_SPRINT3_HERO_ARMREST_CHAIRS.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/PHASE_B_SPRINT3_HERO_ARMREST_CHAIRS.md>) | This handoff. |
| Created | [ArtSource/Blender/Scripts/create_phase_b_armrest_chair.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/create_phase_b_armrest_chair.py>) | Deterministic Blender modeling and two FBX exports. |
| Created | [ArtSource/Blender/Scripts/import_phase_b_armrest_chair.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_phase_b_armrest_chair.py>) | Scoped Unreal importer and material setup. |
| Created | [ArtSource/Blender/Working/PhaseB/HeroChairs/SM_B_HeroArmrestChair.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/PhaseB/HeroChairs/SM_B_HeroArmrestChair.blend>) | Editable derivative source with both authored LODs. |
| Created | [ArtSource/Blender/Exports/PhaseB/HeroChairs/SM_B_HeroArmrestChair.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/PhaseB/HeroChairs/SM_B_HeroArmrestChair.fbx>) | LOD0 export. |
| Created | [ArtSource/Blender/Exports/PhaseB/HeroChairs/SM_B_HeroArmrestChair_LOD1.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/PhaseB/HeroChairs/SM_B_HeroArmrestChair_LOD1.fbx>) | LOD1 export. |
| Created | [ArtSource/Blender/Exports/PhaseB/HeroChairs/SM_B_HeroArmrestChair.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/PhaseB/HeroChairs/SM_B_HeroArmrestChair.json>) | Dimensions, per-piece bounds, UV contract and export hashes. |
| Created | [Content/Art/V2/PhaseB/HeroChairs/SM_B_HeroArmrestChair.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/PhaseB/HeroChairs/SM_B_HeroArmrestChair.uasset>) | New static mesh with two LODs and two sections. |
| Created | [Content/Art/V2/PhaseB/HeroChairs/MI_B_ChairWalnut.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/PhaseB/HeroChairs/MI_B_ChairWalnut.uasset>) | Chair-specific instance of the preserved hero walnut parent. |
| Created | [Content/Art/V2/PhaseB/HeroChairs/M_B_ChairUpholstery.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/PhaseB/HeroChairs/M_B_ChairUpholstery.uasset>) | Opaque restrained brown upholstery material. |
| Created | [Content/Art/V2/PhaseB/HeroChairs/MI_B_ChairUpholstery.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/PhaseB/HeroChairs/MI_B_ChairUpholstery.uasset>) | Chair upholstery instance. |

The implementation diff in the existing C++ file is confined to the chair-binding block in `ApplyPresentationAssets`. Only `BlenderHeroChairs` receives the derivative. Both named slots and their material pointers must exist; otherwise the original `SM_V2_CafeChair_A`, wood and cushion materials remain the complete fallback. No new scene components, transforms, collisions, lights, shadows, Tick work or animation systems were introduced. Secondary café furniture remains untouched.

[Baseline.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Baseline.json>) records SHA-256 of 1,495 existing versionable files. [PreservationResult.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/PreservationResult.json>) records **1,493/1,493 protected matches**, no missing originals, no unexpected added files, unchanged HEAD and an empty staged set. It also supplies exact task-file byte counts and hashes. [FinalGitStatus.txt](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/FinalGitStatus.txt>) contains the full retained dirty/untracked inventory: final **17 modified tracked / 1,057 untracked / 0 staged**. The audit was read as the primary reference and is unchanged.

## Design, dimensions and budget

The original chair remains at `ArtSource/Blender/Working/Furniture/SM_V2_CafeChair_A.blend` and `/Game/Art/V2/Furniture/SM_V2_CafeChair_A`. Its 44×43×80.5 cm envelope and 48.6 cm cushion top guided the derivative. Rounded walnut arm caps, small joinery bevels, tapered legs, stretchers and a bowed crest preserve a traditional tea-house silhouette without elaborate carving.

- New envelope: **55.4×43×80.5 cm**, floor-center pivot, unit scale. Seat frame remains 44×43 cm; cushion top **48.6 cm**.
- Arm tops: **66 cm**, 17.4 cm above the seat. Each rounded cap is **33.5×6.4×3.4 cm**, centered at X ±24.5 cm, with 42.6 cm clear inner width. Blender front/rear bounds are Y −15.5/+18 cm.
- Front arm posts span Z 44.8–62.8 cm. Back upholstery spans Z 54.5–74 cm; its front plane is at rear Y 16.5 cm. Overall back height remains 80.5 cm.
- Blender rear is +Y; FBX forward −Y/up Z converts the rear to Unreal −Y. Member-length UVs are authored for the unchanged walnut shader's U/V swap.

| Mesh / LOD | Triangles per chair | Wood / upholstery triangles | Render vertices | Screen size |
|---|---:|---:|---:|---:|
| Original LOD0 | 1,188 | Original two sections | — | 1.0 |
| Original LOD1 | 654 | Original two sections | — | 0.22 |
| Derivative LOD0 | **2,248** | 2,032 / 216 | 1,944 | 1.0 |
| Derivative LOD1 | **988** | 900 / 88 | 1,106 | **0.18** |

LOD1 reduces triangles by **56.05%** while retaining all 19 structural/upholstery pieces. Four hero chairs total 8,992 triangles at LOD0 or 3,952 at LOD1, an increase of 4,240/1,336 over the four original chairs. Two opaque slots per chair retain the existing eight-section total across four chairs; this is a section count, not a measured RHI draw-call total. Nanite is disabled; no collision shapes were generated. Existing runtime chairs remain `NoCollision`.

Source geometry checks found no non-manifold, degenerate or non-finite geometry. A separate export of the **actual Unreal render LODs**, including generated lightmap UVs, confirmed both triangle counts, two populated sections, 19 closed pieces, valid normals and UVs at both LODs. See [RenderedLODInspection.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Validation/RenderedLODInspection.json>). Independent generation into `Saved` reproduced both geometry/UV/material signatures; see [ReproducibilityVerification.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/ReproducibilityVerification.json>).

## Materials and textures

`MI_B_ChairWalnut` uses the read-only `/Game/Art/V2/PhaseB/HeroTable/M_B_HeroWalnut`. It adds no shared-material edits. One existing **512×512** `T_V2_GapWalnut` sample supplies base grain and roughness variation. Chair overrides: linear tint `(0.060, 0.036, 0.022)`, grain center 0.235, contrast 8, roughness 0.60, variation −1.2, specular 0.25 and metallic 0. The parent's roughness clamp remains 0.45–0.65. Texture coordinates are `(UV.V×3, UV.U×12)`; the derivative places structural length in UV.V, with 2 meters per UV unit and per-member offsets. No extra normal or end-grain texture was added.

`M_B_ChairUpholstery` / its instance use one existing **128×128** grayscale `T_V2_FeltWeave` sample. This reuses the texture without changing the felt. UV scale is 8×8; base color is `(0.075, 0.043, 0.026) × (0.85 + 0.30 × sample.R)`, roughness 0.82, specular 0.18, metallic 0. Opaque, one-sided Default Lit; nine graph nodes; no transparency, dynamic material updates or new textures.

Win64 material statistics: walnut 157 pixel / 140 vertex instructions; upholstery 153 pixel / 140 vertex instructions. Both report two samplers, one pixel texture sample and three engine-permutation vertex texture samples. These are desktop compiled statistics; each authored graph explicitly contains one wood/weave sample. They are not Android instruction or performance measurements. Full values and texture dimensions: [ImportResult.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/ImportResult.json>).

## Four-seat seated compatibility

The native environment offset is `(2.762837, −25.215571, 9.036833)` cm with no rotation. Chair transforms and character anchor/component offsets are unchanged; the shared 101-bone skeleton and all approved clips remain byte-identical.

| Position | Environment-relative chair location / yaw | Checked occupant and finding |
|---|---|---|
| Local | `(−85.76, 0, 0)` / −90° | No persistent full-body local avatar exists. Empty-chair/table clearance and the existing owner-only shuffle arms were inspected separately. No full-body pelvis/back contact is certified here. |
| Across | `(85.76, 0, 0)` / 90° | Mature; neutral, approved idle, play and shuffle source poses clear of added armrest/front-post/back-panel volumes; rendered contact views show no obvious new intersection. |
| Left | `(0, −101.888, 0)` / 0° | Young; independent source pose/clip checks and native close-up views clear the added geometry. |
| Right | `(0, 101.888, 0)` / 180° | Elder; independent source pose/clip checks and native close-up views clear the added geometry. |

The unchanged table edge is 32 cm inward from each chair origin. Caps stop 15.5 cm forward, leaving **16.5 cm horizontal cap/table clearance at all four positions**. The front posts leave 16.4 cm. Existing forward hand reach remains above the caps. The source neutral torso/back clearance is approximately 2.10 cm. The existing seat/pelvis relationship is preserved; the inherited 1.15 cm foot embed into the rug is unchanged.

Source inspection sampled **951 frames**: all three approved identity idles (202/220/244 frames), each identity with 28 PlayDomino frames and 67 Shuffle frames. All three neutral reference poses were checked. Added cap/post/back-panel bounding volumes contain no sampled character vertices. Minimum neutral vertical arm-cap gap is **2.3411 cm**; minimum live vertical gap is **3.9989 cm**, Elder right idle. The existing owner-arm asset was checked separately in neutral and **67 shuffle frames**: no sampled hits, minimum neutral vertical cap gap 2.6553 cm and live vertical gap 5.1597 cm. See [Contact inspection evidence](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Contact>).

These are 30 Hz skinned-vertex/volume probes with vertical cap-gap measurements plus rendered inspection, not a complete triangle collision proof. The current idles place elbows around 74 cm and wrists around 82.35–83.25 cm; they do **not** rest forearms on the 66 cm caps. The chair now provides plausible future support geometry, but natural resting and transitions to table reach require separately authorized Phase C animation/IK work. No clips, rigs, poses or state machines were changed.

## Genuine Unreal visual comparisons

All listed images are raw Unreal Win64 D3D11/SM5 renders, inspected at their actual sizes. The native `Dominonline.Palette.Visual.Runtime` test prepares an isolated, paused local presentation scene with an 18-tile constructed fixture. Same-process A/B switches only the four chair mesh/material bindings; camera and pose remain fixed within each pair. The table walnut and felt bindings are asserted unchanged. This is presentation evidence, not a completed legal match or Android capture.

Arm caps and the upholstered back silhouette are perceptible from normal seated/left/right gameplay views at both resolutions. Classic's established crop concentrates on the tabletop; the full chair shape is principally visible in seated and look views. Wood remains dark neutral brown with controlled highlights in the existing café lighting. Contact close-ups show the new caps and seat clearly. Grain remains fairly regular and upholstery has limited close-up detail; no separate end-grain regions or pore normal relief are claimed.

Thirty-two final images form these sixteen A/B pairs:

| View | 1280×720 before / after | 854×480 before / after |
|---|---|---|
| Classic | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/Classic_1280_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/Classic_1280_After.png>) | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/Classic_854_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/Classic_854_After.png>) |
| Seated | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/Seated_1280_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/Seated_1280_After.png>) | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/Seated_854_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/Seated_854_After.png>) |
| LookLeft | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/LookLeft_1280_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/LookLeft_1280_After.png>) | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/LookLeft_854_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/LookLeft_854_After.png>) |
| LookRight | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/LookRight_1280_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/LookRight_1280_After.png>) | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/LookRight_854_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/LookRight_854_After.png>) |
| ContactLocal | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactLocal_1280_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactLocal_1280_After.png>) | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactLocal_854_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactLocal_854_After.png>) |
| ContactAcross | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactAcross_1280_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactAcross_1280_After.png>) | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactAcross_854_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactAcross_854_After.png>) |
| ContactLeft | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactLeft_1280_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactLeft_1280_After.png>) | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactLeft_854_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactLeft_854_After.png>) |
| ContactRight | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactRight_1280_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactRight_1280_After.png>) | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactRight_854_Before.png>) / [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons/ContactRight_854_After.png>) |

Additional reviewed evidence:

- [Forced LOD0/LOD1 comparisons](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/Comparisons>): `ChairLOD0_1280.png`, `ChairLOD1_1280.png` and corresponding `_854` files. No missing caps/back parts or obvious silhouette collapse.
- [Final automatic LOD views](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/FinalLODChecks>): `AutoNear`, `AutoCross`, `AutoFar`, `DebugNear`, `DebugCross`, `DebugFar`, each `_1280.png` / `_854.png`. Inside-room cameras keep all chairs on automatic LOD selection. White/gray means LOD0 and red means LOD1 in the engine coloration: near all four LOD0, Cross and Far show LOD1 on all four visible chair silhouettes. Matching lit images retain the silhouette. Static transition samples do not measure temporal popping or device frame time.
- [Approved-idle close-ups](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/FinalChecks>): `ApprovedIdleAcross`, `ApprovedIdleLeft`, `ApprovedIdleRight`, both resolutions. Source animation sampling supplies the full clip coverage; a paused render can retain a reference pose until its bones update.
- [Correctly placed owner-arm probe](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/OwnerProbeFinal>): `OwnerStart`, `OwnerMid`, `OwnerEnd`, both resolutions. This labelled disposable inspection reuses an existing skeletal component with the unchanged owner-arm mesh/Shuffle clip at the native Local transform. The arm-only cut ends are expected; this is not a new local body or animation implementation. [OwnerProbeRuntimeInventory.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/OwnerProbeRuntimeInventory.json>) records actual transforms/bones and requested sample times. The paused owner probe retained its neutral/reference bone pose at all three requested times; these images validate static local placement, not three distinct rendered shuffle poses. The separate 67-frame source probe provides shuffle coverage.

Early diagnostic `Comparisons/lodfar_*` views outside the café and `FinalChecks/OwnerShuffle*` views with an incorrect probe anchor are **excluded** from acceptance. They remain only as debugging history. Final LOD and owner-probe directories supersede them. Historical fixed-name Palette screenshots overwritten by the native fixture were backed up before testing and restored byte-for-byte afterward.

## Build, tests and technical checks

| Check | Actual result / evidence |
|---|---|
| Win64 Development Game | PASS, exit 0; 30.36 s; [BuildGame.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/BuildGame.log>) |
| Win64 Development Editor | PASS, exit 0; 19.37 s; [BuildEditor.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/BuildEditor.log>) |
| Offline regression and presentation suite | **111 passed / 0 failed / 0 test warnings**, exit 0; [RegressionResults.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/RegressionResults.json>) |
| Rendered runtime presentation fixture | PASS, 1 test / 0 failures / 0 test warnings in each completed capture run; [Final LOD harness report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/FinalLODHarnessReport/index.json>) and [Owner probe harness report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/OwnerProbeHarnessReport/index.json>) |
| Blender source and actual Unreal LOD audit | PASS; dimensions, triangle counts, section counts, normals, UVs, closed geometry; evidence above |
| Generator reproduction | PASS; independent geometry/UV/material signatures match |
| Protected-file comparison | **1,493/1,493 match**, HEAD/staged unchanged, no original missing |
| Scoped whitespace / script syntax | PASS for both modified files and all new text files; Python AST parse PASS |
| Whole-tree `git diff --check` | Existing `Config/DefaultEditor.ini:6: new blank line at EOF.` remains the sole warning; file preserved |

Existing IncrediBuild license warning remains (builds succeeded in standalone mode). Engine GameFeatureData/startup and experimental plugin messages remain in logs; the offline suite's zero test warnings does not mean every engine log was warning-free. No extra regression tests were authored for the reversible material/mesh binding change; the existing chair-authority, character presentation, animation visibility and gameplay regression tests were run.

## Android limits and next sprint

Android Vulkan ES3.1 and OpenGL ES3.1 material compilation completed **4/4 shader jobs with no shader compilation errors**. Existing mobile walnut shader maps were reused; the new upholstery maps compiled and were saved in DDC. The commandlet body returned 0, while its overall process returned **1 due to existing GameFeatureData startup errors**; the overall command is not reported as a clean pass. See [AndroidChairShaders.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/AndroidChairShaders.log>) and [exact shader command](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/AndroidChairShadersCommand.json>).

ADB found **no connected physical device**. No Android GPU/CPU timing, draw calls, cooked texture residency, memory, thermals, antialiasing/grain stability, APK/AAB readiness or touch usability was measured. Desktop instruction statistics and triangle budgets cannot establish physical Android performance.

Recommended Sprint 4: choose a representative phone and renderer/profile, resolve existing platform/startup issues within their own scope, then validate table and chair materials, LOD transitions, silhouette/readability and CPU/GPU/memory/thermal costs on device. Phase C should separately author relaxed forearm-rest and table-reach idles against the 66 cm caps, including the local-avatar decision and full contact/IK review. Current approved poses remain intact.

## Reproduction

Run from the project root in PowerShell (regenerates only the derivative source/export paths):

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python-exit-code 1 --python 'ArtSource/Blender/Scripts/create_phase_b_armrest_chair.py'
```

Then import using UE PythonScriptPlugin in the full Editor. `StaticMeshEditorSubsystem` is unavailable in Python commandlets; that attempted invocation failed without saving assets and is retained in `ImportVerified.log`. The successful full-Editor repeat is recorded in `ImportVerifiedEditor.log` (process exit 0 and `ImportResult.json` PASS). This script saves only the four owned HeroChairs packages, verifies all other content bytes, asserts the actual imported mesh path, and replaces stale status with RUNNING/FAILED on errors. Use forward slashes in the Python script path:

```powershell
$chairImportArgs = @(
    '"C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Dominonline.uproject"',
    '-ExecutePythonScript="C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_phase_b_armrest_chair.py"',
    '-unattended', '-nop4', '-nosplash', '-RenderOffscreen', '-d3d11'
)
$chairImportProcess = Start-Process -FilePath 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -ArgumentList $chairImportArgs -WindowStyle Hidden -PassThru
$chairImportProcess.WaitForExit()
Get-Content -LiteralPath 'C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs/ImportResult.json'
```

Rebuild the Game/Editor targets after the C++ binding change. Source scripts are the versionable reproduction workflow; logs, pose probes, comparison capture helpers, JSON verification results and screenshots are under [Saved/PhaseBHeroChairs](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroChairs>) and are ignored by Git. Preserve that evidence separately when moving machines. No staging, commit, reset, clean or unrelated overwrite was performed.
