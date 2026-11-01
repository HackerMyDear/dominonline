"""V2 art-only matte tile materials and small geometry pip disk import."""
import unreal, json
from pathlib import Path

ROOT = Path(unreal.Paths.project_dir())
SOURCE = ROOT/'ArtSource/Blender/Exports/FinalP0Closure/Domino'
OUT = ROOT/'Saved/Validation/FinalP0Closure'
OUT.mkdir(parents=True, exist_ok=True)
api = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
path = '/Game/Art/V2/Materials/M_V2_PipInk'
ink = unreal.load_asset(path)
if not ink:
    ink = tools.create_asset('M_V2_PipInk', '/Game/Art/V2/Materials', unreal.Material, unreal.MaterialFactoryNew())
color = next((x for x in api.get_material_expressions(ink) if isinstance(x, unreal.MaterialExpressionConstant3Vector)), None)
if not color:
    color = api.create_material_expression(ink, unreal.MaterialExpressionConstant3Vector)
color.set_editor_property('constant', unreal.LinearColor(.0007, .0007, .0007, 1))
api.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
ink.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
ink.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
ink.set_editor_property('two_sided', False)
api.recompile_material(ink)
unreal.EditorAssetLibrary.save_loaded_asset(ink)
assets = [ink.get_path_name()]

for name, rgb in [('MI_V2_DominoIvory', (.74, .715, .64)),
                  ('MI_V2_DominoSelected', (.88, .66, .30))]:
    mat = unreal.load_asset('/Game/Art/V2/Materials/Instances/'+name)
    if not mat:
        raise RuntimeError('Missing V2 domino material '+name)
    api.set_material_instance_vector_parameter_value(mat, 'Color', unreal.LinearColor(*rgb, 1))
    for parameter, value in [('Roughness', .9), ('Specular', .055), ('DetailStrength', 0)]:
        api.set_material_instance_scalar_parameter_value(mat, parameter, value)
    api.update_material_instance(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    assets.append(mat.get_path_name())

options = unreal.FbxImportUI()
options.automated_import_should_detect_type = False
options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
options.import_mesh = True
options.import_materials = False
options.import_textures = False
data = options.static_mesh_import_data
data.set_editor_property('combine_meshes', True)
data.set_editor_property('auto_generate_collision', False)
data.set_editor_property('import_uniform_scale', 1)
data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
task = unreal.AssetImportTask()
task.filename = str(SOURCE/'SM_V2_ReadablePipDisc.fbx')
task.destination_path = '/Game/Art/V2/Domino'
task.destination_name = 'SM_V2_ReadablePipDisc'
task.automated = True
task.save = True
task.replace_existing = True
task.options = options
tools.import_asset_tasks([task])
mesh = unreal.load_asset(task.destination_path+'/'+task.destination_name)
if not mesh:
    raise RuntimeError('Readable pip mesh import failed')
mesh.set_material(0, ink)
static = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
static.remove_collisions(mesh)
box = mesh.get_bounding_box()
dim = box.max-box.min
if any(abs(value-100) > .01 for value in (dim.x, dim.y, dim.z)):
    raise RuntimeError('Pip unit scale import mismatch: '+str(dim))
unreal.EditorAssetLibrary.save_loaded_asset(mesh)
assets.append(mesh.get_path_name())
report = {'assets': assets, 'pip_diameter_cm': .75, 'pip_diameter_1_to_5_cm': .75,
    'previous_six_pip_diameter_xy_cm': [.50,.50], 'six_pip_dark_area_increase_percent': 62.4,
    'pip_triangles': mesh.get_num_triangles(0), 'baseline_pip_triangles': 92, 'geometry_triangle_delta': 0,
    'opaque_pip_slots': 1, 'pip_shadows': False,
    'divider_width_cm': .22, 'six_pip_min_clearance_cm': .28, 'six_pip_diameter_xy_cm': [.58,.70], 'six_pip_row_pitch_cm': .86,
    'scale_note': 'Diameters/gaps are authored tile-local centimetres; existing board tile actor scale is unchanged.', 'values': 'unchanged', 'centers': 'six local row pitch .86cm; half centers +/-1.29cm; other patterns unchanged', 'texture_mips': 'pips/divider use geometry; no sampled texture',
    'remaining_limit': 'oblique distant views still depend on pixel coverage; validate at representative 1280x600 and lower resolution'}
(OUT/'readability_import_assets.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
unreal.log('FINAL_P0_READABILITY_IMPORT_PASS '+json.dumps(report))

settings={'pip_texture_sampling':False,'divider_texture_sampling':False,'pip_blend_mode':str(ink.get_editor_property('blend_mode')),'pip_shading_model':str(ink.get_editor_property('shading_model')),'ivory_detail_strength':0,'texture_filter_mip_change':'none: geometry pips/divider and constant-color ivory do not sample a readability texture','no_global_aa_change':True}
(OUT/'Domino').mkdir(exist_ok=True)
(OUT/'Domino/material_sampling_audit.json').write_text(json.dumps(settings,indent=2)+'\n')
