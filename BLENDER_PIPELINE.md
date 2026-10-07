# Blender → Unreal V2 static-mesh pipeline

Blender: **5.2.1 LTS**, `C:\Program Files\Blender Foundation\Blender 5.2\blender.exe`. Unreal: **5.8.3**. Run commands from the project root. Scripts are the source of truth; artists do not need to model these blockouts by hand.

## Layout and commands

- `ArtSource/Blender/Scripts/`: Blender generators, common exporter, Unreal import and review scripts.
- `ArtSource/Blender/Working/{Validation,Domino,Furniture}/`: editable `.blend` sources.
- `ArtSource/Blender/Exports/{Validation,Domino,Furniture}/`: `.fbx` files and JSON dimension manifests.
- `/Game/Art/V2/{Validation,Domino,Furniture,Materials}/`: imported Unreal assets. Reserve `/Game/Art/V2/Props/` and `/Game/Art/V2/Characters/` for later stages.

```powershell
$blender = 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe'
foreach ($script in @('create_scale_cube.py','create_domino_tile.py','create_cafe_chair.py','create_hero_table.py')) {
  & $blender --background --factory-startup --python-exit-code 1 --python (Join-Path 'ArtSource\Blender\Scripts' $script)
  if ($LASTEXITCODE -ne 0) { throw "Blender failed: $script" }
}

$project = (Resolve-Path 'Dominonline.uproject').Path
$importScript = (Resolve-Path 'ArtSource/Blender/Scripts/import_unreal_assets.py').Path
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $project '-EnablePlugins=PythonScriptPlugin' "-ExecutePythonScript=$importScript" -unattended -nosplash -nosound -NullRHI -stdout
```

Unreal's command-line Python runner may exit with code 0 even if the script logs an exception. Confirm `V2_IMPORT_PASS` for **all four** meshes and no `LogPython: Error` in `Saved/Logs/Dominonline.log`. The Python plugin is enabled only for this command; `Dominonline.uproject` is unchanged.

## Geometry, naming, and export

Scene units are Metric with `scale_length=1`: **1 Blender unit = 1 m = 100 Unreal cm**. Dimensions and pivot are checked in Blender and again from Unreal bounds. The calibration cube imports at 100 × 100 × 100 cm with Unreal import scale 1.0.

Use `SM_V2_*` for static meshes, `M_V2_*` for materials, `MI_V2_*` for future instances, and `T_V2_*` for future textures. No Blender default names appear in exports. Furniture and chairs use floor-center pivots; domino tiles use a centered pivot; future props use base-center and characters use feet/root-ground. Mesh objects export at location zero with applied scale and rotation.

FBX is the single static-mesh format. The shared exporter selects only the finished mesh, uses `global_scale=1`, `apply_unit_scale=True`, `FBX_SCALE_UNITS`, forward `-Y`, up `Z`, triangulated export, face smoothing with authored weighted normals, animation off, and embedded media off. Material slots are retained. The saved `.blend` remains editable; triangulation occurs in FBX output.

Each mesh has a non-overlapping smart-unwrapped material UV (`UV0`). The Unreal import requests lightmap UV generation for furniture. The current Unreal mesh query exposes one source UV channel after import, so a distinct UV1 lightmap channel has **not** been verified; validate and configure it when static lighting is introduced. The Stage 2 materials are simple color previews and will be developed in Stage 3.

## Collision and LOD

The import script gives the chair, hero table, and calibration cube one simple box collision shape each. The small domino tile has no collision for now; add a simple box only if later gameplay requires physical interaction. Small decorative props may have no collision. Avoid complex-as-simple collision on Android assets.

Stage 2 assets contain LOD0 only. Add a deliberate LOD1 for the hero table and chairs after their silhouette is finalized. Small props may stay single mesh or use automatic LODs. Characters need a separate skeletal-mesh LOD policy in a later stage.

## Validated Stage 2 assets

| Asset | Blender size | Unreal size | Pivot | Slots | Collision |
| --- | --- | --- | --- | --- | --- |
| `SM_V2_DominoTile` | 50 × 25 × 9 mm | 5 × 2.5 × 0.9 cm | centered | Groove, Ivory | none |
| `SM_V2_CafeChair_A` | 44 × 43 × 80.5 cm | 44 × 43 × 80.5 cm | floor center | Wood, Cushion | box |
| `SM_V2_DominoTable_Hero` | 112 × 112 × 76 cm | 112 × 112 × 76 cm | floor center | Wood, Felt | box |

