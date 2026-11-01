"""Material-only Closure2 tea refinement at approved paths.

The root coordinator executes this in a full UE editor. No mesh reimport,
geometry edits, brass edits, level changes, lights, or previous evidence writes.
Native inputs: FinalP0Closure/12_TeaCloseup.png and 13_GlassCloseup.png.
"""
import json
import math
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT/'Saved/Validation/FinalP0Closure2/Tea'
OUT.mkdir(parents=True, exist_ok=True)
REF = '/Game/Art/V2/ReferencePolish'
api = unreal.MaterialEditingLibrary
static = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
EXPECTED_SECTIONS = ['M_Ref_Brass', 'M_Ref_Tea', 'M_Ref_Glass']
unused = {}
report = {'material_revision': 'closure2_dense_amber_meniscus_wet_glint_v2',
          'assets': [], 'new_lights': 0, 'scene_actor_changes': 0,
          'mesh_changes': 0, 'brass_changes': 0, 'authored_texture_samples': 0,
          'scene_texture_samples': 0, 'refraction': False, 'two_sided': False,
          'hq_forward_reflections': False, 'screen_space_reflections': False,
          'native_visual_review': 'pending root coordinated recapture'}


def mesh_contract():
    mesh = unreal.load_asset(REF+'/Meshes/SM_Ref_ArmuduTea')
    if not mesh:
        raise RuntimeError('Approved tea mesh missing')
    slots = mesh.get_editor_property('static_materials')
    names = [str(slot.get_editor_property('material_slot_name')) for slot in slots]
    if len(names) != 3 or set(names) != set(EXPECTED_SECTIONS):
        raise RuntimeError('Approved tea slot names changed: '+str(names))
    if static.get_lod_count(mesh) != 2:
        raise RuntimeError('Tea must retain two authored LODs')
    triangles = [mesh.get_num_triangles(lod) for lod in range(2)]
    if triangles != [4080, 2448]:
        raise RuntimeError('Tea geometry cost changed: '+str(triangles))
    sections = []
    for lod in range(2):
        if mesh.get_num_sections(lod) != 3:
            raise RuntimeError('Tea section count changed')
        order = [names[static.get_lod_material_slot(mesh, lod, section)] for section in range(3)]
        if order != EXPECTED_SECTIONS:
            raise RuntimeError('Tea/glass draw order changed: '+str(order))
        sections.append(order)
    materials = {name: slots[i].get_editor_property('material_interface').get_path_name()
                 for i, name in enumerate(names)}
    for slot_name, expected in [('M_Ref_Tea', REF+'/Materials/M_Ref_AmberTea.M_Ref_AmberTea'),
                                ('M_Ref_Glass', REF+'/Materials/M_Ref_Glass.M_Ref_Glass')]:
        if materials[slot_name] != expected:
            raise RuntimeError('Approved tea material assignment changed')
    if not static.has_vertex_colors(mesh):
        raise RuntimeError('Authored tea depth/thickness masks missing')
    box = mesh.get_bounding_box()
    dimensions = box.max-box.min
    bounds = [dimensions.x, dimensions.y, dimensions.z]
    if any(abs(a-b) > .015 for a, b in zip(bounds, [8, 8, 7.14])):
        raise RuntimeError('Tea dimensions changed: '+str(bounds))
    return {'triangles': triangles, 'slots': names, 'section_order_by_lod': sections,
            'materials': materials, 'bounds_cm': bounds,
            'screen_sizes': list(static.get_lod_screen_sizes(mesh)),
            'has_vertex_colors': True}


report['mesh_before'] = mesh_contract()


def material(name):
    mat = unreal.load_asset(REF+'/Materials/'+name)
    if not mat:
        raise RuntimeError('Approved tea material missing: '+name)
    unused[mat.get_path_name()] = list(api.get_material_expressions(mat))
    return mat


def node(mat, kind, **props):
    # Reuse compatible prior graph objects, without deleting assets/expressions.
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


def product(mat, a, output_a, b, output_b=''):
    expression = node(mat, unreal.MaterialExpressionMultiply)
    connect(a, output_a, expression, 'A')
    connect(b, output_b, expression, 'B')
    return expression


def scale_rgb(mat, mask, output, values):
    return product(mat, mask, output, rgb(mat, values))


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


def reflection_lobe(mat, direction, exponent):
    length = math.sqrt(sum(v*v for v in direction))
    reflected = node(mat, unreal.MaterialExpressionReflectionVectorWS)
    dot = node(mat, unreal.MaterialExpressionDotProduct)
    connect(reflected, '', dot, 'A')
    connect(rgb(mat, tuple(v/length for v in direction)), '', dot, 'B')
    clamp = node(mat, unreal.MaterialExpressionSaturate)
    # UE's single unnamed expression input is an empty string in the Python API.
    connect(dot, '', clamp, '')
    power = node(mat, unreal.MaterialExpressionPower, const_exponent=exponent)
    connect(clamp, '', power, 'Base')
    return power


