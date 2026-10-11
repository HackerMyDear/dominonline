"""Create only the two Phase B hero walnut assets; never save existing scene/art assets.

Run in a full Unreal Editor with PythonScriptPlugin enabled. Re-running updates only
this script's named parent/instance. The existing 512px walnut remains read-only.
"""
import json
from pathlib import Path
import unreal

FOLDER = '/Game/Art/V2/PhaseB/HeroTable'
ALLOWED = {FOLDER + '/M_B_HeroWalnut', FOLDER + '/MI_B_HeroWalnut'}
api = unreal.MaterialEditingLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()
out = Path(unreal.Paths.project_saved_dir()) / 'PhaseBHeroWalnut'
out.mkdir(parents=True, exist_ok=True)


def owned(name, kind, factory):
    path = FOLDER + '/' + name
    assert path in ALLOWED
    asset = unreal.load_asset(path) or assets.create_asset(name, FOLDER, kind, factory)
    assert isinstance(asset, kind), path
    return asset


def node(kind, x, y, **properties):
    expression = api.create_material_expression(material, kind, x, y)
    for key, value in properties.items():
        expression.set_editor_property(key, value)
    return expression


def connect(source, target, input_name, output_name=''):
    assert api.connect_material_expressions(source, output_name, target, input_name)


def output(source, property_name, output_name=''):
    assert api.connect_material_property(source, output_name, property_name)


def parameter(name, value, x, y):
    return node(unreal.MaterialExpressionScalarParameter, x, y,
                parameter_name=name, default_value=value)


texture = unreal.load_asset('/Game/Art/V2/VisualGap/Textures/T_V2_GapWalnut')
assert isinstance(texture, unreal.Texture2D)
assert texture.blueprint_get_size_x() == 512 and texture.blueprint_get_size_y() == 512
material = owned('M_B_HeroWalnut', unreal.Material, unreal.MaterialFactoryNew())
# UE5.8's bulk deletion iterates the array it mutates. Delete a snapshot so
# reruns cannot retain disconnected nodes or duplicate parameter expressions.
for prop in (unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_ROUGHNESS,
             unreal.MaterialProperty.MP_SPECULAR, unreal.MaterialProperty.MP_METALLIC):
    api.disconnect_material_property(material, prop)
for expression in list(api.get_material_expressions(material)):
    api.delete_material_expression(material, expression)
assert not api.get_material_expressions(material)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
material.set_editor_property('two_sided', False)
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

# Existing smart-projected UV V follows the rails/apron/legs. Swap U/V only
# inside the shader, then scale across/along the grain; mesh UV0 stays intact.
uv = node(unreal.MaterialExpressionTextureCoordinate, -1200, -100)
u = node(unreal.MaterialExpressionComponentMask, -1020, 0, r=True, g=False, b=False, a=False)
v = node(unreal.MaterialExpressionComponentMask, -1020, -160, r=False, g=True, b=False, a=False)
connect(uv, u, '')
connect(uv, v, '')
swap = node(unreal.MaterialExpressionAppendVector, -850, -100)
connect(v, swap, 'A')
connect(u, swap, 'B')
tiling = node(unreal.MaterialExpressionVectorParameter, -850, 100,
              parameter_name='GrainTiling', default_value=unreal.LinearColor(3.0, 12.0, 0, 0))
tiling_rg = node(unreal.MaterialExpressionComponentMask, -700, 100, r=True, g=True, b=False, a=False)
connect(tiling, tiling_rg, '')
scale = node(unreal.MaterialExpressionMultiply, -650, -100)
connect(swap, scale, 'A')
connect(tiling_rg, scale, 'B')
sample = node(unreal.MaterialExpressionTextureSample, -450, -100, texture=texture)
connect(scale, sample, '')
center = parameter('GrainCenter', 0.235, -420, 180)
grain = node(unreal.MaterialExpressionSubtract, -200, 0)
connect(sample, grain, 'A', 'R')
connect(center, grain, 'B')
contrast = parameter('GrainContrast', 10.0, -200, 180)
amplitude = node(unreal.MaterialExpressionMultiply, 0, 0)
connect(grain, amplitude, 'A')
connect(contrast, amplitude, 'B')
bias = node(unreal.MaterialExpressionAdd, 180, 0, const_b=1.0)
connect(amplitude, bias, 'A')
bounded = node(unreal.MaterialExpressionClamp, 360, 0, min_default=0.65, max_default=1.35)
connect(bias, bounded, '')
tint = node(unreal.MaterialExpressionVectorParameter, 180, 180,
            parameter_name='WalnutTint', default_value=unreal.LinearColor(0.060, 0.036, 0.022, 1))