The isolated `/Game/Art/V2/Validation/L_V2_AssetReview` map displays the three meshes with a 170 cm height reference. `create_asset_review_level.py` rebuilds that area without changing `CafeGameplay_V2`. `capture_asset_review.py` writes two rendered screenshots to ignored `Saved/Screenshots/WindowsEditor/` (requires command-line `PythonScriptPlugin,PythonAutomationTest` and a real RHI). The first is a table/chair scale view; the second is a tile close-up.

For reproducibility, the domino FBX was deleted and regenerated. Path, mesh name, dimensions, pivot, slots, UV manifest, and Unreal bounds stayed the same. The binary FBX hash changed because exporter metadata is not byte-stable; the geometry contract is deterministic.

# 2026-10-02 final product presentation derivatives

The current pass is **NOT READY** against the supplied visual references. Its source is reproducible and preserves the original Fab/Stage5 files and the existing 101-bone animation skeleton.

New source generators in `ArtSource/Blender/Scripts/`:

- `create_final_cafe_props.py`: original opaque armudu tea service, 864 imported triangles, three slots.
- `create_final_menu_chain.py`: original merged ten-tile front-end decoration, 3,076 imported triangles, two slots; never authoritative gameplay state.
- `create_final_character_detail.py`: seated derivative, separate UV1 skin atlas, original UV0 hair/eye charts; removes 520 opaque eyelash-card faces; 50,279 triangles before LOD1.
- `create_final_felt_texture.py` and `create_final_carpet.py`: original packed felt ornament/weave and woven geometric carpet.
- `import_final_product_assets.py` and `import_final_cafe_identity.py`: Unreal imports, material graphs, caps, skeletal/static LODs and font-face asset.

Run mesh generators with Blender 5.2 in background mode and the texture/font generator with Python plus Pillow/fontTools. Run import scripts in a fully initialized Unreal Editor with Python enabled; the import path requires Slate and is unsuitable for the Python commandlet. The material helper updates existing expression graphs rather than deleting Python-rooted expressions, which can assert in UE 5.8. Two successive full imports completed after this correction.

Character colors bind to named `M_Stage5_*` slots because an FBX reimport can reorder numeric slot indices. The base LOD explicitly keeps 100% of the derivative; LOD1 targets 40% of its triangles/vertices. Static LOD1 targets: chairs 55%, background patron 45%, background furniture 55%. The public rack material explicitly supports instanced static meshes.

Final native V2 pips retain their existing positions and dimensions while using the engine's 512-triangle flat cylinder instead of its 960-triangle sphere (46.7% less geometry per pip). V1 keeps its original sphere representation. The asset-contract automation reads rendered skeletal LOD geometry: 50,279/20,110 triangles and 32,326/14,880 vertices, five sections per LOD.

Cormorant Garamond Bold is included under SIL OFL 1.1 with license and upstream provenance in `ArtSource/Fonts/CormorantGaramond/`. `FF_V2_Brand` uses inline font data. Cook configuration includes `/Game/UI/V2` and `/Game/Art/V2` for assets loaded through C++ paths.

See `FINAL_PRODUCT_PASS.md`, `FINAL_PRODUCT_FILES.json`, and `Saved/Validation/FinalProductPass/` for final validation and inventories. Desktop budgets are preparation, not verified Android budgets.

### 2026-10-05 VisualGapClosure derivatives

`create_visual_gap_characters.py` produces three derivatives and three idles under `Exports/Characters/VisualGapClosure` and separate working blends. It preserves the original 101-bone rest rig and named five-slot contract, covers underarm seams, adjusts the lower-leg grounding, authors distinct hair/head treatments and exports smooth custom normals. `create_visual_gap_character_textures.py` creates three 1024px skin atlases and one normal atlas from existing approved sources without changing them.

`import_visual_gap_characters.py` uses imported normals/tangents, vertex colours and two skeletal LODs (LOD1 ratio .42, screen size .45). Material texture samplers must match sRGB/linear/normal texture types; the existing felt weave requires LINEAR_COLOR. Skin normal strength is .25. Current Unreal rendered triangles are Elder 33,265/13,971, Mature 32,929/13,829 and Young 33,337/14,000; generator triangle counts and imported vertex counts are different metrics.

