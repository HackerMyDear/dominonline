"""Import the P0 tea derivative at the approved paths; no level/light edits.

Root coordinator runs this in the full UE editor after Blender generation.
All three approved FBX slot names remain, explicitly ordered Brass/Tea/Glass.
"""
import json
import math
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
SOURCE = ROOT/'ArtSource/Blender/Exports/FinalP0Closure/Tea'
OUT = ROOT/'Saved/Validation/FinalP0Closure/Tea'
OUT.mkdir(parents=True, exist_ok=True)
REF = '/Game/Art/V2/ReferencePolish'
api = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
static = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
SLOT_ORDER = ['M_Ref_Brass', 'M_Ref_Tea', 'M_Ref_Glass']
unused = {}
report = {'assets': [], 'source_manifest': str(SOURCE/'manifest.json'),
          'material_revision': 'corrective_ambient_v2',
          'new_lights': 0, 'refraction': False, 'scene_texture_samples': 0,
          'texture_samples': 0, 'two_sided': False,
          'emission': 'bounded art-authored ambient/reflection compensation',
          'scene_actor_changes': 0}
manifest = json.loads((SOURCE/'manifest.json').read_text(encoding='utf-8'))
if manifest['slot_order'] != SLOT_ORDER:
    raise RuntimeError('Unexpected source section order')


def material(name):
    mat = unreal.load_asset(REF+'/Materials/'+name)
    if not mat:
        raise RuntimeError('Approved tea material missing: '+name)
    unused[mat.get_path_name()] = list(api.get_material_expressions(mat))
    return mat


def node(mat, kind, **props):
    # Reuse compatible expressions; no old graph objects or assets are deleted.
    pool = unused[mat.get_path_name()]
    expression = next((item for item in pool if isinstance(item, kind)), None)
    if expression:
        pool.remove(expression)
    else:
        expression = api.create_material_expression(mat, kind)
    for key, value in props.items():
        expression.set_editor_property(key, value)
    return expression


def scalar(mat, value):
    return node(mat, unreal.MaterialExpressionConstant, r=value)


def rgb(mat, values):
    return node(mat, unreal.MaterialExpressionConstant3Vector,
                constant=unreal.LinearColor(*values, 1))


def connect(a, output, b, input_name):
    if not api.connect_material_expressions(a, output, b, input_name):
        raise RuntimeError('Material connection failed: '+input_name)


def prop(a, output, mat, field):
    if not api.connect_material_property(a, output, field):
        raise RuntimeError('Material property failed: '+str(field))


def multiply(mat, a, output, value):
    expression = node(mat, unreal.MaterialExpressionMultiply)
    connect(a, output, expression, 'A')
    connect(scalar(mat, value), '', expression, 'B')
    return expression


def add(mat, a, b):
    expression = node(mat, unreal.MaterialExpressionAdd)
    connect(a, '', expression, 'A')
    connect(b, '', expression, 'B')
    return expression


def lerp(mat, a, b, alpha, output=''):
    expression = node(mat, unreal.MaterialExpressionLinearInterpolate)
    connect(a, '', expression, 'A')
    connect(b, '', expression, 'B')
    connect(alpha, output, expression, 'Alpha')
    return expression


def scale_rgb(mat, mask, output, values):
    expression = node(mat, unreal.MaterialExpressionMultiply)
    connect(mask, output, expression, 'A')
    connect(rgb(mat, values), '', expression, 'B')
    return expression


def reflection_lobe(mat, direction, exponent):
    """One restrained analytic room-light reflection; no scene/cubemap sample."""
    length = math.sqrt(sum(v*v for v in direction))
    reflected = node(mat, unreal.MaterialExpressionReflectionVectorWS)
    dot = node(mat, unreal.MaterialExpressionDotProduct)
    connect(reflected, '', dot, 'A')
    connect(rgb(mat, tuple(v/length for v in direction)), '', dot, 'B')
    clamp = node(mat, unreal.MaterialExpressionSaturate)
    connect(dot, '', clamp, '')
    power = node(mat, unreal.MaterialExpressionPower, const_exponent=exponent)
    connect(clamp, '', power, 'Base')
    return power


