"""Import the complete double-six set into its own V2 content folder."""
import json
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir())
FOLDER = '/Game/Art/V2/Domino/PackRev1'
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
API = unreal.MaterialEditingLibrary
REPORT = ROOT / 'Saved/Validation/DominoPackRev1'
REPORT.mkdir(parents=True, exist_ok=True)

texture_task = unreal.AssetImportTask()
texture_task.filename = str(ROOT / 'ArtSource/Fab/DominoPackRev1/TEXTURES/T_DominoPallete.png')
texture_task.destination_path = FOLDER
texture_task.destination_name = 'T_DominoPalette'
texture_task.automated = texture_task.save = texture_task.replace_existing = True
TOOLS.import_asset_tasks([texture_task])
palette = unreal.load_asset(FOLDER + '/T_DominoPalette')
if not palette:
    raise RuntimeError('Domino palette import failed')
palette.set_editor_property('srgb', True)
palette.set_editor_property('max_texture_size', 256)
unreal.EditorAssetLibrary.save_loaded_asset(palette)

material = unreal.load_asset(FOLDER + '/M_DominoPackPalette')
if not material:
    material = TOOLS.create_asset('M_DominoPackPalette', FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    sample = API.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D)
    sample.set_editor_property('parameter_name', 'Palette')
    sample.set_editor_property('texture', palette)
    tint = API.create_material_expression(material, unreal.MaterialExpressionVectorParameter)
    tint.set_editor_property('parameter_name', 'Tint')
    tint.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
    multiply = API.create_material_expression(material, unreal.MaterialExpressionMultiply)
    API.connect_material_expressions(sample, 'RGB', multiply, 'A')
    API.connect_material_expressions(tint, 'RGB', multiply, 'B')
    API.connect_material_property(multiply, '', unreal.MaterialProperty.MP_BASE_COLOR)
    for field, value in ((unreal.MaterialProperty.MP_ROUGHNESS, .48), (unreal.MaterialProperty.MP_SPECULAR, .25)):
        node = API.create_material_expression(material, unreal.MaterialExpressionConstant)
        node.set_editor_property('r', value)
        API.connect_material_property(node, '', field)
API.set_material_usage(material, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
API.recompile_material(material)
unreal.EditorAssetLibrary.save_loaded_asset(material)

instances = {}
for name, tint in (('MI_DominoPack_Default', (1, 1, 1)), ('MI_DominoPack_Selected', (1, .66, .20))):
    instance = unreal.load_asset(FOLDER + '/' + name) or TOOLS.create_asset(name, FOLDER,
        unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    API.set_material_instance_parent(instance, material)
    API.set_material_instance_vector_parameter_value(instance, 'Tint', unreal.LinearColor(*tint, 1))
    API.update_material_instance(instance)
    unreal.EditorAssetLibrary.save_loaded_asset(instance)
    instances[name] = instance

subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
reports = []
for left in range(7):
    for right in range(left, 7):
        name = f'SM_Domino_{left}{right}'
        task = unreal.AssetImportTask()
        task.filename = str(ROOT / 'ArtSource/Blender/Exports/Domino/PackRev1' / (name + '.fbx'))
        task.destination_path = FOLDER
        task.destination_name = name
        task.automated = task.save = task.replace_existing = True
        options = unreal.FbxImportUI()
        options.import_mesh = True
        options.import_as_skeletal = options.import_materials = options.import_textures = False
        options.static_mesh_import_data = unreal.FbxStaticMeshImportData()
        options.static_mesh_import_data.combine_meshes = True
        options.static_mesh_import_data.auto_generate_collision = False
        options.static_mesh_import_data.generate_lightmap_u_vs = False
        options.static_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS
        task.options = options
        TOOLS.import_asset_tasks([task])
        mesh = unreal.load_asset(FOLDER + '/' + name)
        if not mesh:
            raise RuntimeError(f'Mesh import failed: {name}')
        mesh.set_material(0, instances['MI_DominoPack_Default'])
        # Interchange can retain imported normals despite the legacy FBX option.
        # Rebuild normals after axis/size normalization; keep authored UVs/pips.
        build = subsystem.get_lod_build_settings(mesh, 0)
        build.recompute_normals = True
        build.recompute_tangents = True
        subsystem.set_lod_build_settings(mesh, 0, build)
        subsystem.remove_collisions(mesh)
        bounds = mesh.get_bounding_box()
        size = [bounds.max.x-bounds.min.x, bounds.max.y-bounds.min.y, bounds.max.z-bounds.min.z]
        if any(abs(a-b) > .02 for a,b in zip(size, (5, 2.5, .9))):
            raise RuntimeError(f'{name}: Unreal axis/size mismatch {size}')
        if subsystem.get_num_uv_channels(mesh, 0) < 1:
            raise RuntimeError(f'{name}: palette UVs missing')
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)
        entry = {'asset': mesh.get_path_name(), 'dimensions_cm': size,
            'triangles': mesh.get_num_triangles(0),
            'uv_channels': subsystem.get_num_uv_channels(mesh, 0),
            'recompute_normals': subsystem.get_lod_build_settings(mesh, 0).recompute_normals,
            'simple_collision_count': subsystem.get_simple_collision_count(mesh)}
        reports.append(entry)
        unreal.log('DOMINO_PACK_IMPORT_PASS ' + json.dumps(entry))
(REPORT / 'unreal_import.json').write_text(json.dumps(reports, indent=2) + '\n', encoding='utf-8')
unreal.log('DOMINO_PACK_IMPORT_COMPLETE count=' + str(len(reports)))