`create_visual_gap_dressing.py`, `create_visual_gap_surfaces.py` and `create_visual_gap_backgrounds.py` author the new cafe props, restrained 512px surfaces and two seated male background derivatives. Their `import_visual_gap_*` counterparts update reusable material graphs in a full Editor, preserve original libraries and generate background LOD1 at .5. `ArtSource/UI/V2/import_portraits.py` imports original 256px portraits rendered from the runtime opponents. `ArtSource/Audio/V2` contains deterministic original 24kHz mono feedback sources, generation/import scripts and provenance.

Runtime identity follows relative opponent role; the manifest's Seat 1/2/3 mapping assumes the default local human Seat 0. These are still stylized derivatives, with a documented realism gap. See `VISUAL_GAP_CLOSURE.md`, `VISUAL_GAP_FILES.json` and the screenshot self-critique for validation limits. No physical Android budget is claimed.

## 2026-10-06 Final Max Visual derivatives

This pass remains **NOT READY FOR CHECKPOINT** against the commercial visual target. Native background animation, hand/tile alignment, glass silhouette and pip contrast improve; close-up faces/hair and the opaque tea insert still require art work. Read `FINAL_MAX_VISUAL_PASS.md` for the 37-point review and `FINAL_MAX_VISUAL_FILES.json` for exact file lists.

Reproduce from the complete project root, using Blender 5.2.1:

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --python ArtSource\Blender\Scripts\create_final_max_characters.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --python ArtSource\Blender\Scripts\create_final_max_background_patrons.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --python ArtSource\Blender\Scripts\create_final_max_tea.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --python ArtSource\Blender\Scripts\create_final_max_readability.py
```

Run the four corresponding `import_final_max_*.py` scripts in one fully initialized Unreal Editor Python session, with game/automation processes closed so loaded packages can be saved. Preserve the character import contract: five named opaque slots, imported normals, 101 unchanged rest bones, existing skeleton and deliberate LOD1. Character sources are isolated under `ArtSource/Blender/{Working,Exports}/Characters/FinalMax`; patron/tea/pip derivatives are under `ArtSource/Blender/{Working,Exports}/FinalMaxVisual`.

The five main clips preserve .42 s tile release, .65 s landing/reveal, .9 s play and 2.2 s shuffle timing. Their weighted arm surfaces were checked on every authored frame against the 76 cm hero rail. The tiny background rig uses 16 bones, up to four normalized influences, a shared skeleton and five calm clips. Three mesh identities supply four seated patrons; a rust shirt distinguishes the reused Mature body. No Groom, cloth simulation, patron physics or root oscillation is added.

Background activity is native presentation only: one local 4 Hz scheduler, independent phase/rate/pause/activity choices, 20/8/3 Hz pose cadence and offscreen/distant pause. Geometry budgets and compatibility are checked by the added `Dominonline.CafeV2.LivingPatrons` test. The armudu mesh uses closed 1 mm walls, a rolled rim and a 3 mm bottom; LOD0/1 are 3,920/2,352 triangles with one translucent glass section, one opaque amber section and one brass section. No refraction or scene-texture sampling is used. The opaque liquid remains an acknowledged visual limitation.

The pip disc is 24-sided/92 triangles, shared by the existing pip components. Most values use .75 cm marks; dense sixes use .50 cm marks to retain .28 cm row separation. Values, centers, board layout and tile dimensions are unchanged. Material contrast reduces specular wash; representative phone-view screenshots remain necessary because geometry budget/automation cannot certify far-pip readability.

Validation tooling and fresh native captures live in `Saved/Validation/FinalMaxVisual/`. Run `DominonlineEditor Win64 Development`, the full `Automation RunTests Dominonline` suite, a separate rendered `/Game/Maps/GAME` regression and genuine VS COMPUTER input. Review all 16 required screenshots. D3D11 desktop evidence is not Android performance certification. Original Fab/Polyphoria assets, earlier sources, historical Saved evidence and the Git index are preserved; this task does not stage or commit.

## Final P0 closure derivatives (2026-10-06)

This pass derives only the three main opponents, armudu glass/liquid and pip disc. The previous FinalMax assets and original Fab/Polyphoria sources remain intact. The rendered verdict is **NOT READY FOR CHECKPOINT**; see `FINAL_P0_VISUAL_CLOSURE.md` and its exact file manifest.

Reproduce from `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline` with Blender 5.2.1:

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --python ArtSource\Blender\Scripts\create_final_p0_characters.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --python ArtSource\Blender\Scripts\create_final_p0_tea.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --python ArtSource\Blender\Scripts\create_final_p0_readability.py
```

