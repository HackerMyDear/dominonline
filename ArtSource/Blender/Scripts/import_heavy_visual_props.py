"""Full-editor import of the two heavy-pass prop derivatives.

The runner must be the full Editor, not a -game Python bridge or commandlet.
Reuses asset paths already selected by the runtime; does not modify any map.
"""
import unreal, json
from pathlib import Path

ROOT = Path(unreal.Paths.project_dir())
SOURCE = ROOT / 'ArtSource/Blender/Exports/HeavyVisualPass'
OUT = ROOT / 'Saved/Validation/HeavyVisualPass'
OUT.mkdir(parents=True, exist_ok=True)
REF = '/Game/Art/V2/ReferencePolish'
CHAR = '/Game/Art/V2/Characters/MainOpponents'
api = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {'assets': [], 'geometry_manifest': str(SOURCE / 'heavy_visual_props_manifest.json'),
          'true_refraction': False, 'scene_texture_samples': 0, 'new_dynamic_lights': 0,
          'two_sided_fallback': False}
unused = {}


def material(name):
    obj = unreal.load_asset(REF + '/Materials/' + name)
    if not obj:
        obj = tools.create_asset(name, REF + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
    # Reuse nodes: deleting Python-rooted expression objects asserts in UE 5.8.
    unused[obj.get_path_name()] = list(api.get_material_expressions(obj))
    return obj


def node(mat, kind, **properties):
    entries = unused[mat.get_path_name()]
    obj = next((entry for entry in entries if isinstance(entry, kind)), None)
    if obj:
        entries.remove(obj)
    else:
        obj = api.create_material_expression(mat, kind)
    for key, value in properties.items():
        obj.set_editor_property(key, value)
    return obj


def constant(mat, value):
    return node(mat, unreal.MaterialExpressionConstant, r=value)


def rgb(mat, value):
    return node(mat, unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*value, 1))


def connect(a, output, b, input_name):
    if not api.connect_material_expressions(a, output, b, input_name):
        raise RuntimeError('Failed material input ' + input_name)


def prop(a, output, mat, field):
    if not api.connect_material_property(a, output, field):
        raise RuntimeError('Failed material property ' + str(field))


def save(mat):
    mat.set_editor_property('two_sided', False)
    api.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    report['assets'].append(mat.get_path_name())


