"""Import only ART-004 Poly Haven assets into /Game/Art/V2/Premium31.

Run with UnrealEditor.exe -EnablePlugins=PythonScriptPlugin -ExecutePythonScript=...
Source downloads and checksums are recorded by download_art004.py.
"""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
SRC = ROOT / 'ArtSource/ThirdParty/PolyHaven'
DEST = '/Game/Art/V2/Premium31'
OUT = ROOT / 'Saved/PremiumMenu31'
OUT.mkdir(parents=True, exist_ok=True)
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
API = unreal.MaterialEditingLibrary
RESULT = {'textures': {}, 'materials': {}, 'meshes': {}, 'errors': []}


def import_file(filename, folder, name, options=None):
    task = unreal.AssetImportTask()
    task.filename = str(filename)
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    if options:
        task.options = options
    TOOLS.import_asset_tasks([task])
    asset = unreal.load_asset(folder + '/' + name)
    assert asset, (filename, name)
    return asset


def texture(asset_id, part, filename, name):
    tex = import_file(SRC / asset_id / filename, DEST + '/Textures', name)
    assert isinstance(tex, unreal.Texture2D), name
    tex.set_editor_property('max_texture_size', 1024)
    tex.set_editor_property('never_stream', False)
    if part == 'normal':
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
    elif part == 'rough':
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
    else:
        tex.set_editor_property('srgb', True)
    assert unreal.EditorAssetLibrary.save_loaded_asset(tex)
    RESULT['textures'][name] = {'path': tex.get_path_name(), 'source': str(filename),
                                'max_size': 1024, 'part': part}
    return tex


