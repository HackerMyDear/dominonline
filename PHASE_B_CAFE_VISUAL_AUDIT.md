# Phase B — CafeGameplay_V2 visual audit and hero walnut material

Date: 2026-10-11 (Asia/Baku). Status: **Sprint 1 audit retained; Sprint 2 hero material implemented with desktop validation (appended below)**.

Project: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline`

Engine: installed Unreal Engine 5.8.3, verified from `C:\Program Files\Epic Games\UE_5.8\Engine\Build\Build.version` (CL 58210709). Target: Android. Map: `/Game/Maps/CafeGameplay_V2`.

Verified HEAD: `168463d850264afa4f45360572ec71ec3c0f5d57` — `feat: complete global visual palette overhaul v2`. The working tree already contained 184 dirty/untracked status entries. This report assesses that existing working tree, rather than claiming the checkpoint alone contains every inspected asset. The initial SHA-256 manifest covers 1,491 existing project files: [Baseline.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Baseline.json>).

## Decision

Keep the existing hero table, chairs, green felt and approved domino pack. The table is already inexpensive geometry with useful bevels and appropriate playing proportions. Its broad, rather uniform reddish wood response is a more immediate quality problem than its polygon count. The smallest next sprint should introduce a **hero-only walnut material**, leaving the shared café walnut parent, lighting, gameplay and felt untouched.

The café has an identifiable warm palette, armudu tea, carpets, benches, pendant shades, secondary tables and animated patrons. It still reads as an assembled prototype in its repeated wall decoration, simple windows, uniform material response and sparse architectural depth. Those are later, separate tasks. Android production readiness remains unproven.

## 1. Inspection method and evidence limits

- Read native scene constructors, asset bindings, camera and character presentation code, map metadata, renderer configuration, Blender generators and import provenance.
- Loaded the actual map and asset registry in a disposable full Unreal Editor process with NullRHI: 55 meshes, 46 textures, 95 materials/instances and no Blueprint assets within the inspected `/Game/Art/V2` set. This is an asset inventory, not a list of simultaneously rendered objects. Unused legacy variants are included.
- Inspected five Blender files in Blender 5.2.1 LTS with auto-execution disabled, without saving or exporting: hero table, hero chair, older ReferencePolish tea, the currently imported FinalP0Closure tea and a current Mature character source.
- Used the existing compiled `Dominonline.Palette.Visual.Runtime` fixture to enter the V2 local presentation with isolated in-memory account services. Its 18-tile board is a deliberately constructed visual fixture, not a legal completed match or multiplayer validation.
- Native screenshots use the actual Unreal renderer on Windows, D3D11/SM5, Intel UHD Graphics 770, at 1280×720 and 854×480. Small resolution is a mobile-oriented **desktop viewport**, not an Android renderer or device test. Temporary review camera/UI visibility changes are confined to the disposable process.
- No engine/project compilation, Android cook, APK, deployment or physical device test was performed. Shader instruction counts, Android GPU overdraw, compressed resident texture memory, thermal behavior and sustained phone frame times were not measured.

Evidence inventories: [AssetInventory.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/AssetInventory.json>), [BlenderInventory.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/BlenderInventory.json>). All new raw evidence resides in `Saved/PhaseBCafeAudit/`, which is ignored by Git; it must be copied separately when handing off the audit to another machine.

## 2. Current scene inventory

| System | Actual construction / asset | Assessment |
|---|---|---|
| Scene shell | `Source/Dominonline/DominoCafeEnvironmentV2.cpp`; placed native `DominoCafeEnvironmentV2_0` in `Content/Maps/CafeGameplay_V2.umap` | Extend the existing actor; no Blueprint or scene architecture restart needed. Map actor offset is approximately `(2.76, -25.22, 9.04)` cm. |
| Room | 920×1000 cm floor, 320 cm ceiling; native cube walls, wainscot, piers and beams | Useful enclosure and scale; visibly simple depth and repeated trim. |
| Hero table | `Content/Art/V2/Furniture/SM_V2_DominoTable_Hero.uasset` | 1,296 triangles, one LOD, two slots: wood and felt. Blender bounds 112×112×76 cm; live scale `(0.96, 1.248, 1)` gives approximately 107.52×139.78×76 cm. |
| Hero chairs | `Content/Art/V2/Furniture/SM_V2_CafeChair_A.uasset`, four instances/components | 1,188 / 654 triangles across two LODs; 44×43×80.5 cm; two slots. Keep seated contact and authoritative chair transforms. |
| Secondary tables/chairs | `Content/Art/V2/Fab/RoundTableAndChairs/Meshes/SM_Fab_RoundTableAndChairs.uasset`, two sets | 4,948 / 2,721 triangles; two slots; approximately 166×168×80 cm. More convincing grain than the hero table in the room review. |
| Hero walnut | `Content/Art/V2/Materials/Instances/MI_V2_TableWood.uasset` → `Content/Art/V2/VisualGap/Materials/M_V2_GapWalnut.uasset` | Shared parent also serves other wood. One 512 texture sample multiplied by color, constant roughness/specular, no normal input. |
| Green felt | `MI_V2_TableFelt.uasset` → `Content/Art/V2/HeroTable/Materials/M_V2_HeroFelt.uasset` | Existing green playing field with gold border and felt detail. Preserve all geometry, color, border and shader behavior. |
| Brass | GapBrass/ReferencePolish materials on cabinet, trays, pendants, saucers and trim | Accent vocabulary exists. Hero table has no dedicated brass geometry/material slot; its gold felt ornament must not be mistaken for a metal inlay. |
| Rugs | WarmCarpet palette on hero rug, framed wall rugs and bench details | Warm identity is useful; repeated large diamond motifs appear coarse and identical. |
| Windows | Opaque warm neutral panes and mullions built from native shapes | No convincing exterior depth, courtyard/Baku view or layered window assembly in the inspected scene. |
| Tea | `Content/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.uasset` | 4,080 / 2,448 triangles, 8×8×7.14 cm, three slots. Current imported provenance is FinalP0Closure/Tea, not the older 1,728-triangle ReferencePolish Blender source. |
| Dressing | VisualGap tea cabinet 3,492 tri; tray 1,668; sugar dish 996; pendant 528; plant 1,104 | Most individual props are inexpensive. Repeated small components/material sections are a larger submission concern. |
| Main seated characters | MainOpponents Young, Mature, Elder meshes; identity idles and existing shuffle/play clips | Three distinct identities, two LODs each, five slots each. Keep animation, skeleton, pose/contact and gameplay event integration. |
| Background patrons | Four FinalMaxVisual skeletal patrons, replacing static patron fallbacks | Existing distance/visibility animation throttling is valuable; no need to recreate crowd flow. |
| Local owner | `SK_Ref_ShuffleArms` | 7,824 LOD0 triangles; visible during mixing only. Do not count it as an always visible fourth full character. |
| Camera | `Source/Dominonline/DominoViewRig.cpp`, `DominoPlayerController.cpp` | Classic table and immersive seated modes already exist, including limited ±30° V2 look. |
| Lights | Three rect lights plus three point lights | Six visible local lights; table key casts shadows, five fills/practicals do not. Desktop fills are broad and relatively neutral. |
| Post-process | Native unbound volume | Fixed exposure range, bias 1.15, bloom 0.07, vignette 0.10; motion blur and DOF disabled. |

The loaded editor map exposes 327 mesh-component records on the native environment actor, all Movable, with 138 marked visible before gameplay initialization. This includes hidden fallback geometry and is **not** a measured draw-call count. Runtime mode inventories supersede editor visibility for a specific view.

The primary paused runtime fixture exposes 165 enabled static mesh components, 194 component material slots and 216,524 LOD0 static triangles when all enabled instances in the entire world are counted. These values precede frustum culling, occlusion, rendered LOD and pass selection; the constructed board is fixed while the dealt local hand varies between launches. Classic enables four background skeletal patrons; immersive enables those four plus the three main opponents. Four tea mesh components are enabled; eight shelf tea meshes are hidden. Three existing instanced public racks contain seven backs each. Their instancing and the approved pack must remain intact.

### Source provenance that must remain distinct

Hero table and chair sources:

- `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\ArtSource\Blender\Working\Furniture\SM_V2_DominoTable_Hero.blend`
- `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\ArtSource\Blender\Working\Furniture\SM_V2_CafeChair_A.blend`
- Generator: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\ArtSource\Blender\Scripts\create_hero_table.py`
- Existing exported table FBX: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\ArtSource\Blender\Exports\Furniture\SM_V2_DominoTable_Hero.fbx`

The active tea's geometry source is `ArtSource/Blender/Working/FinalP0Closure/Tea/SM_Ref_ArmuduTea.blend` and import FBX is `ArtSource/Blender/Exports/FinalP0Closure/Tea/SM_Ref_ArmuduTea.fbx`. Its Blender slot order and imported Unreal slot order differ; future bindings must use verified slot names, rather than assuming Blender indices. The older `Working/ReferencePolish/SM_Ref_ArmuduTea.blend` is a different version and must not overwrite the current mesh.

## 3. Existing quality, weaknesses and missing elements

### Suitable foundations

The table's bevelled frame, apron and four legs provide enough silhouette detail for gameplay distance. The elongation fits the existing board and seating; changing dimensions would affect tile clearances and camera composition. The felt separates cream dominoes from walnut clearly. Green does not dominate the supporting room palette in the inspected classic and café views.

The low-cost chairs, warm carpets, room trim, actual tea silhouette and two secondary table groups already establish a tea-house setting. Background patrons give scale and social context. Preserve those foundations and improve their response and placement in small passes.

### Polish priorities

1. **Hero walnut:** broad rails read as almost uniformly reddish blocks. Grain lacks convincing direction/end-grain distinction at gameplay distance, while uniform roughness makes highlights broad and synthetic. Existing instance scalar names such as `Roughness`, `DetailStrength` and `TextureTiling` are legacy overrides; the current parent graph uses constants and may ignore them. Editing those instance values alone is not a reliable fix.
2. **Chair response/contact:** cushions and wood remain simple, and close inspection should judge grounded legs, seated pelvis/back contact and silhouette separately. Preserve the present seat transforms until a dedicated character/contact test demonstrates a problem.
3. **Architecture:** large flat wall areas, identical framed rugs, repeated mullions and very simple windows limit realism. Add depth with selective reveals, trim and an opaque exterior card later; a full transparent exterior or new café rebuild is unnecessary.
4. **Floor/rug scale:** broad floorboards and very large geometric rug motifs need scale review from both cameras. Reduce repetition through layout and a small number of material variations, rather than adding many unique high-resolution textures.
5. **Tea/brass:** the existing armudu geometry is present and worth preserving. Glass and liquid shaders use synthetic Fresnel/reflection terms, translucent surface lighting, and no connected refraction input. Their broad pale glints and ornament transmission need separate close-up review; photographic transmission is not established by an asset name.
6. **Characters:** the identities are recognizable, but rigid hair/cap silhouettes and painted facial boundaries still limit naturalism. This is a separate art pass, not justification to alter validated pose or match event logic.
7. **Lighting:** maintain cream readability and warm practical accents without pushing the entire room orange. Broad fills help visibility but flatten some material distinctions; hard contact/shadow transitions merit a later controlled pass after mobile renderer selection.

Missing/weak items are architectural window depth, a convincing exterior glimpse, selective relief/edge detail, more natural localized brass wear and a documented Android lighting/reflection strategy. Additional hookah, drink bottles, seeds or many table props are optional atmosphere assets; prioritize play-space clearance and mobile visibility before adding them.

## 4. Android performance assessment

### Measured metadata, not device performance

| Finding | Evidence / scope | Implication |
|---|---|---|
| Hero 1,296 triangles / two sections | Unreal mesh metadata and Blender source agree | Already cheap; no decimation or Nanite conversion needed for the immediate sprint. |
| Four chairs 4,752 LOD0 triangles combined | Mesh metadata, before LOD/frustum selection | Geometry is modest; reuse materials and consider instancing only when it helps actual submissions. |
| Three main opponents 101,239 LOD0 triangles combined | Asset registry triangle metadata: Young 34,497, Mature 32,865, Elder 33,877 | Larger than furniture; classic hides main bodies. Do not treat this sum as submitted triangles in every camera. |
| Four background patrons 36,935 LOD0 triangles combined | Elder + Mature + Young + Mature registry metadata | Existing LOD and animation throttling should be checked in the actual phone view. |
| 46 source textures | 2×128, 5×256, 13×512, 15×1024, 11×2048 | All 2048 sources are capped: ten Fab textures to 1024 and old hair to 512. No 4K/8K source in this inspected set. Caps are not residency/ASTC measurements. |
| Two tiny NeverStream textures | 128 walnut/felt legacy textures | Negligible by themselves; avoid blanket streaming changes. |
| Tea and glass translucent | Loaded material graphs | Overlap and pixel coverage require overdraw checks; no shader instruction count was obtained. |
| Amber tea uses full mobile precision | `M_Ref_AmberTea` MFPM_FULL; glass MFPM_DEFAULT | Preserve the existing tea precision fix. Restrict future full precision changes to demonstrated needs. |
| Environment components are Movable | Loaded map metadata | Repeated native boxes, cylinders, trims and material variants are submission candidates; no static-lighting bake currently exists. |
| Six local lights, one shadow-casting key | Native scene/light inventory | Rect-light/fill behavior must be checked in the chosen Android rendering path; desktop visual success is insufficient. |

Skeletal LOD1 vertex counts were obtained, but LOD1 triangle counts were not. Generated chair/Fab LOD1 source MeshDescription reports zero UV channels through the inspection API; that does **not** prove render UVs are absent. Verify rendered LOD transitions before modifying UVs or rebuilding assets.

### Estimated risks and recommended measurements

- **Draw calls / CPU:** many separate Movable decor components, runtime MIDs and five material sections per patron can cost more than the table's triangles. Measure `stat RHI` and `stat scenerendering` per camera on the target phone. Batch repeated mullions, piers, trim and shared props using compatible shared materials/ISM or curated combined meshes after measuring; preserve movable gameplay tiles and independent character actors.
- **GPU overdraw / transparency:** overlapping tea glass and liquid, plus UI coverage, are plausible hotspots. Measure shader complexity/quad overdraw where supported and use device GPU captures. Keep background tea small, use its existing LOD, and evaluate a separate opaque far-distance representation only if needed.
- **Dynamic lighting / shadows:** inspect the key's coverage and actual mobile shadow path; avoid adding dynamic shadow lights. Fill lights should have a tested fallback in the selected mobile path. A baked/static-lighting conversion requires its own configuration and validation sprint.
- **Texture memory:** measure streaming residency, cooked compression and target resolution, rather than summing every library texture. Keep a hero response texture at 512 unless a fixed-camera comparison proves it needs more. Do not enable NeverStream or full precision globally.
- **Shader complexity:** graph sample/node counts are structural observations. The installed Python API did not expose material instruction stats. Obtain compiled Android material stats before declaring shaders cheap.
- **LOD / animation:** existing chair, tea, secondary table and character LODs are useful. Main poses use 30 Hz and render visibility policy; background poses step down approximately 20 → 8 → 3 Hz with distance and stop beyond the visibility/range gate. Paused screenshots do not measure this runtime cost.
- **Reflections:** no reflection-capture actor was found among the loaded map actors; tea uses authored reflection-like shader terms. Test modest reflection support in the chosen renderer before adding global high-cost reflections.

`Config/DefaultEngine.ini` targets Desktop/Maximum and enables Lumen-related GI/reflection settings, virtual shadows, distance fields, ray tracing, Substrate and DX12/SM6 by default. The audit deliberately captured D3D11/SM5. These flags are configuration facts, not proof that each feature ran in these images or will run on Android. The project has no dedicated `Config/DefaultDeviceProfiles.ini` at audit time. Renderer choice and Android profiles are a separate readiness gate.

Epic's [mobile optimization guidance](https://dev.epicgames.com/documentation/en-us/unreal-engine/optimization-and-development-best-practices-for-mobile-projects-in-unreal-engine) recommends measuring draw calls on the target device and accounting for material sections. Its [mobile performance guidance](https://dev.epicgames.com/documentation/en-us/unreal-engine/performance-guidelines-for-mobile-devices-in-unreal-engine) describes the lighting, transparency and precision tradeoffs. The risk ranking here is an inference from those principles and the local inventory. No historical tablet triangle budget is adopted as a modern Android acceptance target.

## 5. Recommended Blender tasks

1. Keep original table/chair sources read-only. For later geometry work, create derivatives under `ArtSource/Blender/Working/PhaseB/HeroTable/` and export under `ArtSource/Blender/Exports/PhaseB/HeroTable/`.
2. Audit rail, apron and leg grain direction in UV0; establish distinct end-grain regions. The current table uses one UV layer and joined geometry. A material-only sprint should first determine whether current UVs are adequate.
3. If necessary in a later sprint, adjust only wood UV islands and bevel normals on a derivative; keep felt vertices, scale, origin, slot names and transforms identical. Do not run the existing broad import/rebuild scripts across approved assets.
4. Add an optional restrained brass trim as a separate low-poly derivative only after material polish. Proposed cap: 200 triangles and one additional section, with evidence that the visual benefit outweighs its submission cost. No change to the approved felt ornament.
5. Later room work: a small modular window reveal, restrained panel/trim variations and a low-poly outdoor depth card. Avoid high-poly carving and unseen geometry.
6. Later chairs: polish cushion roughness and wood grain before rebuilding the silhouette. Validate all four seated contacts and both LODs if geometry changes.

## 6. Recommended Unreal material and lighting tasks

- New hero-specific opaque walnut parent and instance; reuse the existing 512 walnut color texture initially. Expose actual color, tiling and roughness parameters. Add restrained roughness variation using existing texture information or one packed 512 response texture. Validate active parent connections; do not rely on inherited stale instance overrides.
- Keep the shared `M_V2_GapWalnut`, room/secondary furniture materials, hero felt, domino materials and existing tea precision unchanged in the smallest sprint.
- Preserve a dark warm walnut body with readable grain, softer localized sheen and cream/brass separation. Keep metallic at zero for wood. Test roughness roughly 0.45–0.65 as an art starting range, not an official measured target.
- Later: contact, brass response and warm practical falloff with fixed exposure. Start from the existing single shadow key; do not add lights merely to hide flat materials.
- Choose/test Android shading and reflection support before a broad lighting pass. Introduce device profiles as a separate bounded task with a real phone performance baseline.

## 7. Camera and composition recommendations

Keep the gameplay cameras and board/seat scale in Sprint 2. Classic uses the existing V2 rig location `(-118, 0, 240)` cm, pitch -54.2°, FOV 68°. Immersive uses pivot `(-140, 0, 156)` cm, pitch -23°, FOV 86°. Those are rig-relative transforms, not necessarily map actor world coordinates.

Classic should preserve felt clearance and unobstructed turn/hand UI. Evaluate grain at this distance before investing in microdetail that only a close-up shows. Immersive should keep all opponent heads within the safe frame, separate the across face from its HUD label, and retain tile readability across the limited look range. Any later camera change requires genuine gameplay captures, dense boards, shuffle/deal, left/right look and 854×480 checks; this audit's constructed board is insufficient for a gameplay acceptance claim.

For the room, concentrate readable details behind and beside the immediate table, and avoid piling props into the rail/hand interaction zone. Add distant depth and practical lights sparingly. Check 16:9 and a real phone's wider aspect ratio/insets in a later viewport/device pass; 854×480 alone does not cover all Android layouts. Actual 854×480 seated evidence shows densely sampled, weakly separated far pips; this audit does not close phone readability, and approved domino visuals remain outside the proposed walnut sprint.

## 8. Prioritized implementation backlog

| Priority | Bounded task | Acceptance gate |
|---|---|---|
| P0 / next | Hero-only walnut material polish | Visible improvement at both native capture sizes; two existing sections and 1,296 triangles unchanged; protected hashes identical. |
| P0 / readiness | Android platform/renderer/profile baseline | Target phone identified; Android preview/cook and real device draw calls, frame times, memory and thermal sampling. No Android readiness claim until completed. |
| P1 | Table edge/contact and optional brass derivative | Wood-only derivative if necessary, felt/domino/board scale unchanged; no chair or hand intersection regressions. |
| P1 | Repeated decor submission reduction | Target-device baseline comparison, stable culling, identical composition; no merging gameplay actors. |
| P1 | Lighting/reflection response in selected mobile renderer | One shadow key budget, readable characters and ivory tiles, no global green/orange wash, acceptable sustained device timing. |
| P2 | Windows/architectural depth and rug variation | Small modular assets, opaque exterior option, fewer identical motifs; no whole-room rebuild. |
| P2 | Tea distance representation / brass realism | Existing precision fix preserved; overlap and LOD measured before replacing shaders. |
| P2 | Character facial/hair art polish | Separate character task with skeleton, clips, chair anchors and gameplay reactions preserved. |
| P2 | Cook-reference / texture residency review | Reference-aware measurements; no deletion of untracked or historical art sources. |

## 9. Smallest safe next sprint: hero walnut response

**Scope:** make the existing hero table's wood look like dark walnut at gameplay distance. No geometry export/reimport, café rebuilding, camera/lighting change or gameplay adjustment in the initial implementation.

### Exact future write allowlist

New assets (proposed names; not created by this audit):

- `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Content\Art\V2\PhaseB\HeroTable\M_B_HeroWalnut.uasset`
- `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Content\Art\V2\PhaseB\HeroTable\MI_B_HeroWalnut.uasset`
- Optional, only if existing color data is inadequate: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Content\Art\V2\PhaseB\HeroTable\T_B_HeroWalnutResponse.uasset` and `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\ArtSource\Textures\PhaseB\HeroTable\T_B_HeroWalnutResponse.png`.
- Scoped importer: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\ArtSource\Blender\Scripts\import_phase_b_hero_walnut.py` (Unreal Python, following the existing project's importer location convention; allowlist these new assets only).
- `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Source\Dominonline\DominoCafeEnvironmentV2.cpp`: narrowly bind the new instance to the hero table's verified wood slot, retaining the current instance as fallback. Keep felt binding and all constructor geometry, transforms, lights and event flow unchanged.
- `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\PHASE_B_CAFE_VISUAL_AUDIT.md` and `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\ROADMAP.md`: evidence/status only.

No map save is required if the constructor/runtime binding is authoritative. No header, board-scale or chair-transform change is expected.

### Acceptance criteria

1. Fixed-camera A/B Unreal renders show perceptible walnut grain and subtle roughness variation on the broad rail at 1280×720 **and** 854×480. No flat orange/plastic sheen; art review judges improvement from gameplay views as well as close-up.
2. Table bounds, transform, UVs, mesh bytes, triangles, two material slots, green felt bytes/appearance and domino pack are identical to the pre-sprint baseline. Shared room wood and tea remain identical.
3. Wood remains opaque and non-metallic. Prefer one texture sample; allow at most two only with a demonstrated art benefit. Optional new texture capped at 512, streaming enabled, no per-frame parameter updates or new full precision setting.
4. No extra mesh sections, components, lights, shadows or gameplay Tick work. Target-device measurements, when available, show no meaningful regression against the same capture/scene settings; desktop timing alone cannot close this gate.
5. Both main modes and ±30° look remain readable; no rail/tea/hand overlap regression. Shuffle/deal, normal local flow and existing multiplayer presentation are preserved by unchanged gameplay scope and relevant regressions.
6. If current UVs prevent useful grain without distortion, stop the material sprint at a reviewable result and propose a separately scoped wood-UV derivative. Do not expand silently into a mesh/room rebuild.

### Validation order for implementation

1. Capture Git status and hashes again; this audit's dirty baseline is not permission to overwrite another task's later edits.
2. Create only allowlisted assets/binding; review the task diff and effective material parameters.
3. Win64 Development build; relevant presentation/view tests plus the existing automation suite if required by the project validation policy.
4. Fresh native fixed-camera A/B captures: classic, immersive, left/right, wood close-up and 854×480. Inspect actual images; exported screenshots alone are not visual approval.
5. Forced LOD checks for untouched furniture/characters as a smoke check if binding or imports unexpectedly affect them; genuine shuffle/deal and gameplay transition checks.
6. Compiled Android material stats and mobile renderer preview when platform support is available. Then a real target phone for draw calls, CPU/GPU timing, overdraw, memory and thermal behavior. Report unavailable gates honestly; no APK is authorized by this audit.
7. Scoped and whole-tree `git diff --check`, protected hash verification, exact changed-file report; no commit unless separately requested.

### Rollback considerations

Record the exact pre-sprint bytes and source hunk before implementation. Roll back only the new hero binding and its task-owned new assets using those snapshots; preserve intervening unrelated changes. Keep the original table instance as fallback so material-loading failure leaves the validated presentation usable. Archive unused new derivatives rather than overwriting old sources. Never use broad `git reset`, `git clean`, map restore or wholesale checkout commands against this dirty workspace.

## 10. Files and systems that must remain untouched

- `Content/Art/V2/Domino/PackRev1/` and `ArtSource/Blender/Working/Domino/PackRev1/`, `ArtSource/Blender/Exports/Domino/PackRev1/`: approved Domino Pack Rev 1.
- Existing domino ivory/selected/groove materials, including already dirty `Content/Art/V2/Materials/Instances/MI_V2_DominoIvory.uasset` and `MI_V2_DominoSelected.uasset`.
- `Content/Art/V2/HeroTable/` felt shader/detail assets; `Content/Art/V2/Materials/Instances/MI_V2_TableFelt.uasset`; hero mesh and original Blender/FBX in Sprint 2.
- `Source/Dominonline/DominoTablePresentation.h`, board visualizer/layout, tile actors, hand/shuffle/deal presentation, rules/scoring, GameMode/GameState, replication/private hands, bots, timers, backend/account/lobby/tournament logic.
- `Source/Dominonline/DominoViewRig.cpp`, `DominoPlayerController.cpp`, character presentation/animation source and existing clips for the smallest sprint.
- Original Blender files and historical derivatives; broad existing generators/import scripts that can replace felt, dominoes or characters.
- The current map bytes, all pre-existing dirty/untracked work, `DEDICATED_SERVER_DEPLOYMENT.md`, configuration and historical Saved captures/reports unless a future task explicitly scopes them.
- Existing `M_Ref_AmberTea` full mobile precision setting and unrelated palette/HUD/end-of-hand work.

## Audit validation and evidence

The audit changes documentation only. Full build and gameplay-suite validation were not rerun for the documentation-only change; the existing compiled native scene fixture was run to inspect the current scene.

### Actual Unreal screenshot evidence

| View | Native file | Visual finding |
|---|---|---|
| Main gameplay camera | [01_MainGameplay_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/01_MainGameplay_1280.png>) | Green stays on the playing field; broad reddish walnut rails have weak grain response. |
| Immersive seating | [02_SeatedForward_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/02_SeatedForward_1280.png>) | Three main faces fit the frame, with four patrons behind; flat face/hair response remains visible. |
| Left / right seat looks | [03_LeftSeat_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/03_LeftSeat_1280.png>), [04_RightSeat_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/04_RightSeat_1280.png>) | Existing ±24° sampled look exposes chairs, floor and side framing. These are not exhaustive ±30° gameplay tests. |
| Hero table close-up | [05_HeroTableCloseup_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/05_HeroTableCloseup_1280.png>) | Useful bevels and apron already exist; uniform rail response is the immediate art target. |
| Sugar dish detail | [06_SugarDishCloseup_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/06_SugarDishCloseup_1280.png>) | Broad uniform brass highlights and plain cube sugar detail; a later prop polish target. |
| Café environment | [07_CafeEnvironment_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/07_CafeEnvironment_1280.png>) | Secondary furniture, patrons, cabinet, pendant lights and repeating framed rugs are present. |
| Mobile-oriented classic | [08_MainGameplay_854.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/08_MainGameplay_854.png>) | Desktop rendering at 854×480; far tile detail is small, although hand UI remains readable. |
| Mobile-oriented seating | [09_SeatedForward_854.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/09_SeatedForward_854.png>) | Character silhouettes remain distinct; far-side pips do not establish reliable phone readability. |
| Small table close-up | [10_HeroTableCloseup_854.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/10_HeroTableCloseup_854.png>) | Proposed wood polish must be perceptible at this size as well as the larger camera. |
| Desktop stats | [11_DesktopStats_854.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/11_DesktopStats_854.png>) | Single paused Windows frame; overlapping stat overlays limit readability. |
| Actual armudu close-up | [12_ArmuduTeaCloseup_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/12_ArmuduTeaCloseup_1280.png>) | Clear glass outline is present, but amber liquid reads dense brown with weak localized highlight/depth response. |
| Window detail | [13_WindowView_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/13_WindowView_1280.png>) | Dark opaque pane/frame and little architectural/exterior depth; this part of the room is underlit. |
| Readable desktop RHI stats | [14_DesktopStats_1280.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/Screens/14_DesktopStats_1280.png>) | Desktop RHI counters include all passes, UI and debug overlays. |

Camera positions, rotations, verified viewport sizes and runtime component metadata are in [RuntimeInventory.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/RuntimeInventory.json>). Production rig transforms were copied into the fixture's transient review camera to bypass a paused blend; the controller's full paused presentation tick was enabled only in this process so the camera cache actually updated. No camera/scene asset was saved.

The additional tea/window/stat pass has its own [SupplementaryRuntimeInventory.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/SupplementaryRuntimeInventory.json>). The first intended tea detail camera actually framed the sugar dish; that file and its manifest entry are correctly labelled as sugar above. The separately inspected image 12 is the tea evidence.

### Desktop stat observation

The 854×480 classic capture displays **259 Draws**, **384.1K Prims**, frame 40.27 ms, game 5.06 ms, draw 35.27 ms, RHIT 6.96 ms and GPU Time 40.52 ms. The separate 1280×720 capture displays **253 Draws**, **394.1K Prims**, frame 80.59 ms, game 3.78 ms, draw 75.99 ms, RHIT 3.85 ms and GPU Time 80.66 ms. Its RHI counter panel shows a rolling draw average/max/min of 240/253/192 and Texture 2D Memory 38.01 MB for that whole process; render-target/UAV/cube memory is separately counted.

These are on-screen observations from Win64 D3D11/SM5 offscreen editor processes with paused constructed boards, UI and debug overlays. They are not controlled average frame timings, an isolated café draw-call total, Android texture residency, an Android budget or a production FPS result. The discrepancy between enabled LOD0 metadata and submitted primitives is expected because culling, LODs and rendering passes count different things. The two launches have different dealt hands and conditions; their timings are not a resolution-scaling benchmark. Do not compare them directly with a phone's sustained performance.

### Validation result and preservation

- Primary native fixture: **1 passed / 0 failed / 0 test warnings**. Supplementary pass repeats the same fixture: **1 passed / 0 failed / 0 test warnings**; these are two runs of one test, not two distinct tests. [Primary report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/HarnessReport/index.json>), [supplementary report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/SupplementaryHarnessReport/index.json>).
- All 14 final native screenshots were inspected. These are visual findings and planning evidence, not approval that the existing café meets a production art or Android bar.
- Existing compiled project DLL was used; no fresh Win64 build or full gameplay-suite result is asserted. Experimental engine Python toolset plugins printed initialization/reflection errors in game mode; the final capture callbacks and native fixture completed successfully.
- Documentation-scoped whitespace validation passes, including the new untracked audit document. Whole-tree `git diff --check` retains the pre-existing `Config/DefaultEditor.ini:6` blank-line-at-EOF failure, intentionally untouched.
- Only `ROADMAP.md` changes among the initial 1,491 files. The new unignored file is this audit document. All other original file hashes are preserved, no original file is missing, and the four historical unsuffixed palette screenshots were restored byte-for-byte after the fixture temporarily wrote them. [PreservationVerification.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBCafeAudit/PreservationVerification.json>).
- HEAD remains `168463d`; nothing staged or committed. All project/art/source/config/gameplay assets remain at their pre-audit bytes. No visual overhaul was implemented.


---

## Phase B / Sprint 2 — Premium hero table walnut material (2026-10-11, Asia/Baku)

Status: **implemented and validated on desktop; Android performance and full close-up photorealism remain unproven**. The final wood has a dark, lower-saturation brown response and visible longitudinal grain from normal gameplay distance. Existing lighting, camera, geometry, felt/gold border and Domino Pack Rev 1 were preserved. No staging or commit.

### Implementation and exact task delta

| Change | File | Purpose |
|---|---|---|
| Created | [Content/Art/V2/PhaseB/HeroTable/M_B_HeroWalnut.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/PhaseB/HeroTable/M_B_HeroWalnut.uasset>) | Opaque Default Lit hero-only parent. |
| Created | [Content/Art/V2/PhaseB/HeroTable/MI_B_HeroWalnut.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/PhaseB/HeroTable/MI_B_HeroWalnut.uasset>) | Effective tint, tiling, grain and roughness controls. |
| Created | [ArtSource/Blender/Scripts/import_phase_b_hero_walnut.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_phase_b_hero_walnut.py>) | Scoped reproducible importer; saves only the two named assets. |
| Modified | [Source/Dominonline/DominoCafeEnvironmentV2.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoCafeEnvironmentV2.cpp>) | Named wood-slot binding with original material fallback. |
| Modified | [PHASE_B_CAFE_VISUAL_AUDIT.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/PHASE_B_CAFE_VISUAL_AUDIT.md>) | This implementation/evidence appendix and report status. |
| Modified | [ROADMAP.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ROADMAP.md>) | Sprint 2 outcome and remaining gate; earlier roadmap work retained. |

The fresh baseline is [Baseline.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/Baseline.json>): HEAD `168463d850264afa4f45360572ec71ec3c0f5d57`, 186 initial Git status entries and 1,492 existing versionable files. Initial source/document bytes and scoped diff are archived in this sprint's `Original/` and `InitialScopedDiff.patch`. The importer operates on `/Game/Art/V2/PhaseB/HeroTable/M_B_HeroWalnut` and `MI_B_HeroWalnut` only. No optional response texture was needed or created.

The narrow `ApplyPresentationAssets()` change resolves `M_V2_TableWood` by name, verified as slot 0 in the loaded mesh. It loads `MI_B_HeroWalnut` and uses the original `V2TableWoodMaterial` (`MI_V2_TableWood`) if loading fails. The felt assignment remains the original slot-1 line; the capture harness independently verifies `M_V2_TableFelt` is slot 1 and its binding is unchanged. Shared café/ chair walnut assets are read-only. Existing `/Game/Art/V2` always-cook configuration already covers the new assets; no configuration change was made.

### Material graph, texture and UV response

- Opaque, one-sided Default Lit; metallic 0, specular 0.25, default mobile float precision. No emissive, normal map, displacement, extra mesh section, component, light, shadow or presentation Tick work.
- **One texture sample**, 23 actual graph nodes. Existing `T_V2_GapWalnut` is reused at 512x512, sRGB, default compression, streaming enabled. Its bytes and settings remain unchanged. The sampled red channel is decoded to linear by the texture sampler and reused for color/roughness; remapping avoids amplifying the original orange color channels.
- Sample coordinates are `(UV0.V * 3, UV0.U * 12)`. A read-only Blender inspection found that major rail tops/sides, apron sides and leg sides have their longitudinal direction along UV V. This shader coordinate swap aligns the existing grain without editing UVs, mesh or transforms. Main rail cross-island extent is about 0.016772; tiling produces approximately 2.6 dominant bands across the rail. [UV evidence](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/HeroTableUVInspection.json>).
- `BaseColor = (0.060, 0.036, 0.022) * clamp(1 + 10 * (sample.R - 0.235), 0.65, 1.35)` in linear color.
- `Roughness = clamp(0.58 - 1.5 * (sample.R - 0.235), 0.45, 0.65)`. Source-texel math spans approximately **0.508-0.646**, before runtime mip filtering and compression. This adds restrained finish variation rather than broad polished reflections.
- Instance controls are `WalnutTint`, `GrainTiling`, `GrainCenter`, `GrainContrast`, `Roughness`, `RoughnessVariation`, `Specular`. Effective parameters are verified by reading them back. The importer deletes an expression snapshot when rerun to avoid UE5.8 bulk-deletion leaving disconnected nodes; final graph counts and compilation are asserted.

Actual graph/parameter/stat evidence: [MaterialImplementation.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/MaterialImplementation.json>); clean final import: [ImportCleanGraph.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/ImportCleanGraph.log>).

### Genuine before/after Unreal comparisons

All **20 final raw PNGs (10 pairs)** were inspected. Each pair comes from the same paused local Unreal scene and identical camera/viewport; only the wood material is switched between the original instance and new instance. The final native binding was asserted before the temporary A/B overrides. No map or production camera/light asset was saved. The existing native fixture supplies a constructed 18-tile board with isolated in-memory account services; it is scene evidence, not a legal completed match or multiplayer validation. Windows D3D11/SM5, Intel UHD Graphics 770, offscreen viewport; 854x480 is desktop rendering at a small resolution.

| View | Native resolution | Original wood | Final walnut |
|---|---|---|---|
| Classic gameplay | 1280x720 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/Classic_1280_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/Classic_1280_After.png>) |
| Immersive seated | 1280x720 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/Seated_1280_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/Seated_1280_After.png>) |
| Hero table close-up | 1280x720 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/TableCloseup_1280_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/TableCloseup_1280_After.png>) |
| Left look (-24 degrees) | 1280x720 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/LookLeft_1280_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/LookLeft_1280_After.png>) |
| Right look (+24 degrees) | 1280x720 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/LookRight_1280_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/LookRight_1280_After.png>) |
| Classic gameplay | 854x480 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/Classic_854_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/Classic_854_After.png>) |
| Immersive seated | 854x480 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/Seated_854_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/Seated_854_After.png>) |
| Hero table close-up | 854x480 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/TableCloseup_854_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/TableCloseup_854_After.png>) |
| Left look (-24 degrees) | 854x480 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/LookLeft_854_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/LookLeft_854_After.png>) |
| Right look (+24 degrees) | 854x480 | [Before](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/LookRight_854_Before.png>) | [After](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalScreens/LookRight_854_After.png>) |

Visual findings: both Classic and seated gameplay views show a perceptible reduction in red-orange flatness and readable lengthwise grain on the side rails at both sizes. Close-ups show dark brown rails/apron/legs with subdued highlights and useful bevel response. Left/right views retain the existing board, felt border and hand/tea arrangement. Green felt, gold ornament and cream tile separation remain readable. Independent review of Classic854, Seated854 and TableCloseup1280 reached the same improvement finding.

The initial iteration was too pale and its grain contrast was stronger; its evidence remains under `Screens/` and `InitialMaterialImplementation.json`. The final report and table above reference only `FinalScreens/`. Remaining art limits are fairly straight grain bands, little pore-scale relief and no distinct authored end-grain regions at small caps/corners. Shadows hide some leg detail. Existing UVs support the major visible grain direction; no severe distortion required stopping or rebuilding the mesh. These captures demonstrate convincing walnut material improvement, not proof that the whole table/café is fully photorealistic.

[RuntimeInventory.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/RuntimeInventory.json>) records all camera/material/scene data. [ComparisonVerification.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/ComparisonVerification.json>) verifies 20 dimensions, 10 matching-camera/felt pairs, and four Classic/seated scene pairs whose only metadata change is `BlenderHeroTable/M_V2_TableWood`; component counts, material-slot counts, triangles, transforms, lights and skeletal state match.

### Actual technical validation

| Check | Result and practical limit |
|---|---|
| Win64 Development Game | **PASS**, `Dominonline Win64 Development`, exit 0. [BuildGameFinal.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/BuildGameFinal.log>). First compile found the pointer/TObjectPtr fallback mismatch; corrected with `.Get()` before the passing build. |
| Win64 Development Editor | **PASS**, `DominonlineEditor Win64 Development`, exit 0. [BuildEditor.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/BuildEditor.log>). Both builds retain the external XGE license warning; compilation/linking succeeded. |
| Offline regression and presentation assertions | **111 PASS / 0 FAILED / 0 test warnings / 0 not-run**. All 17 CafeV2 tests, CafeGameplayV2, DominoViewMode, character presentation, gameplay/scoring/replication and offline backend suites included. Live/manual/interactive tests excluded. [Native report](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/RegressionReport/index.json>), [Exact results](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/RegressionResults.json>). |
| Rendered V2 native fixture | Final run **1 PASS / 0 FAILED / 0 test warnings**; [FinalHarnessReport](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalHarnessReport/index.json>). Initial run also passed this same single test; do not count these as distinct tests. All final captures completed, with no capture-script error. |
| Scoped whitespace | Source/roadmap plus untracked audit/importer checks PASS. Whole-tree `git diff --check` retains **only the pre-existing `Config/DefaultEditor.ini:6` blank-line-at-EOF failure**, intentionally untouched. [WhitespaceValidation.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/WhitespaceValidation.json>). |
| Protected bytes | **1,489 protected existing files match**; no original file missing, no unexpected new versionable file. Table mesh/source/FBX/UV bytes, map, felt/gold assets, pack, shared materials, cameras/lights/config/gameplay/animations and prior dirty work are preserved. [PreservationVerification.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/PreservationVerification.json>). |

The native regression engine requested exit status 0 and exported its completed passing report. The initial PowerShell `Start-Process -Wait` wrapper waited for a persistent shared Zen descendant after the editor exited; only that task-owned stalled wrapper was stopped. Its wrapper exit was -1 and the actual editor exit code was unavailable. The native test result remains 111/0/0; the future evidence runner now waits on the editor process only. [RegressionReportSummary.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/RegressionReportSummary.json>) documents this limitation. No shared Zen process was stopped.

The fixture's four fixed historical palette outputs were backed up before running and returned byte-for-byte afterward; all original historical screenshots match their baseline hashes. Final task evidence is separate. No protected project/art asset was restored or overwritten. `Saved/PhaseBHeroWalnut/` is Git-ignored: copy it separately for another machine.

### Desktop statistics and Android limitations

UE5.8 exposes `MaterialEditingLibrary.get_statistics()` (the earlier Sprint 1 attempt used the unavailable `get_material_stats` name). Actual D3D11/SM5 statistics: maximum pixel instructions **150 original / 157 new**, vertex **140 / 140**, pixel texture samples **1 / 1**, samplers **2 / 2**, UV scalars **2 / 2**. Engine vertex-factory statistics include 3 vertex texture samples in both; the authored graph has no vertex texture/displacement work. These compiled desktop statistics include engine costs and are not Android instruction counts, timing or performance validation.

Final exact M/MI assets were checked with scoped `CompileShadersTestBed`, globals/default materials excluded: actual **VULKAN_ES3_1_ANDROID and OPENGL_ES3_1_ANDROID**, ES3_1 / Default / Game, **4/4 shader jobs compiled without shader errors**; zero materials cooked. Both asset hashes were unchanged by the commandlet. The commandlet body returned **0**, but the process exited **1** due to two existing `GameFeatureData` Asset Manager startup configuration errors. The overall command is therefore not a clean pass. [Final Android shader result](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/AndroidFinalHeroWalnutShadersResult.json>), [exact command](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/AndroidFinalHeroWalnutShadersCommand.json>), [log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/AndroidFinalHeroWalnutShaders.log>).

Installed Android target modules/SDK were available for this scoped compile, updating the earlier historical SDK uncertainty. No configured Mali/Adreno offline compiler was found, so compiled Android instruction counts remain unavailable. No Android rendered screenshot, physical device, APK/AAB, deployment, sustained frame timing, memory/overdraw or thermal test was performed. Small Windows captures cannot certify phone performance or pip readability.

### Git status and recommended next sprint

HEAD remains `168463d`; nothing staged or committed. Final status has **189 entries**: the 186 existing entries plus the new source modification, importer and asset-directory entry. The exact six task files and SHA-256 values are in [ChangedFileInventory.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/ChangedFileInventory.json>); full retained workspace status is [FinalGitStatus.txt](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/PhaseBHeroWalnut/FinalGitStatus.txt>).

Recommended Sprint 3: select the Android renderer/device profile and validate this exact hero material on a representative physical Android device against its original fallback. Measure phone image quality/grain stability, frame timing, draw submissions, cooked texture residency and thermals before advancing separate café art tasks. End-grain/UV derivatives or pore response are later explicit art scope; no geometry, character, chair, room or lighting change was made here.