Run corresponding `import_final_p0_*.py` scripts in a fully initialized UE5.8 Editor with game/test processes closed. Keep the 101 rest bones, original body weights, stable eye geometry/UVs, five opaque slots and existing skeleton/animation packages. Character output is under `ArtSource/Blender/{Working,Exports}/Characters/FinalP0Closure`; tea/pip output is under `ArtSource/Blender/{Working,Exports}/FinalP0Closure`. Six PNG sources use main-only material parents, so background skin/hair parents are untouched.

LOD1 simplifies body/clothes at .42 and eyes at .62, retains fitted accessory surfaces and refits them to the simplified skull with .14 cm minimum vertex clearance. Before importing authored LOD1, the importer clears `lod_settings` only on the three target meshes: shared automatic settings otherwise silently replace the imported accessory geometry. The shared LOD settings package is untouched. Verified native LOD0/LOD1 triangles: Young 34,421/15,685; Mature 33,809/15,073; Elder 34,821/16,085, each with five opaque sections. Forced LOD1 portraits show no obvious skin-through-hair/cap holes; hard edge and cap silhouette limitations remain.

Armudu geometry uses closed 1 mm walls, a 3 mm base, .25 mm continuous liquid-wall gap, .55 mm bottom gap and .6 mm meniscus rise. Native sections render Brass → Tea → Glass at both LODs; triangle counts are 4,080/2,448 (+160/+96). Glass and tea use one-sided forward translucency with bounded authored ambient/analytic reflection compensation for this underlit room. No scene texture reads, refraction, two-sided mode, extra lights or high-quality screen reflections are introduced. One formerly opaque tea section is now translucent, increasing overlap/ALU cost; this is not a measured Android performance claim.

The pip disc remains 24-sided/92 triangles. Dense sixes use .58×.70 cm marks, .86 cm row pitch and ±1.29 cm half centers; other values retain their prior .75 cm marks/positions. Near-black unlit ink and matte ivory improve contrast without texture sharpening or global AA changes. No tile size, logical value, chain layout or shipped camera changes are made. Oblique far rows still need further visual work.

Validation and reproduction diagnostics live under `Saved/Validation/FinalP0Closure/`. Inspect all 19 primary native captures plus forced LOD1 and explicit component Shuffle previews; near/mid views are diagnostic cameras, while far/long-board views retain shipped compositions. Run the Win64 build, full 69-test suite, separate rendered V1 and ordinary multi-hand input. Historical Saved files are restored from a pre-engine SHA-verified backup after all engine processes close. No stage/commit/clean/original deletion is part of this workflow.

---

### V2 — FINAL P0 CLOSURE FOLLOW-UP (2026-10-06)

Closure2 derivatives use `create_final_p0_closure2_characters.py`, `final_p0_closure2_faces.py`, `final_p0_closure2_hair.py` and `import_final_p0_closure2_characters.py`. Output: `ArtSource/Blender/{Working,Exports}/Characters/FinalP0Closure2`. Preserve 101 rest bones, exact body weights, UVs, eyes, five opaque slots and original sources. Native LOD0/LOD1 triangles: Young 34,497/15,761; Mature 32,865/14,129; Elder 33,877/15,141. Young uses continuous opaque swept geometry and tangent fibres in unused channels of the existing 256-pixel packed sample. Mature/Elder use skull paint with short opaque wisps. The cap has a 3.5 cm peak, closed hem and nondegenerate upper ring. Lit/unlit neck diagnosis led to bounded surface relaxation and neutral tangent normals selected by the cleaned neck alpha. Source normal maps are 1024 pixels and capped to 512 in Unreal. Tea material refinement uses `import_final_p0_closure2_tea.py`; mesh and brass remain unchanged. Adaptive six shader/import: `final_p0_adaptive_six.hlsl` and `import_final_p0_adaptive_six.py`. CPD 0/1/2 drives WPO only on sixes, with continuous 2.0–2.4 pixel / .64–.72 axis-ratio transitions, a 3.4 cm displacement bound and previous-frame support. Endpoint area is unchanged; transition area can halve. Velocity submission cost is UNMEASURED. No new authored texture sample, tick, component, material slot or camera change. Native evidence and archived attempts are under `Saved/Validation/FinalP0Closure2/`. Android profiling is blocked by missing UE Android platform files and no connected ADB device. The 43-item report records the remaining visual limitations.
