"""Full-editor tea import, same runtime asset paths, no level or light edits.

Run after create_final_max_tea.py. Preserves prior sources and replaces only
the approved presentation derivative, glass graph and amber-tea graph.
"""
import unreal, json
from pathlib import Path

ROOT = Path(unreal.Paths.project_dir())
SOURCE = ROOT/'ArtSource/Blender/Exports/FinalMaxVisual/Tea'
OUT = ROOT/'Saved/Validation/FinalMaxVisual'
OUT.mkdir(parents=True, exist_ok=True)
REF = '/Game/Art/V2/ReferencePolish'
api = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
unused = {}
report = {'assets': [], 'source_manifest': str(SOURCE/'manifest.json'),
          'new_lights': 0, 'refraction': False, 'scene_texture_samples': 0,
          'two_sided': False}


def material(name):
    mat = unreal.load_asset(REF+'/Materials/'+name)
    if not mat:
        mat = tools.create_asset(name, REF+'/Materials', unreal.Material, unreal.MaterialFactoryNew())
    unused[mat.get_path_name()] = list(api.get_material_expressions(mat))
    return mat


def node(mat, kind, **props):
    pool = unused[mat.get_path_name()]
    expression = next((item for item in pool if isinstance(item, kind)), None)
    if expression:
        pool.remove(expression)
    else:
        expression = api.create_material_expression(mat, kind)
    for key, value in props.items():
        expression.set_editor_property(key, value)
    return expression


def constant(mat, value):
    return node(mat, unreal.MaterialExpressionConstant, r=value)


def rgb(mat, values):
    return node(mat, unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*values, 1))


def connect(a, output, b, input_name):
    if not api.connect_material_expressions(a, output, b, input_name):
        raise RuntimeError('Material connection failed: '+input_name)


def prop(a, output, mat, field):
    if not api.connect_material_property(a, output, field):
        raise RuntimeError('Material property failed: '+str(field))


def save(mat):
    mat.set_editor_property('two_sided', False)
    api.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    report['assets'].append(mat.get_path_name())