base = node(unreal.MaterialExpressionMultiply, 560, 0)
connect(bounded, base, 'A')
connect(tint, base, 'B', 'RGB')
output(base, unreal.MaterialProperty.MP_BASE_COLOR)

# Same sample drives a small inverse roughness variation; no normal, emissive,
# metallic response, extra texture, per-frame work or full-precision override.
rough_variation = parameter('RoughnessVariation', -1.5, -200, 430)
rough_delta = node(unreal.MaterialExpressionMultiply, 0, 350)
connect(grain, rough_delta, 'A')
connect(rough_variation, rough_delta, 'B')
rough_base = parameter('Roughness', 0.58, 0, 530)
rough = node(unreal.MaterialExpressionAdd, 180, 350)
connect(rough_delta, rough, 'A')
connect(rough_base, rough, 'B')
rough_bounds = node(unreal.MaterialExpressionClamp, 360, 350, min_default=0.45, max_default=0.65)
connect(rough, rough_bounds, '')
output(rough_bounds, unreal.MaterialProperty.MP_ROUGHNESS)
spec = parameter('Specular', 0.25, 360, 550)
output(spec, unreal.MaterialProperty.MP_SPECULAR)
metal = node(unreal.MaterialExpressionConstant, 560, 650, r=0)
output(metal, unreal.MaterialProperty.MP_METALLIC)
errors = api.recompile_material(material)
assert not errors, errors

instance = owned('MI_B_HeroWalnut', unreal.MaterialInstanceConstant,
                 unreal.MaterialInstanceConstantFactoryNew())
api.set_material_instance_parent(instance, material)
for name, value in {'GrainCenter':0.235, 'GrainContrast':10.0, 'Roughness':0.58,
                    'RoughnessVariation':-1.5, 'Specular':0.25}.items():
    # UE5.8's setter returns false even after updating; verify the effective value.
    api.set_material_instance_scalar_parameter_value(instance, name, value)
    assert abs(api.get_material_instance_scalar_parameter_value(instance, name) - value) < 0.0001
api.set_material_instance_vector_parameter_value(instance, 'WalnutTint', unreal.LinearColor(0.060,0.036,0.022,1))
api.set_material_instance_vector_parameter_value(instance, 'GrainTiling', unreal.LinearColor(3.0,12.0,0,0))
api.update_material_instance(instance)
for name, expected in {'WalnutTint':(0.060,0.036,0.022,1), 'GrainTiling':(3,12,0,0)}.items():
    actual = api.get_material_instance_vector_parameter_value(instance, name)
    assert all(abs(a-b) < 0.0001 for a,b in zip((actual.r,actual.g,actual.b,actual.a), expected))
for asset in (material, instance):
    assert asset.get_path_name().split('.')[0] in ALLOWED
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)

mesh = unreal.load_asset('/Game/Art/V2/Furniture/SM_V2_DominoTable_Hero')
slots = [str(s.material_slot_name) for s in mesh.get_editor_property('static_materials')]
assert slots == ['M_V2_TableWood', 'M_V2_TableFelt'], slots
def statistics(asset):
    stats = {}
    try:
        values = api.get_statistics(asset)
        for key in ('num_vertex_shader_instructions','num_pixel_shader_instructions',
                    'num_samplers','num_vertex_texture_samples','num_pixel_texture_samples',
                    'num_virtual_texture_samples','num_uv_scalars','num_interpolator_scalars'):
            stats[key] = values.get_editor_property(key)
    except Exception as error:
        stats['unavailable'] = str(error)
    return stats
expressions = list(api.get_material_expressions(material))
sample_count = sum(isinstance(n, unreal.MaterialExpressionTextureSample) for n in expressions)
assert sample_count == 1 and len(expressions) == 23
report = {'saved_assets':sorted(ALLOWED), 'source_texture':texture.get_path_name(),
          'texture_sample_nodes':sample_count, 'wood_slot':slots[0], 'felt_slot':slots[1],
          'graph_nodes':len(expressions),
          'desktop_statistics':statistics(material),
          'desktop_original_instance_statistics':statistics(unreal.load_asset('/Game/Art/V2/Materials/Instances/MI_V2_TableWood')),
          'statistics_scope':'Current editor RHI; not Android/device performance',
          'mobile_float_precision':str(material.get_editor_property('float_precision_mode')),
          'scalar_parameters':str(instance.get_editor_property('scalar_parameter_values')),
          'vector_parameters':str(instance.get_editor_property('vector_parameter_values'))}
(out/'MaterialImplementation.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('PHASE_B_HERO_WALNUT_READY')
unreal.SystemLibrary.quit_editor()