def shader_statistics(mat):
    stats = api.get_statistics(mat)
    fields = ['num_vertex_shader_instructions', 'num_pixel_shader_instructions',
              'num_samplers', 'num_vertex_texture_samples',
              'num_pixel_texture_samples', 'num_virtual_texture_samples']
    values = {key: stats.get_editor_property(key) for key in fields}
    values['scope'] = 'current editor shader platform; not an Android device timing'
    values['compiled_counts_available'] = values['num_pixel_shader_instructions'] > 0
    return values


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
report['glass_statistics_before'] = shader_statistics(glass)
vc = node(glass, unreal.MaterialExpressionVertexColor)
fresnel = node(glass, unreal.MaterialExpressionFresnel,
               exponent=5.0, base_reflect_fraction=.02)
opacity = add(glass, scalar(glass, .026), multiply(glass, fresnel, '', .19))
opacity = add(glass, opacity, multiply(glass, vc, 'A', .15))
prop(opacity, '', glass, unreal.MaterialProperty.MP_OPACITY)
# Clear glass contributes little diffuse energy. Readability comes from the
# actual rolled rim/inner wall and a bounded neutral environmental reflection.
prop(rgb(glass, (.055, .060, .065)), '', glass, unreal.MaterialProperty.MP_BASE_COLOR)
prop(scalar(glass, .060), '', glass, unreal.MaterialProperty.MP_ROUGHNESS)
prop(scalar(glass, .45), '', glass, unreal.MaterialProperty.MP_SPECULAR)
zero = scalar(glass, 0)
prop(zero, '', glass, unreal.MaterialProperty.MP_METALLIC)
ambient = add(glass, rgb(glass, (.0045, .0050, .0055)),
              scale_rgb(glass, fresnel, '', (.20, .215, .23)))
