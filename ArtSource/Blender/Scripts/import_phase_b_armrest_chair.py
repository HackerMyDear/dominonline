"""Import only Sprint 3's derivative chair and chair-specific materials.

Run in Unreal Editor with PythonScriptPlugin enabled after the Blender generator.
Existing furniture, table walnut, textures, animations and map are never saved.
"""
import hashlib
import json
import traceback
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
FOLDER = '/Game/Art/V2/PhaseB/HeroChairs'
NAME = 'SM_B_HeroArmrestChair'
EXPORTS = ROOT / 'ArtSource/Blender/Exports/PhaseB/HeroChairs'
OUT = ROOT / 'Saved/PhaseBHeroChairs'
ALLOWED = {FOLDER + '/' + name for name in
           (NAME, 'MI_B_ChairWalnut', 'M_B_ChairUpholstery', 'MI_B_ChairUpholstery')}
assets = unreal.AssetToolsHelpers.get_asset_tools()
api = unreal.MaterialEditingLibrary
mesh_api = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)


def owned(name, kind, factory):
    path = FOLDER + '/' + name
    assert path in ALLOWED
    asset = unreal.load_asset(path) or assets.create_asset(name, FOLDER, kind, factory)
    assert isinstance(asset, kind), path
    return asset


def scalar(instance, name, value):
    api.set_material_instance_scalar_parameter_value(instance, name, value)
    assert abs(api.get_material_instance_scalar_parameter_value(instance, name) - value) < .0001


def expr(material, kind, x, y, **properties):
    node = api.create_material_expression(material, kind, x, y)
    for name, value in properties.items():
        node.set_editor_property(name, value)
    return node


def link(source, target, pin, output=''):
    assert api.connect_material_expressions(source, output, target, pin)


def output(node, prop, pin=''):
    assert api.connect_material_property(node, pin, prop)