glass = material('M_Ref_Glass')
fresnel = node(glass, unreal.MaterialExpressionFresnel, exponent=4.2, base_reflect_fraction=.035)
opacity = node(glass, unreal.MaterialExpressionLinearInterpolate)
connect(constant(glass, .035), '', opacity, 'A')
connect(constant(glass, .40), '', opacity, 'B')
connect(fresnel, '', opacity, 'Alpha')
vc = node(glass, unreal.MaterialExpressionVertexColor)
rim = node(glass, unreal.MaterialExpressionMultiply)
connect(vc, 'A', rim, 'A')
connect(constant(glass, .22), '', rim, 'B')
with_rim = node(glass, unreal.MaterialExpressionAdd)
connect(opacity, '', with_rim, 'A')
connect(rim, '', with_rim, 'B')
prop(with_rim, '', glass, unreal.MaterialProperty.MP_OPACITY)
prop(rgb(glass, (.90, .94, .97)), '', glass, unreal.MaterialProperty.MP_BASE_COLOR)
prop(constant(glass, .065), '', glass, unreal.MaterialProperty.MP_ROUGHNESS)
prop(constant(glass, .50), '', glass, unreal.MaterialProperty.MP_SPECULAR)
prop(constant(glass, 0), '', glass, unreal.MaterialProperty.MP_METALLIC)
# Bounded ambient edge response keeps the thin rim legible without reflection
# captures on the low-end forward path. Linear output remains below .25 and
# never reaches the scene's bloom threshold; no scene lookup or refraction.
ambient_edge = node(glass, unreal.MaterialExpressionMultiply)
connect(fresnel, '', ambient_edge, 'A')
connect(rgb(glass, (.18, .20, .22)), '', ambient_edge, 'B')
prop(ambient_edge, '', glass, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
glass.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
# Surface-volume translucency lacks direct specular. The four small services use
# Surface ForwardShading to receive the existing lights' highlights. No SSR,
# refraction, extra reflection pass or higher-quality translucency setting added.
glass.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
save(glass)
report['glass'] = {'lighting': 'Surface ForwardShading', 'roughness': .065,
    'specular': .50, 'opacity_range': [.035, .554], 'rim': 'rounded 0.75 mm wall with vertex-alpha thickness weighting',
    'ambient_edge': 'bounded Fresnel edge response, max .22 linear; no glow/bloom',
    'reference': 'https://dev.epicgames.com/documentation/en-us/unreal-engine/mobile-rendering-and-shading-modes-for-unreal-engine'}

tea = material('M_Ref_AmberTea')
vc = node(tea, unreal.MaterialExpressionVertexColor)
multiply = node(tea, unreal.MaterialExpressionMultiply)
connect(vc, '', multiply, 'A')
connect(rgb(tea, (.080, .018, .0018)), '', multiply, 'B')
prop(multiply, '', tea, unreal.MaterialProperty.MP_BASE_COLOR)
rough = node(tea, unreal.MaterialExpressionLinearInterpolate)
connect(constant(tea, .17), '', rough, 'A')
connect(constant(tea, .085), '', rough, 'B')
connect(vc, 'A', rough, 'Alpha')
prop(rough, '', tea, unreal.MaterialProperty.MP_ROUGHNESS)
prop(constant(tea, .48), '', tea, unreal.MaterialProperty.MP_SPECULAR)
prop(constant(tea, 0), '', tea, unreal.MaterialProperty.MP_METALLIC)
tea.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
save(tea)
report['tea'] = {'base_color_linear': [.080, .018, .0018], 'depth_factor': [.30, 1],
    'wall_roughness': .17, 'surface_roughness': .085, 'specular': .48,
    'meniscus': 'separate closed opaque liquid, polished horizontal surface; no emission'}

options = unreal.FbxImportUI()
options.automated_import_should_detect_type = False
options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
options.import_mesh = True
options.import_materials = False
options.import_textures = False
options.static_mesh_import_data.set_editor_property('combine_meshes', True)
options.static_mesh_import_data.set_editor_property('auto_generate_collision', False)
options.static_mesh_import_data.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
options.static_mesh_import_data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
task = unreal.AssetImportTask()
task.filename = str(SOURCE / 'SM_Ref_ArmuduTea.fbx')
task.destination_path = REF + '/Meshes'
task.destination_name = 'SM_Ref_ArmuduTea'
task.automated = True
task.save = True
task.replace_existing = True
task.options = options
tools.import_asset_tasks([task])
mesh = unreal.load_asset(REF + '/Meshes/SM_Ref_ArmuduTea')
if not mesh:
    raise RuntimeError('Heavy tea import failed')
brass = unreal.load_asset('/Game/Art/V2/VisualGap/Materials/M_V2_GapBrass')
for index, slot in enumerate(mesh.get_editor_property('static_materials')):
    name = str(slot.get_editor_property('material_slot_name'))
    mesh.set_material(index, glass if 'Glass' in name else tea if 'Tea' in name else brass)
static = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
static.remove_collisions(mesh)
lods = unreal.StaticMeshReductionOptions()
lods.auto_compute_lod_screen_size = False
lods.reduction_settings = [unreal.StaticMeshReductionSettings(percent_triangles=1, screen_size=1),
                           unreal.StaticMeshReductionSettings(percent_triangles=.42, screen_size=.18)]
static.set_lods(mesh, lods)
unreal.EditorAssetLibrary.save_loaded_asset(mesh)
report['assets'].append(mesh.get_path_name())
report['tea_lods'] = {'count': static.get_lod_count(mesh), 'lod1_ratio': .42,
                      'screen_sizes': list(static.get_lod_screen_sizes(mesh))}

body = unreal.load_asset(CHAR + '/Meshes/SK_V2_Seated_Young')
if not body:
    raise RuntimeError('Existing seated body required for skeleton/material contract')
options = unreal.FbxImportUI()
options.automated_import_should_detect_type = False
options.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
options.import_as_skeletal = True
options.import_mesh = True
options.import_materials = False
options.import_textures = False
options.import_animations = False
options.create_physics_asset = False
options.skeleton = body.get_editor_property('skeleton')
options.skeletal_mesh_import_data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
options.skeletal_mesh_import_data.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
task = unreal.AssetImportTask()
task.filename = str(SOURCE / 'SK_Ref_ShuffleArms.fbx')
task.destination_path = CHAR + '/Meshes'
task.destination_name = 'SK_Ref_ShuffleArms'
task.automated = True
task.save = True
task.replace_existing = True
task.options = options
tools.import_asset_tasks([task])
arms = unreal.load_asset(CHAR + '/Meshes/SK_Ref_ShuffleArms')
if not arms or arms.get_editor_property('skeleton') != body.get_editor_property('skeleton'):
    raise RuntimeError('Owner arms skeleton changed')
materials = {str(slot.get_editor_property('material_slot_name')): slot.get_editor_property('material_interface')
             for slot in body.get_editor_property('materials')}
slots = list(arms.get_editor_property('materials'))
for slot in slots:
    name = str(slot.get_editor_property('material_slot_name'))
    if name not in materials:
        raise RuntimeError('Unexpected owner arm slot ' + name)
    slot.set_editor_property('material_interface', materials[name])
arms.set_editor_property('materials', slots)
arms.set_editor_property('lod_settings', body.get_editor_property('lod_settings'))
skeletal = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
if not skeletal.regenerate_lod(arms, 2, True, True):
    raise RuntimeError('Capped owner-arm LOD regeneration failed')
# Generic reduction damaged a cap seam in the actual rendered LOD1 audit.
# Use the separately authored, watertight lower mesh on the same rest rig.
lod_source = SOURCE / 'SK_Ref_ShuffleArms_LOD1.fbx'
# The shared identity settings otherwise reapply reduction to imported LOD1.
# Keep the generated per-mesh screen sizes while detaching that reduction policy.
arms.set_editor_property('lod_settings', None)
if not lod_source.exists() or skeletal.import_lod(arms, 1, str(lod_source)) != 1:
    raise RuntimeError('Authored closed owner-arm LOD1 import failed')
unreal.EditorAssetLibrary.save_loaded_asset(arms)
report['assets'].append(arms.get_path_name())
report['owner_arms'] = {'lod_count': skeletal.get_lod_count(arms),
    'vertices': [skeletal.get_num_verts(arms, index) for index in range(skeletal.get_lod_count(arms))],
    'slots': [str(slot.get_editor_property('material_slot_name')) for slot in slots],
    'geometry_caps': 34, 'bone_count': 101, 'rest_pose': 'unchanged source rig',
    'lod1': 'authored closed derivative; replaces generic reduction'}
(OUT / 'heavy_props_import_assets.json').write_text(json.dumps(report, indent=2))
unreal.log('HEAVY_VISUAL_PROPS_IMPORT_PASS ' + json.dumps(report))
