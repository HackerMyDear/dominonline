"""Reimport bounded current-source character derivatives, retain current parents."""
from pathlib import Path
import unreal, json, hashlib, tempfile

ROOT = Path(unreal.Paths.project_dir())
SOURCE = ROOT/'ArtSource/Blender/Exports/Characters/CharacterFixOnly'
OUT = Path(tempfile.gettempdir())/'Dominonline_CharacterFixOnly_20261006'
CHAR = '/Game/Art/V2/Characters/MainOpponents'
TEX = '/Game/Art/V2/FinalP0Closure2/Characters/Textures'
tools = unreal.AssetToolsHelpers.get_asset_tools()
skeletal = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)

def protected():
    result = {}
    for folder in (ROOT/'Source', ROOT/'Config', ROOT/'Content'):
        for path in folder.rglob('*'):
            if not path.is_file(): continue
            rel = path.relative_to(ROOT).as_posix()
            allowed = rel.startswith('Content/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_') and path.stem.split('_')[-1] in ('Young','Mature','Elder')
            allowed |= rel.startswith('Content/Art/V2/FinalP0Closure2/Characters/Textures/T_P0_') and path.stem.endswith(('_Skin','_Normal'))
            if not allowed: result[rel] = hashlib.sha256(path.read_bytes()).hexdigest()
    return result

def main():
    before = protected(); report = {'variants': [], 'textures': [], 'materials_changed': False}
    skeleton = unreal.load_asset(CHAR+'/Skeletons/SKEL_V2_CartoonGameMan')
    manifest = json.loads((SOURCE/'character_fix_manifest.json').read_text())
    assert manifest['blender'].startswith('5.2.1') and not manifest['animations_changed']
    for png in sorted(SOURCE.glob('T_P0_*.png')):
        path = TEX+'/'+png.stem; texture = unreal.load_asset(path)
        assert texture, path
        settings = {key: texture.get_editor_property(key) for key in (
            'max_texture_size','srgb','never_stream','compression_settings','lod_group')}
        task = unreal.AssetImportTask(); task.filename = str(png)
        task.destination_path = TEX; task.destination_name = png.stem
        task.automated = True; task.replace_existing = True; task.save = True
        tools.import_asset_tasks([task]); texture = unreal.load_asset(path)
        for key,value in settings.items(): texture.set_editor_property(key,value)
        unreal.EditorAssetLibrary.save_loaded_asset(texture)
        report['textures'].append(path)
    for kind in ('Young','Mature','Elder'):
        path = CHAR+'/Meshes/SK_V2_Seated_'+kind
        mesh = unreal.load_asset(path); assert mesh and mesh.get_editor_property('skeleton') == skeleton
        original_slots = list(mesh.get_editor_property('materials'))
        names = [str(s.get_editor_property('material_slot_name')) for s in original_slots]
        mapping = {str(s.get_editor_property('material_slot_name')): s.get_editor_property('material_interface') for s in original_slots}
        old_bounds = mesh.get_bounds()
        options = unreal.FbxImportUI(); options.automated_import_should_detect_type = False
        options.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
        options.import_as_skeletal = True; options.import_mesh = True
        options.import_materials = False; options.import_textures = False; options.import_animations = False
        options.create_physics_asset = False; options.skeleton = skeleton
        data = options.skeletal_mesh_import_data
        data.set_editor_property('import_uniform_scale', 1.0)
        data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
        data.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
        task = unreal.AssetImportTask(); task.filename = str(SOURCE/f'SK_V2_Seated_{kind}.fbx')
        task.destination_path = CHAR+'/Meshes'; task.destination_name = 'SK_V2_Seated_'+kind
        task.automated = True; task.replace_existing = True; task.save = True; task.options = options
        tools.import_asset_tasks([task]); mesh = unreal.load_asset(path)
        assert mesh.get_editor_property('skeleton') == skeleton
        mesh.set_editor_property('lod_settings', None)
        if skeletal.get_lod_count(mesh) < 2:
            assert skeletal.regenerate_lod(mesh, 2, True, True)
        assert skeletal.import_lod(mesh, 1, str(SOURCE/f'SK_V2_Seated_{kind}_LOD1.fbx')) == 1
        assert skeletal.get_lod_count(mesh) == 2
        slots = list(mesh.get_editor_property('materials'))
        assert len(slots) == 5 and [str(s.get_editor_property('material_slot_name')) for s in slots] == names
        for slot in slots: slot.set_editor_property('material_interface', mapping[str(slot.get_editor_property('material_slot_name'))])
        mesh.set_editor_property('materials', slots)
        bounds = mesh.get_bounds()
        for a,b in zip((old_bounds.box_extent.x,old_bounds.box_extent.y,old_bounds.box_extent.z),
                       (bounds.box_extent.x,bounds.box_extent.y,bounds.box_extent.z)):
            assert abs(a-b) < 2.0, (kind,'scale/orientation/bounds regression',a,b)
        assert all(s.get_editor_property('material_interface').get_editor_property('blend_mode') == unreal.BlendMode.BLEND_OPAQUE for s in slots)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)
        rows = [v for v in manifest['variants'] if v['identity'] == kind]
        report['variants'].append({'identity': kind, 'mesh': path, 'skeleton': skeleton.get_path_name(),
            'lod_count': 2, 'lod_vertices': [skeletal.get_num_verts(mesh,i) for i in range(2)],
            'triangles': [r['triangles'] for r in rows], 'slots': names,
            'materials': [mapping[n].get_path_name() for n in names],
            'normals': 'FBX normals and tangents', 'uniform_scale': 1.0,
            'bounds_extent_cm': [bounds.box_extent.x,bounds.box_extent.y,bounds.box_extent.z]})
    assert before == protected(), 'Protected source/map/material/rig/animation/package changed'
    report['protected_packages_unchanged'] = True
    (OUT/'import_result.json').write_text(json.dumps(report,indent=2)+'\n')
    unreal.log('CHARACTER_FIX_IMPORT_PASS '+json.dumps(report))

if __name__ == '__main__': main()