def stats(material):
    values = api.get_statistics(material)
    return {key: values.get_editor_property(key) for key in
            ('num_vertex_shader_instructions', 'num_pixel_shader_instructions',
             'num_samplers', 'num_pixel_texture_samples', 'num_vertex_texture_samples')}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    assert mesh_api is not None, 'Run in the full Unreal Editor: StaticMeshEditorSubsystem is unavailable in Python commandlets'
    # Only the derivative's packages may change. Snapshot all other content bytes.
    allowed_files = {p.replace('/Game/', 'Content/') + '.uasset' for p in ALLOWED}
    protected = {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
                 for p in (ROOT / 'Content').rglob('*') if p.is_file()
                 and p.relative_to(ROOT).as_posix() not in allowed_files}
    parent = unreal.load_asset('/Game/Art/V2/PhaseB/HeroTable/M_B_HeroWalnut')
    assert isinstance(parent, unreal.Material)
    wood = owned('MI_B_ChairWalnut', unreal.MaterialInstanceConstant,
                 unreal.MaterialInstanceConstantFactoryNew())
    api.set_material_instance_parent(wood, parent)
    for name, value in {'GrainCenter': .235, 'GrainContrast': 8.0, 'Roughness': .60,
                        'RoughnessVariation': -1.2, 'Specular': .25}.items():
        scalar(wood, name, value)
    api.set_material_instance_vector_parameter_value(wood, 'WalnutTint', unreal.LinearColor(.060, .036, .022, 1))
    api.set_material_instance_vector_parameter_value(wood, 'GrainTiling', unreal.LinearColor(3, 12, 0, 0))
    api.update_material_instance(wood)

    # Reuse a small existing grayscale weave, without editing its texture or felt material.
    weave = unreal.load_asset('/Game/Art/V2/Materials/Textures/T_V2_FeltWeave')
    assert isinstance(weave, unreal.Texture2D)
    upholstery = owned('M_B_ChairUpholstery', unreal.Material, unreal.MaterialFactoryNew())
    for prop in (unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_ROUGHNESS,
                 unreal.MaterialProperty.MP_SPECULAR, unreal.MaterialProperty.MP_METALLIC):
        api.disconnect_material_property(upholstery, prop)
    for node in list(api.get_material_expressions(upholstery)):
        api.delete_material_expression(upholstery, node)
    upholstery.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    upholstery.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    upholstery.set_editor_property('two_sided', False)
    uv = expr(upholstery, unreal.MaterialExpressionTextureCoordinate, -900, 0,
              u_tiling=8, v_tiling=8)
    sample = expr(upholstery, unreal.MaterialExpressionTextureSample, -700, 0, texture=weave)
    link(uv, sample, '')
    amplitude = expr(upholstery, unreal.MaterialExpressionMultiply, -450, 0, const_b=.30)
    link(sample, amplitude, 'A', 'R')
    bias = expr(upholstery, unreal.MaterialExpressionAdd, -250, 0, const_b=.85)
    link(amplitude, bias, 'A')
    tint = expr(upholstery, unreal.MaterialExpressionVectorParameter, -250, 170,
                parameter_name='UpholsteryTint', default_value=unreal.LinearColor(.075, .043, .026, 1))
    base = expr(upholstery, unreal.MaterialExpressionMultiply, 0, 0)
    link(bias, base, 'A')
    link(tint, base, 'B', 'RGB')
    output(base, unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(upholstery, unreal.MaterialExpressionScalarParameter, 0, 200,
                 parameter_name='Roughness', default_value=.82)
    specular = expr(upholstery, unreal.MaterialExpressionConstant, 0, 350, r=.18)
    metal = expr(upholstery, unreal.MaterialExpressionConstant, 0, 450, r=0)
    output(rough, unreal.MaterialProperty.MP_ROUGHNESS)
    output(specular, unreal.MaterialProperty.MP_SPECULAR)
    output(metal, unreal.MaterialProperty.MP_METALLIC)
    assert not api.recompile_material(upholstery)
    cushion = owned('MI_B_ChairUpholstery', unreal.MaterialInstanceConstant,
                    unreal.MaterialInstanceConstantFactoryNew())
    api.set_material_instance_parent(cushion, upholstery)
    scalar(cushion, 'Roughness', .82)
    api.update_material_instance(cushion)

    task = unreal.AssetImportTask()
    task.filename = str(EXPORTS / (NAME + '.fbx'))
    task.destination_path = FOLDER
    task.destination_name = NAME
    task.automated = True
    task.replace_existing = True
    task.save = False
    options = unreal.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    options.import_mesh = True
    options.import_as_skeletal = False
    options.import_materials = False
    options.import_textures = False
    settings = options.static_mesh_import_data
    settings.combine_meshes = True
    settings.auto_generate_collision = False
    settings.generate_lightmap_u_vs = True
    settings.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
    task.options = options
    assets.import_asset_tasks([task])
    imported_paths = [str(path) for path in task.imported_object_paths]
    assert [path.split('.')[0] for path in imported_paths] == [FOLDER + '/' + NAME], imported_paths
    mesh = unreal.load_asset(FOLDER + '/' + NAME)
    assert isinstance(mesh, unreal.StaticMesh), task.imported_object_paths
    assert mesh_api.import_lod(mesh, 1, str(EXPORTS / (NAME + '_LOD1.fbx'))) == 1
    assert mesh_api.get_lod_count(mesh) == 2
    names = [str(s.material_slot_name) for s in mesh.get_editor_property('static_materials')]
    assert names == ['M_B_ChairWalnut', 'M_B_ChairUpholstery'], names
    mesh.set_material(0, wood)
    mesh.set_material(1, cushion)
    mesh_api.remove_collisions(mesh)
    assert mesh_api.set_lod_screen_sizes(mesh, [1.0, .18])
    nanite = mesh.get_editor_property('nanite_settings')
    nanite.enabled = False
    mesh.set_editor_property('nanite_settings', nanite)
    box = mesh.get_bounding_box()
    manifest = json.loads((EXPORTS / (NAME + '.json')).read_text())
    expected = [value * 100 for value in manifest['dimensions_m']]
    actual = [box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z]
    assert max(abs(a - b) for a, b in zip(actual, expected)) < .1, (actual, expected)
    assert abs(box.min.z) < .01, box
    triangles = [mesh.get_num_triangles(lod) for lod in (0, 1)]
    expected_triangles = [row['triangles'] for row in manifest['lods']]
    assert triangles == expected_triangles, (triangles, expected_triangles)
    for asset in (wood, upholstery, cushion, mesh):
        assert asset.get_path_name().split('.')[0] in ALLOWED
        assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
    unchanged = all(hashlib.sha256((ROOT / path).read_bytes()).hexdigest() == digest
                    for path, digest in protected.items())
    assert unchanged, 'Protected package changed during import'
    report = {'status': 'PASS', 'assets': sorted(ALLOWED), 'imported_object_paths': imported_paths,
              'triangles': triangles,
              'bounds_cm': {'min': [box.min.x, box.min.y, box.min.z],
                            'max': [box.max.x, box.max.y, box.max.z]},
              'slots': names, 'screen_sizes': list(mesh_api.get_lod_screen_sizes(mesh)),
              'nanite': False, 'simple_collision_shapes': mesh_api.get_simple_collision_count(mesh),
              'lod_source_uv_channels': [mesh_api.get_num_uv_channels(mesh, i) for i in (0, 1)],
              'wood_parent_read_only': parent.get_path_name(),
              'wood_desktop_statistics': stats(wood), 'upholstery_desktop_statistics': stats(cushion),
              'textures': [{'asset': t.get_path_name(), 'size': [t.blueprint_get_size_x(), t.blueprint_get_size_y()]}
                           for t in (unreal.load_asset('/Game/Art/V2/VisualGap/Textures/T_V2_GapWalnut'), weave)],
              'protected_content_files_checked': len(protected), 'protected_content_unchanged': unchanged,
              'statistics_scope': 'Current Win64 editor RHI, not Android device performance'}
    (OUT / 'ImportResult.json').write_text(json.dumps(report, indent=2))
    unreal.log('PHASE_B_HERO_CHAIRS_IMPORT_PASS ' + json.dumps(report))


if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / 'ImportResult.json').write_text(json.dumps({'status': 'RUNNING'}))
    try:
        main()
    except Exception:
        (OUT / 'ImportResult.json').write_text(json.dumps(
            {'status': 'FAILED', 'error': traceback.format_exc()}, indent=2))
        raise
    finally:
        unreal.SystemLibrary.quit_editor()