def clear_material(material):
    for prop in (unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_NORMAL,
                 unreal.MaterialProperty.MP_ROUGHNESS, unreal.MaterialProperty.MP_METALLIC,
                 unreal.MaterialProperty.MP_SPECULAR, unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        API.disconnect_material_property(material, prop)
    for node in list(API.get_material_expressions(material)):
        API.delete_material_expression(material, node)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    material.set_editor_property('two_sided', False)


def node(material, kind, x, y, **props):
    result = API.create_material_expression(material, kind, x, y)
    for key, value in props.items():
        result.set_editor_property(key, value)
    return result


def build_material(name, maps, tint=(1, 1, 1), tile=1., metal=0., rough_fallback=.65,
                   emissive=0.):
    material = unreal.load_asset(DEST + '/Materials/' + name)
    if not material:
        material = TOOLS.create_asset(name, DEST + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
    assert isinstance(material, unreal.Material)
    clear_material(material)
    uv = node(material, unreal.MaterialExpressionTextureCoordinate, -650, -50,
              u_tiling=tile, v_tiling=tile)
    color = node(material, unreal.MaterialExpressionTextureSample, -450, -150,
                 texture=maps['color'])
    assert API.connect_material_expressions(uv, '', color, '')
    tint_node = node(material, unreal.MaterialExpressionVectorParameter, -400, 20,
                     parameter_name='ColorTint', default_value=unreal.LinearColor(*tint, 1))
    tinted = node(material, unreal.MaterialExpressionMultiply, -180, -100)
    assert API.connect_material_expressions(color, 'RGB', tinted, 'A')
    assert API.connect_material_expressions(tint_node, 'RGB', tinted, 'B')
    assert API.connect_material_property(tinted, '', unreal.MaterialProperty.MP_BASE_COLOR)
    if 'normal' in maps:
        normal = node(material, unreal.MaterialExpressionTextureSample, -450, 270,
                      texture=maps['normal'], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        assert API.connect_material_expressions(uv, '', normal, '')
        assert API.connect_material_property(normal, 'RGB', unreal.MaterialProperty.MP_NORMAL)
    if 'rough' in maps:
        rough = node(material, unreal.MaterialExpressionTextureSample, -450, 520,
                     texture=maps['rough'])
        assert API.connect_material_expressions(uv, '', rough, '')
        assert API.connect_material_property(rough, 'R', unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        rough = node(material, unreal.MaterialExpressionConstant, -200, 520, r=rough_fallback)
        assert API.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    metallic = node(material, unreal.MaterialExpressionConstant, -180, 670, r=metal)
    assert API.connect_material_property(metallic, '', unreal.MaterialProperty.MP_METALLIC)
    spec = node(material, unreal.MaterialExpressionConstant, 0, 670, r=.25)
    assert API.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)
    if emissive:
        glow = node(material, unreal.MaterialExpressionMultiply, 30, 130, const_b=emissive)
        assert API.connect_material_expressions(tinted, '', glow, 'A')
        assert API.connect_material_property(glow, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    errors = API.recompile_material(material)
    assert not errors, (name, errors)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    RESULT['materials'][name] = {'path': material.get_path_name(), 'textures': [
        t.get_path_name() for t in maps.values()], 'tile': tile, 'metallic': metal}
    return material


def import_mesh(asset_id, filename, name, slot_materials):
    ui = unreal.FbxImportUI()
    ui.import_as_skeletal = False
    ui.import_materials = False
    ui.import_textures = False
    ui.static_mesh_import_data = unreal.FbxStaticMeshImportData()
    ui.static_mesh_import_data.combine_meshes = True
    ui.static_mesh_import_data.auto_generate_collision = False
    mesh = import_file(SRC / asset_id / filename, DEST + '/Meshes', name, ui)
    assert isinstance(mesh, unreal.StaticMesh)
    slots = [str(s.material_slot_name) for s in mesh.get_editor_property('static_materials')]
    for index, slot in enumerate(slots):
        low = slot.lower()
        match = next((material for key, material in slot_materials.items() if key in low), None)
        if match is None and len(slot_materials) == 1:
            match = next(iter(slot_materials.values()))
        assert match, (name, slot, slots)
        mesh.set_material(index, match)
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if subsystem:
        subsystem.remove_collisions(mesh)
        reduction = unreal.StaticMeshReductionOptions()
        reduction.auto_compute_lod_screen_size = False
        reduction.reduction_settings = [
            unreal.StaticMeshReductionSettings(percent_triangles=1.0, screen_size=1.0),
            unreal.StaticMeshReductionSettings(percent_triangles=.5, screen_size=.25),
        ]
        assert subsystem.set_lods(mesh, reduction) == 2, name
        assert subsystem.get_lod_count(mesh) == 2, name
    assert unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    bounds = mesh.get_bounds()
    RESULT['meshes'][name] = {'path': mesh.get_path_name(), 'slots': slots, 'lod_count': 2,
                              'extent': str(bounds.box_extent), 'origin': str(bounds.origin)}
    return mesh


def main():
    assert (SRC / 'provenance.json').is_file(), 'Run download_art004.py first'
    mapping = {
        'Walnut': ('walnut_veneer', 'walnut_veneer'),
        'WallPanel': ('wooden_panels', 'wooden_panels'),
        'Parquet': ('rectangular_parquet', 'rectangular_parquet'),
    }
    for label, (asset, stem) in mapping.items():
        maps = {
            'color': texture(asset, 'color', f'{stem}_diff_1k.png', f'T_PM31_{label}_Color'),
            'normal': texture(asset, 'normal', f'{stem}_nor_dx_1k.png', f'T_PM31_{label}_Normal'),
            'rough': texture(asset, 'rough', f'{stem}_rough_1k.jpg', f'T_PM31_{label}_Rough'),
        }
        tints = {'Walnut': (.115, .075, .045), 'WallPanel': (.72, .66, .57),
                 'Parquet': (.39, .31, .24)}
        build_material('M_PM31_' + label, maps, tint=tints[label],
                       tile=4. if label == 'Parquet' else 1.)
    chair = 'modern_arm_chair_01'
    chair_materials = {}
    for part, tint in [('Legs', (.20, .12, .075)), ('Pillow', (.23, .15, .10))]:
        stem = part.lower()
        maps = {kind: texture(chair, kind, f'{chair}_{stem}_{suffix}_1k.png', f'T_PM31_Chair{part}_{kind.title()}')
                for kind, suffix in [('color', 'diff'), ('normal', 'nor_dx'), ('rough', 'rough')]}
        chair_materials[stem] = build_material('M_PM31_Chair' + part, maps, tint=tint)
    import_mesh(chair, f'{chair}_1k.fbx', 'SM_PM31_LoungeChair', chair_materials)
    sconce = 'industrial_wall_sconce'
    smaps = {
        'color': texture(sconce, 'color', f'{sconce}_diff_1k.png', 'T_PM31_Sconce_Color'),
        'normal': texture(sconce, 'normal', f'{sconce}_nor_dx_1k.png', 'T_PM31_Sconce_Normal'),
        'rough': texture(sconce, 'rough', f'{sconce}_rough_1k.png', 'T_PM31_Sconce_Rough'),
    }
    metal = build_material('M_PM31_SconceMetal', smaps, tint=(.66, .54, .36), metal=.65)
    bulb_map = {'color': texture(sconce, 'color', f'{sconce}_bulb_diff_1k.png', 'T_PM31_SconceBulb_Color')}
    bulb = build_material('M_PM31_SconceBulb', bulb_map, tint=(1., .63, .29), emissive=2.2)
    import_mesh(sconce, f'{sconce}_1k.fbx', 'SM_PM31_WallSconce', {'bulb': bulb, 'sconce': metal})
    (OUT / 'import_manifest.json').write_text(json.dumps(RESULT, indent=2), encoding='utf-8')
    unreal.log('ART004_IMPORT_VERIFIED')
    unreal.SystemLibrary.quit_editor()


try:
    main()
except Exception as error:
    RESULT['errors'].append(str(error))
    (OUT / 'import_manifest.json').write_text(json.dumps(RESULT, indent=2), encoding='utf-8')
    raise
