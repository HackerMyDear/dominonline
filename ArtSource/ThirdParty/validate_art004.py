"""Read-only ART-004 map and asset binding check in the Unreal Editor."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
unreal.EditorLevelLibrary.load_level('/Game/Maps/CafeGameplay_V2')
actors = unreal.EditorLevelLibrary.get_all_level_actors()
data = {'actor_count': len(actors), 'environment': [], 'material_assets': {}, 'mesh_assets': {}}
for actor in actors:
    if 'DominoCafeEnvironmentV2' not in actor.get_class().get_name():
        continue
    data['environment'].append({'actor': actor.get_name(), 'components': []})
    for component in actor.get_components_by_class(unreal.StaticMeshComponent):
        name = component.get_name()
        if name.startswith('Premium') or name in ('Floor', 'BlenderHeroTable'):
            mesh = component.get_editor_property('static_mesh')
            data['environment'][-1]['components'].append({
                'name': name, 'mesh': mesh.get_path_name() if mesh else None,
                'materials': [component.get_material(i).get_path_name() if component.get_material(i) else None
                              for i in range(component.get_num_materials())],
                'visible': component.get_editor_property('visible')})
for name in ('Walnut', 'WallPanel', 'Parquet', 'ChairLegs', 'ChairPillow', 'SconceMetal', 'SconceBulb'):
    path = '/Game/Art/V2/Premium31/Materials/M_PM31_' + name
    asset = unreal.load_asset(path)
    data['material_assets'][name] = bool(asset)
for name in ('LoungeChair', 'WallSconce'):
    path = '/Game/Art/V2/Premium31/Meshes/SM_PM31_' + name
    mesh = unreal.load_asset(path)
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    data['mesh_assets'][name] = {'present': bool(mesh),
                                'lod_count': subsystem.get_lod_count(mesh) if mesh else 0}
assert all(data['material_assets'].values())
assert all(item['present'] and item['lod_count'] == 2 for item in data['mesh_assets'].values())
assert len(data['environment']) == 1
checks = data['environment'][0]['components']
assert len([item for item in checks if item['name'].startswith('PremiumRearBay') and item['name'].endswith('Panel')]) == 4
for item in checks:
    if item['name'].startswith('Premium'):
        assert item['materials'] and all('/Premium31/' in value or '/VisualGap/Materials/M_V2_GapBrass' in value
                                          for value in item['materials'] if value), item
        if item['name'].startswith(('PremiumLounge', 'PremiumSconce')):
            assert item['mesh'] and '/Premium31/Meshes/' in item['mesh'], item
assert next(item for item in checks if item['name'] == 'Floor')['materials'][0].endswith('M_PM31_Parquet.M_PM31_Parquet')
out = root / 'Saved/PremiumMenu31/asset_validation.json'
out.write_text(json.dumps(data, indent=2), encoding='utf-8')
unreal.log('ART004_ASSET_VALIDATION_READY')
unreal.SystemLibrary.quit_editor()
