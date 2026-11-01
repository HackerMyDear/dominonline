"""Read-only full-Editor FBX exports of rendered prop LODs for topology evidence."""
import unreal, json
from pathlib import Path

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved/Validation/HeavyVisualPass/RenderedPropLODs'
OUT.mkdir(parents=True, exist_ok=True)
rows = []
for path, exporter in (
    ('/Game/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms', unreal.SkeletalMeshExporterFBX),
    ('/Game/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea', unreal.StaticMeshExporterFBX),
    ('/Game/Art/V2/Furniture/SM_V2_CafeChair_A', unreal.StaticMeshExporterFBX),
):
    asset = unreal.load_asset(path)
    if not asset:
        raise RuntimeError('Missing rendered prop for audit: ' + path)
    options = unreal.FbxExportOption()
    options.set_editor_property('level_of_detail', True)
    options.set_editor_property('export_source_mesh', False)
    options.set_editor_property('vertex_color', True)
    options.set_editor_property('collision', False)
    options.set_editor_property('bake_material_inputs', unreal.FbxMaterialBakeMode.DISABLED)
    task = unreal.AssetExportTask()
    task.object = asset
    task.filename = str(OUT / (asset.get_name() + '.fbx'))
    task.exporter = exporter()
    task.options = options
    task.automated = True
    task.prompt = False
    task.replace_identical = True
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError('Rendered prop export failed: ' + path)
    rows.append({'asset': path, 'export': task.filename, 'source_mesh_export': False, 'all_lods': True})
(OUT / 'exported_props.json').write_text(json.dumps(rows, indent=2))
unreal.log('HEAVY_PROPS_RENDER_LOD_EXPORT_PASS ' + json.dumps(rows))