glass = material('M_Ref_Glass')
fresnel = node(glass, unreal.MaterialExpressionFresnel, exponent=4.0, base_reflect_fraction=.035)
opacity = node(glass, unreal.MaterialExpressionLinearInterpolate)
connect(constant(glass, .016), '', opacity, 'A')
connect(constant(glass, .21), '', opacity, 'B')
connect(fresnel, '', opacity, 'Alpha')
vc = node(glass, unreal.MaterialExpressionVertexColor)
thickness = node(glass, unreal.MaterialExpressionMultiply)
connect(vc, 'A', thickness, 'A')
connect(constant(glass, .20), '', thickness, 'B')
total = node(glass, unreal.MaterialExpressionAdd)
connect(opacity, '', total, 'A')
connect(thickness, '', total, 'B')
prop(total, '', glass, unreal.MaterialProperty.MP_OPACITY)
prop(rgb(glass, (.68, .73, .77)), '', glass, unreal.MaterialProperty.MP_BASE_COLOR)
prop(constant(glass, .105), '', glass, unreal.MaterialProperty.MP_ROUGHNESS)
prop(constant(glass, .36), '', glass, unreal.MaterialProperty.MP_SPECULAR)
prop(constant(glass, 0), '', glass, unreal.MaterialProperty.MP_METALLIC)
edge = node(glass, unreal.MaterialExpressionMultiply)
connect(fresnel, '', edge, 'A')
connect(rgb(glass, (.16, .18, .20)), '', edge, 'B')
rim = node(glass, unreal.MaterialExpressionMultiply)
connect(vc, 'A', rim, 'A')
connect(rgb(glass, (.022, .026, .03)), '', rim, 'B')
highlight = node(glass, unreal.MaterialExpressionAdd)
connect(edge, '', highlight, 'A')
connect(rim, '', highlight, 'B')
prop(highlight, '', glass, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
glass.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
glass.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
glass.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
save(glass)
report['glass'] = {'material': 'one-sided lit translucent; Surface ForwardShading',
    'opacity_range': [.02279, .41], 'roughness': .105, 'specular': .36,
    'maximum_ambient_edge_linear': .23,
    'overdraw': 'one shell section; front-facing inner and outer geometry, no two-sided duplicate shading',
    'geometry': '1 mm wall, rolled rim, 3 mm thick bottom',
    'refraction_input': 'unused', 'limitations': 'no physical absorption, reflection capture or ray-traced transmission'}

tea = material('M_Ref_AmberTea')
vc = node(tea, unreal.MaterialExpressionVertexColor)
color = node(tea, unreal.MaterialExpressionMultiply)
connect(vc, '', color, 'A')
connect(rgb(tea, (.052, .023, .005)), '', color, 'B')
prop(color, '', tea, unreal.MaterialProperty.MP_BASE_COLOR)
rough = node(tea, unreal.MaterialExpressionLinearInterpolate)
connect(constant(tea, .26), '', rough, 'A')
connect(constant(tea, .18), '', rough, 'B')
connect(vc, 'A', rough, 'Alpha')
prop(rough, '', tea, unreal.MaterialProperty.MP_ROUGHNESS)
prop(constant(tea, .32), '', tea, unreal.MaterialProperty.MP_SPECULAR)
prop(constant(tea, 0), '', tea, unreal.MaterialProperty.MP_METALLIC)
prop(constant(tea, 0), '', tea, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
tea.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
tea.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
save(tea)
report['tea'] = {'material': 'opaque closed amber-brown volume, one section',
    'base_color_linear': [.052, .023, .005], 'vertex_depth_range': [.42, 1],
    'roughness_sides_surface': [.26, .18], 'specular': .32, 'emission': 0,
    'fill_height_cm': 5.37, 'no_extra_translucency': True}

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
data.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
task = unreal.AssetImportTask()
task.filename = str(SOURCE/'SM_Ref_ArmuduTea.fbx')
task.destination_path = REF+'/Meshes'
task.destination_name = 'SM_Ref_ArmuduTea'
task.automated = True
task.save = True
task.replace_existing = True
task.options = options
tools.import_asset_tasks([task])
mesh = unreal.load_asset(REF+'/Meshes/SM_Ref_ArmuduTea')
if not mesh:
    raise RuntimeError('Final Max tea mesh import failed')
brass = unreal.load_asset('/Game/Art/V2/VisualGap/Materials/M_V2_GapBrass')
if not brass:
    raise RuntimeError('Existing saucer brass material is missing')
static = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
static.remove_collisions(mesh)
# Import a closed lower-density mesh rather than reducing away the lip/base.
lods = unreal.StaticMeshReductionOptions()
lods.auto_compute_lod_screen_size = False
lods.reduction_settings = [unreal.StaticMeshReductionSettings(percent_triangles=1, screen_size=1),
                           unreal.StaticMeshReductionSettings(percent_triangles=1, screen_size=.16)]
static.set_lods(mesh, lods)
if static.import_lod(mesh, 1, str(SOURCE/'SM_Ref_ArmuduTea_LOD1.fbx')) != 1:
    raise RuntimeError('Authored tea LOD1 import failed')
for i, slot in enumerate(mesh.get_editor_property('static_materials')):
    name = str(slot.get_editor_property('material_slot_name'))
    mesh.set_material(i, glass if 'Glass' in name else tea if 'Tea' in name else brass)
box = mesh.get_bounding_box()
dimensions = box.max-box.min
if any(abs(a-b) > .015 for a, b in zip((dimensions.x, dimensions.y, dimensions.z), (8, 8, 7.14))):
    raise RuntimeError('Imported tea scale/orientation mismatch: '+str(dimensions))
unreal.EditorAssetLibrary.save_loaded_asset(mesh)
report['assets'].append(mesh.get_path_name())
report['mesh'] = {'bounds_cm': [dimensions.x, dimensions.y, dimensions.z],
    'slots': [str(slot.get_editor_property('material_slot_name')) for slot in mesh.get_editor_property('static_materials')],
    'lod_count': static.get_lod_count(mesh),
    'triangles': [mesh.get_num_triangles(lod) for lod in range(static.get_lod_count(mesh))],
    'screen_sizes': list(static.get_lod_screen_sizes(mesh)), 'collision': 'none'}
(OUT/'tea_import_assets.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
unreal.log('FINAL_MAX_TEA_IMPORT_PASS '+json.dumps(report))