ambient = add(glass, ambient, scale_rgb(glass, vc, 'A', (.075, .080, .085)))
glint = reflection_lobe(glass, (.632, .510, .583), 192)
ambient = add(glass, ambient, scale_rgb(glass, glint, '', (.080, .078, .073)))
prop(ambient, '', glass, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
configure_and_save(glass)
report['glass'] = {
    'base_color_linear': [.055, .060, .065],
    'opacity_range': [.0298, .366], 'roughness': .060, 'specular': .45,
    'maximum_authored_ambient_reflection_linear': [.3595, .378, .3935],
    'clear_boundary': 'unchanged Fresnel/rim thickness opacity; reduced diffuse shell whitening',
    'analytic_reflection_lobe_exponent': 192,
    'analytic_reflection_lobe_peak_linear': [.080, .078, .073]}
report['glass_statistics_after'] = shader_statistics(glass)

tea = material('M_Ref_AmberTea')
report['tea_statistics_before'] = shader_statistics(tea)
vc = node(tea, unreal.MaterialExpressionVertexColor)
body_color = lerp(tea, rgb(tea, (.130, .043, .0040)),
                  rgb(tea, (.055, .016, .0016)), vc, 'R')
surface_color = lerp(tea, rgb(tea, (.076, .025, .0032)),
                     rgb(tea, (.041, .0115, .0013)), vc, 'R')
color = lerp(tea, body_color, surface_color, vc, 'A')
prop(color, '', tea, unreal.MaterialProperty.MP_BASE_COLOR)

# Strong tea transmits little through its broad/deep bowl. Upper-wall and
# shallow meniscus transmission remain, without a sharp table-pattern overlay.
body_opacity = lerp(tea, scalar(tea, .950), scalar(tea, .979), vc, 'R')
surface_opacity = lerp(tea, scalar(tea, .980), scalar(tea, .940), vc, 'G')
opacity = lerp(tea, body_opacity, surface_opacity, vc, 'A')
fresnel = node(tea, unreal.MaterialExpressionFresnel,
               exponent=5.0, base_reflect_fraction=.02)
opacity = add(tea, opacity, multiply(tea, fresnel, '', .006))
prop(opacity, '', tea, unreal.MaterialProperty.MP_OPACITY)
roughness = lerp(tea, scalar(tea, .18), scalar(tea, .075), vc, 'A')
prop(roughness, '', tea, unreal.MaterialProperty.MP_ROUGHNESS)
specular = lerp(tea, scalar(tea, .15), scalar(tea, .23), vc, 'A')
prop(specular, '', tea, unreal.MaterialProperty.MP_SPECULAR)
zero = scalar(tea, 0)
prop(zero, '', tea, unreal.MaterialProperty.MP_METALLIC)

# Preserve warm perceived depth in this Rect-lit room without recreating the
# original black/opaque insert. Surface response is a darker amber than before.
side_ambient = lerp(tea, rgb(tea, (.130, .047, .0060)),
                    rgb(tea, (.039, .010, .0012)), vc, 'R')
top_ambient = lerp(tea, rgb(tea, (.076, .028, .0040)),
                   rgb(tea, (.041, .012, .0015)), vc, 'R')
ambient = lerp(tea, side_ambient, top_ambient, vc, 'A')
normal = node(tea, unreal.MaterialExpressionPixelNormalWS)
dot = node(tea, unreal.MaterialExpressionDotProduct)
connect(normal, '', dot, 'A')
connect(rgb(tea, (-.45, -.60, .661437828)), '', dot, 'B')
hemisphere = node(tea, unreal.MaterialExpressionSaturate)
connect(dot, '', hemisphere, '')
shade = lerp(tea, scalar(tea, .82), scalar(tea, 1), hemisphere)
ambient = product(tea, ambient, '', shade)

# Fresh Closure2 native captures retain amber depth and suppress ornament but
# the weak whole-top power384 cue looks dry. Restrict the existing reflection
# to the curved, 1.8 mm meniscus band. A restrained warm power128 glint can then
# read as a wet edge without placing a pale patch across the flat central disk.
meniscus = product(tea, vc, 'G', vc, 'A')
glint = reflection_lobe(tea, (.632, .510, .583), 128)
wet_glint = product(tea, glint, '', meniscus)
ambient = add(tea, ambient, scale_rgb(tea, wet_glint, '', (.100, .076, .037)))
ambient = add(tea, ambient, scale_rgb(tea, meniscus, '', (.016, .010, .0028)))
# A low-energy amber edge supplies thinner-path color without another shell.
side_mask = node(tea, unreal.MaterialExpressionOneMinus)
connect(vc, 'A', side_mask, '')
edge = product(tea, fresnel, '', side_mask)
ambient = add(tea, ambient, scale_rgb(tea, edge, '', (.021, .009, .0017)))
prop(ambient, '', tea, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
configure_and_save(tea)
report['tea'] = {
    'body_opacity_bounds': [.9565, .985], 'surface_opacity_bounds': [.94012, .986],
    'upper_body_background_fraction_at_normal_incidence': .04350,
    'prior_upper_body_background_fraction_at_normal_incidence': .26560,
    'body_base_color_linear_shallow_deep': [[.130, .043, .0040], [.055, .016, .0016]],
    'surface_base_color_linear_shallow_deep': [[.076, .025, .0032], [.041, .0115, .0013]],
    'body_ambient_linear_shallow_deep': [[.130, .047, .0060], [.039, .010, .0012]],
    'surface_ambient_linear_shallow_deep': [[.076, .028, .0040], [.041, .012, .0015]],
    'roughness_body_surface': [.18, .075], 'specular_body_surface': [.15, .23],
    'wet_reflection_lobe_exponent': 128,
    'wet_reflection_lobe_mask': 'G meniscus times A wet surface; zero on flat center',
    'wet_reflection_lobe_peak_linear': [.100, .076, .037],
    'first_closure2_wet_reflection_lobe_peak_linear': [.058, .039, .016],
    'prior_wet_reflection_lobe_peak_linear': [.22, .20, .145],
    'meniscus_peak_linear': [.016, .010, .0028],
    'side_edge_peak_linear': [.021, .009, .0017],
    'maximum_authored_surface_response_bound_linear': [.192, .114, .0438],
    'vertex_color_contract': 'R perceived depth, G meniscus, A wet surface',
    'geometry_retained': '0.60 mm concave meniscus, 0.25 mm wall clearance, 0.55 mm bottom clearance',
    'lighting_tradeoff': 'bounded authored ambient and one analytic lobe compensate unavailable room reflections; not physical absorption/refraction'}
report['tea_statistics_after'] = shader_statistics(tea)

report['mesh_after'] = mesh_contract()
if report['mesh_after'] != report['mesh_before']:
    raise RuntimeError('Material-only refinement changed mesh/brass contract')
report['cost'] = {'triangles': [4080, 2448], 'material_slots': 3,
    'opaque_sections': 1, 'translucent_sections': 2, 'geometry_delta': 0,
    'additional_passes': 0, 'additional_authored_texture_samples': 0,
    'analytic_lobes_per_material': 1,
    'delta': 'same overdraw/lobe count; tea adds two color lerps, one specular lerp and small Fresnel edge arithmetic vs prior pass; meniscus glint correction reuses existing G*A product without adding a node',
    'android_device_timing': 'not measured',
    'remaining_limit': 'alpha blending attenuates but does not blur/refract background; dense bowl treatment intentionally limits visible transmission'}
(OUT/'tea_import_assets.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
unreal.log('FINAL_P0_CLOSURE2_TEA_IMPORT_PASS '+json.dumps(report))
