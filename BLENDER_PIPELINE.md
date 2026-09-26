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