def configure_and_save(mat):
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property('translucency_lighting_mode',
                            unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mat.set_editor_property('two_sided', False)
    mat.set_editor_property('screen_space_reflections', False)
    mat.set_editor_property('use_hq_forward_reflections', False)
    api.recompile_material(mat)
    if not unreal.EditorAssetLibrary.save_loaded_asset(mat):
        raise RuntimeError('Tea material save failed: '+mat.get_name())
    report['assets'].append(mat.get_path_name())


glass = material('M_Ref_Glass')
vc = node(glass, unreal.MaterialExpressionVertexColor)
fresnel = node(glass, unreal.MaterialExpressionFresnel, exponent=5.0, base_reflect_fraction=.02)
opacity = add(glass, scalar(glass, .026), multiply(glass, fresnel, '', .19))
opacity = add(glass, opacity, multiply(glass, vc, 'A', .15))
prop(opacity, '', glass, unreal.MaterialProperty.MP_OPACITY)
prop(rgb(glass, (.82, .90, .96)), '', glass, unreal.MaterialProperty.MP_BASE_COLOR)
prop(scalar(glass, .055), '', glass, unreal.MaterialProperty.MP_ROUGHNESS)
prop(scalar(glass, .50), '', glass, unreal.MaterialProperty.MP_SPECULAR)
zero = scalar(glass, 0)
prop(zero, '', glass, unreal.MaterialProperty.MP_METALLIC)
# This room has Rect lights, no skylight, and no reflection capture. Forward-lit
# translucency was nearly black in the actual first capture. A sub-unit neutral
# environment floor and compact lobe supply a readable rim without bloom or a
# white diffuse shell. The broad face remains almost clear.
ambient = add(glass, rgb(glass, (.006, .007, .008)),
              scale_rgb(glass, fresnel, '', (.22, .23, .24)))
ambient = add(glass, ambient, scale_rgb(glass, vc, 'A', (.075, .080, .085)))
glint = reflection_lobe(glass, (.632, .510, .583), 96)
ambient = add(glass, ambient, scale_rgb(glass, glint, '', (.12, .115, .105)))
prop(ambient, '', glass, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
configure_and_save(glass)
report['glass'] = {
    'material': 'one-sided DefaultLit translucent plus bounded ambient/reflection approximation',
    'base_color_linear': [.82, .90, .96], 'opacity_range': [.0298, .366],
    'roughness': .055, 'specular': .50,
    'maximum_ambient_reflection_linear': [.421, .432, .438],
    'minimum_face_ambient_linear': [.0104, .0116, .0128],
    'fresnel': {'exponent': 5.0, 'base_reflect_fraction': .02},
    'rim_base_thickness_alpha': 'authored vertex A',
    'geometry': 'closed 1 mm wall, rounded rolled rim, 3 mm bottom',
    'refraction_input': 'unused', 'screen_space_reflections': False,
    'hq_forward_reflections': False,
    'overdraw': 'outer front wall and inner back wall; one-sided faces, no duplicate backface shader',
    'analytic_reflection': 'one normalized ReflectionVector dot, saturate, power96; no texture',
    'limitation': 'fixed authored room-light lobe and ambient floor approximate missing room reflection data; no physical transmission'}

tea = material('M_Ref_AmberTea')
vc = node(tea, unreal.MaterialExpressionVertexColor)
# R carries an authored depth approximation. The top center is darker than its
# shallow meniscus, and the lower bowl is darker than the upper side wall.
color = lerp(tea, rgb(tea, (.20, .072, .008)), rgb(tea, (.070, .021, .0018)), vc, 'R')
prop(color, '', tea, unreal.MaterialProperty.MP_BASE_COLOR)
side_opacity = lerp(tea, scalar(tea, .69), scalar(tea, .89), vc, 'R')
# Tea has depth under the flat top. Suppress a sharp table-ornament print-through
# while retaining controlled upper-side transmission and a shallower meniscus.
surface_opacity = lerp(tea, scalar(tea, .965), scalar(tea, .90), vc, 'G')
opacity = lerp(tea, side_opacity, surface_opacity, vc, 'A')
fresnel = node(tea, unreal.MaterialExpressionFresnel, exponent=5.0, base_reflect_fraction=.02)
opacity = add(tea, opacity, multiply(tea, fresnel, '', .02))
prop(opacity, '', tea, unreal.MaterialProperty.MP_OPACITY)
roughness = lerp(tea, scalar(tea, .16), scalar(tea, .065), vc, 'A')
prop(roughness, '', tea, unreal.MaterialProperty.MP_ROUGHNESS)
prop(scalar(tea, .42), '', tea, unreal.MaterialProperty.MP_SPECULAR)
zero = scalar(tea, 0)
prop(zero, '', tea, unreal.MaterialProperty.MP_METALLIC)
side_ambient = lerp(tea, rgb(tea, (.130, .049, .0065)),
                    rgb(tea, (.033, .0085, .0009)), vc, 'R')
top_ambient = lerp(tea, rgb(tea, (.105, .045, .0075)),
                   rgb(tea, (.058, .021, .0030)), vc, 'R')
ambient = lerp(tea, side_ambient, top_ambient, vc, 'A')
# A restrained hemisphere variation avoids a uniformly painted cylinder.
normal = node(tea, unreal.MaterialExpressionPixelNormalWS)
dot = node(tea, unreal.MaterialExpressionDotProduct)
connect(normal, '', dot, 'A')
connect(rgb(tea, (-.45, -.60, .661437828)), '', dot, 'B')
hemisphere = node(tea, unreal.MaterialExpressionSaturate)
connect(dot, '', hemisphere, '')
shade = lerp(tea, scalar(tea, .78), scalar(tea, 1), hemisphere)
shaded = node(tea, unreal.MaterialExpressionMultiply)
connect(ambient, '', shaded, 'A')
connect(shade, '', shaded, 'B')
glint = reflection_lobe(tea, (.632, .510, .583), 96)
wet_glint = node(tea, unreal.MaterialExpressionMultiply)
connect(glint, '', wet_glint, 'A')
connect(vc, 'A', wet_glint, 'B')
ambient = add(tea, shaded, scale_rgb(tea, wet_glint, '', (.22, .20, .145)))
meniscus = node(tea, unreal.MaterialExpressionMultiply)
connect(vc, 'G', meniscus, 'A')
connect(vc, 'A', meniscus, 'B')
ambient = add(tea, ambient, scale_rgb(tea, meniscus, '', (.045, .038, .023)))
prop(ambient, '', tea, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
configure_and_save(tea)
report['tea'] = {
    'material': 'closed one-sided DefaultLit amber volume plus bounded ambient and wet-reflection approximation',
    'base_color_linear_shallow': [.20, .072, .008],
    'base_color_linear_deep': [.070, .021, .0018],
    'body_opacity_bounds': [.7344, .91], 'surface_opacity_bounds': [.9004, .985],
    'roughness_sides_surface': [.16, .065], 'specular': .42,
    'ambient_linear_side_shallow': [.130, .049, .0065],
    'ambient_linear_side_deep': [.033, .0085, .0009],
    'ambient_linear_top_shallow': [.105, .045, .0075],
    'ambient_linear_top_deep': [.058, .021, .0030],
    'maximum_ambient_reflection_linear_bound': [.370, .283, .1755],
    'wet_glint_maximum_linear': [.22, .20, .145],
    'meniscus_cue_maximum_linear': [.045, .038, .023],
    'vertex_color_contract': 'R perceived depth; G meniscus; A=1 for every wet surface band',
    'surface_height_cm': 5.34, 'meniscus_height_cm': 5.40,
    'meniscus_rise_mm': .60,
    'analytic_reflection': 'one normalized ReflectionVector dot, saturate, power96 masked to the wet surface',
    'limitation': 'authored ambient/reflection compensation; alpha depth is not Beer-Lambert colored transmission and reflection is not sampled from the room'}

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
data.set_editor_property('reorder_material_to_fbx_order', True)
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
    raise RuntimeError('Final P0 tea mesh import failed')
brass = unreal.load_asset('/Game/Art/V2/VisualGap/Materials/M_V2_GapBrass')
if not brass:
    raise RuntimeError('Existing saucer brass material is missing')
static.remove_collisions(mesh)
lods = unreal.StaticMeshReductionOptions()
lods.auto_compute_lod_screen_size = False
lods.reduction_settings = [unreal.StaticMeshReductionSettings(percent_triangles=1, screen_size=1),
                           unreal.StaticMeshReductionSettings(percent_triangles=1, screen_size=.16)]
static.set_lods(mesh, lods)
if static.import_lod(mesh, 1, str(SOURCE/'SM_Ref_ArmuduTea_LOD1.fbx')) != 1:
    raise RuntimeError('Authored tea LOD1 import failed')

slots = mesh.get_editor_property('static_materials')
slot_names = [str(slot.get_editor_property('material_slot_name')) for slot in slots]
if len(slot_names) != 3 or set(slot_names) != set(SLOT_ORDER):
    raise RuntimeError('Tea approved material slots changed: '+str(slot_names))
by_name = dict(zip(SLOT_ORDER, [brass, tea, glass]))
for index, name in enumerate(slot_names):
    mesh.set_material(index, by_name[name])

# FBX reimport may preserve the static-material array order. What matters is the
# section draw order and its named assignment, which are audited for both LODs.
section_report = []
for lod in range(static.get_lod_count(mesh)):
    if mesh.get_num_sections(lod) != 3:
        raise RuntimeError('Tea section count changed for LOD '+str(lod))
    before = [slot_names[static.get_lod_material_slot(mesh, lod, section)] for section in range(3)]
    if before != SLOT_ORDER:
        # Do not conceal a source-order failure by painting the wrong geometry.
        raise RuntimeError('Tea FBX section order failed before assignment: '+str(before))
    for section, name in enumerate(SLOT_ORDER):
        static.set_lod_material_slot(mesh, slot_names.index(name), lod, section)
        if name != 'M_Ref_Brass':
            static.enable_section_cast_shadow(mesh, False, lod, section)
    after = [slot_names[static.get_lod_material_slot(mesh, lod, section)] for section in range(3)]
    if after != SLOT_ORDER:
        raise RuntimeError('Tea section assignment failed: '+str(after))
    section_report.append({'lod': lod, 'before_named_sections': before, 'after_named_sections': after,
                           'triangles': mesh.get_num_triangles(lod)})

box = mesh.get_bounding_box()
dimensions = box.max-box.min
if any(abs(a-b) > .015 for a, b in zip((dimensions.x, dimensions.y, dimensions.z), (8, 8, 7.14))):
    raise RuntimeError('Imported tea scale/orientation mismatch: '+str(dimensions))
triangles = [mesh.get_num_triangles(lod) for lod in range(static.get_lod_count(mesh))]
if triangles != [row['triangles'] for row in manifest['lods']]:
    raise RuntimeError('Tea imported triangle cost changed: '+str(triangles))
if not unreal.EditorAssetLibrary.save_loaded_asset(mesh):
    raise RuntimeError('Tea mesh save failed')
report['assets'].append(mesh.get_path_name())
report['mesh'] = {'bounds_cm': [dimensions.x, dimensions.y, dimensions.z],
    'slots': slot_names, 'sections': section_report, 'lod_count': static.get_lod_count(mesh),
    'triangles': triangles, 'triangle_delta': manifest['triangle_delta_from_final_max'],
    'screen_sizes': list(static.get_lod_screen_sizes(mesh)), 'collision': 'none',
    'has_vertex_colors': static.has_vertex_colors(mesh)}
if not report['mesh']['has_vertex_colors']:
    raise RuntimeError('Tea material depth/thickness masks were not imported')
report['cost'] = {'material_slots': 3, 'opaque_sections': 1, 'translucent_sections': 2,
    'additional_translucent_sections_vs_prior': 1, 'authored_texture_samples': 0,
    'scene_texture_samples': 0, 'refraction': False, 'two_sided': False,
    'expected_visible_translucent_layers': 'up to 3: outer glass, tea front/top, inner glass; rim/base locally overlap',
    'native_mobile_gpu_time': 'not measured; root must inspect native/mobile renders',
    'corrective_iteration_cost': 'same geometry/sections/overdraw; one analytic reflection lobe per translucent material, plus one tea hemisphere dot; ALU only, no additional samplers/passes',
    'lighting_tradeoff': 'bounded emissive inputs supply authored ambient/reflection appearance in an underlit translucent pass; all authored compensation remains below .44 linear, no scene illumination/bloom source intended',
    'sort_guard': 'UE 5.8 SectionIndex/MeshIdInPrimitive order: tea then glass; no scene sort priority changes'}
(OUT/'tea_import_assets.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
unreal.log('FINAL_P0_TEA_IMPORT_PASS '+json.dumps(report))
