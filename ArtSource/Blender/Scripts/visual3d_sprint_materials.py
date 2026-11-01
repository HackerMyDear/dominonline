"""Scoped, repeatable Visual3D material pass; run with UE editor Python.

Preserves all mesh/animation/UV data. Only the listed art materials are saved.
Original packages are copied to Saved/Visual3D_Sprint/ArtBaseline before writes.
"""
import json
import shutil
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
OUT = ROOT / 'Saved/Visual3D_Sprint'
OUT.mkdir(parents=True, exist_ok=True)
API = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
FOLDER = '/Game/Art/V2/Visual3DSprint'
changed = []


def backup(path):
    file = ROOT / 'Content' / (path.removeprefix('/Game/') + '.uasset')
    target = OUT / 'ArtBaseline' / file.relative_to(ROOT / 'Content')
    if file.exists() and not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(file, target)


def material(path):
    backup(path)
    result = unreal.load_asset(path)
    if not result:
        folder, name = path.rsplit('/', 1)
        result = TOOLS.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    assert result, path
    return result


def node(mat, kind, tag, **props):
    result = next((e for e in API.get_material_expressions(mat)
                   if e.get_editor_property('desc') == 'Visual3D:' + tag), None)
    if result is None:
        result = API.create_material_expression(mat, kind)
        result.set_editor_property('desc', 'Visual3D:' + tag)
    for key, value in props.items():
        result.set_editor_property(key, value)
    return result


def connect(source, output, target, name):
    assert API.connect_material_expressions(source, output, target, name), name


def prop(source, output, mat, field):
    assert API.connect_material_property(source, output, field), str(field)


def scalar(mat, name, value):
    return node(mat, unreal.MaterialExpressionScalarParameter, name,
                parameter_name=name, default_value=value)


def custom(mat, name, code, output_type, inputs):
    result = node(mat, unreal.MaterialExpressionCustom, name, code=code, output_type=output_type)
    fields = []
    for key, _, _ in inputs:
        field = unreal.CustomInput()
        field.set_editor_property('input_name', key)
        fields.append(field)
    result.set_editor_property('inputs', fields)
    for key, source, output in inputs:
        connect(source, output, result, key)
    return result


def save(mat, skeletal=False, instanced=False):
    if skeletal:
        API.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    if instanced:
        API.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    API.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat), mat.get_path_name()
    changed.append(mat.get_path_name())


# Preserve the artist's skin atlas, vertex colour, neck mask and pore normals.
# Expose the roughness/specular controls that the runtime already attempts to set.
for identity in ('Young', 'Mature', 'Elder'):
    mat = material('/Game/Art/V2/FinalP0Closure2/Characters/Materials/M_P0_' + identity + '_Skin')
    # A seated mobile frame meters mostly dark felt; its smaller face highlights
    # need headroom that close-up metering alone cannot verify. Keep desktop
    # colour intact while reserving that headroom explicitly for ES3.1.
    base = API.get_material_property_input_node(mat, unreal.MaterialProperty.MP_BASE_COLOR)
    shoulder = node(mat, unreal.MaterialExpressionMultiply, 'SkinMobileShoulder')
    if base != shoulder:
        output = API.get_material_property_input_node_output_name(mat, unreal.MaterialProperty.MP_BASE_COLOR)
        connect(base, output, shoulder, 'A')
    quality = node(mat, unreal.MaterialExpressionFeatureLevelSwitch, 'SkinFeatureLevel')
    one = node(mat, unreal.MaterialExpressionConstant, 'SkinDesktopGain', r=1.)
    mobile = node(mat, unreal.MaterialExpressionConstant, 'SkinMobileGain', r=.70)
    connect(one, '', quality, 'Default')
    connect(mobile, '', quality, 'ES3_1')
    connect(quality, '', shoulder, 'B')
    prop(shoulder, '', mat, unreal.MaterialProperty.MP_BASE_COLOR)
    current = API.get_material_property_input_node(mat, unreal.MaterialProperty.MP_ROUGHNESS)
    rough = scalar(mat, 'Roughness', .84)
    maximum = node(mat, unreal.MaterialExpressionMax, 'SkinRoughnessFloor')
    if current != maximum:
        output = API.get_material_property_input_node_output_name(mat, unreal.MaterialProperty.MP_ROUGHNESS)
        connect(current, output, maximum, 'A')
    connect(rough, '', maximum, 'B')
    prop(maximum, '', mat, unreal.MaterialProperty.MP_ROUGHNESS)
    prop(scalar(mat, 'Specular', .10), '', mat, unreal.MaterialProperty.MP_SPECULAR)
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_SUBSURFACE)
    warmth = node(mat, unreal.MaterialExpressionConstant3Vector, 'SubsurfaceWarmth',
                  constant=unreal.LinearColor(.35, .105, .055, 1))
    prop(warmth, '', mat, unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    prop(scalar(mat, 'SubsurfaceOpacity', .65), '', mat, unreal.MaterialProperty.MP_OPACITY)
    save(mat, skeletal=True)

# The imported pack encodes white body / black pip islands in UV.x. Selecting
# those authored regions directly removes palette mip bleeding without moving
# a single pip or changing any of the 28 ordered mesh faces.
pack = material('/Game/Art/V2/Domino/PackRev1/M_DominoPackPalette')
uv = node(pack, unreal.MaterialExpressionTextureCoordinate, 'PackUV')
tint = next(e for e in API.get_material_expressions(pack)
            if isinstance(e, unreal.MaterialExpressionVectorParameter)
            and str(e.get_editor_property('parameter_name')) == 'Tint')
colour = custom(pack, 'StablePackColours',
    'return lerp(float3(.72,.68,.57)*Tint, float3(.004,.003,.002), step(.5,UV.x));',
    unreal.CustomMaterialOutputType.CMOT_FLOAT3, [('UV', uv, ''), ('Tint', tint, 'RGB')])
prop(colour, '', pack, unreal.MaterialProperty.MP_BASE_COLOR)
prop(scalar(pack, 'Roughness', .88), '', pack, unreal.MaterialProperty.MP_ROUGHNESS)
prop(scalar(pack, 'Specular', .08), '', pack, unreal.MaterialProperty.MP_SPECULAR)
save(pack, instanced=True)

# The procedural fallback's far-view six-pattern displacement also inherits
# the larger placed-tile scale. Reserve its full radius instead of clamping it.
adaptive_path = '/Game/Art/V2/Materials/M_V2_PipInkAdaptiveSix'
adaptive = unreal.load_asset(adaptive_path)
if adaptive:
    backup(adaptive_path)
    adaptive.set_editor_property('max_world_position_offset_displacement', 4.25)
    save(adaptive)

# Keep the existing patterned weave and material binding used by both cameras.
felt = material('/Game/Art/V2/Materials/M_V2_HeroFelt')
for expr in API.get_material_expressions(felt):
    if isinstance(expr, unreal.MaterialExpressionVectorParameter) and str(expr.get_editor_property('parameter_name')) == 'Color':
        expr.set_editor_property('default_value', unreal.LinearColor(.0045, .038, .016, 1))
        break
base = API.get_material_property_input_node(felt, unreal.MaterialProperty.MP_BASE_COLOR)
vignette = node(felt, unreal.MaterialExpressionMultiply, 'FeltVignette')
if base != vignette:
    output = API.get_material_property_input_node_output_name(felt, unreal.MaterialProperty.MP_BASE_COLOR)
    connect(base, output, vignette, 'A')
local = next(e for e in API.get_material_expressions(felt)
             if isinstance(e, unreal.MaterialExpressionTransformPosition))
edge = custom(felt, 'FeltEdge',
    'float2 p=abs(P.xy)/49.; float e=saturate((max(p.x,p.y)-.4)/.6); return lerp(1.,.74,e*e);',
    unreal.CustomMaterialOutputType.CMOT_FLOAT1, [('P', local, '')])
connect(edge, '', vignette, 'B')
prop(vignette, '', felt, unreal.MaterialProperty.MP_BASE_COLOR)
save(felt)
instance = unreal.load_asset('/Game/Art/V2/Materials/Instances/MI_V2_TableFelt')
backup('/Game/Art/V2/Materials/Instances/MI_V2_TableFelt')
API.set_material_instance_vector_parameter_value(instance, 'Color', unreal.LinearColor(.0045, .038, .016, 1))
API.update_material_instance(instance)
assert unreal.EditorAssetLibrary.save_loaded_asset(instance)
changed.append(instance.get_path_name())

# Small translucent black lobes provide contact on both desktop and shadowless
# ES3.1. One cheap plane per placed tile; hands/previews never draw this plane.
shadow = material(FOLDER + '/M_V3D_TileContact')
shadow.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
shadow.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
shadow.set_editor_property('two_sided', True)
uv = node(shadow, unreal.MaterialExpressionTextureCoordinate, 'ContactUV')
falloff = custom(shadow, 'ContactFalloff',
    'float2 p=abs(UV*2.-1.); float2 d=saturate((1.-p)/.28); return .30*d.x*d.y;',
    unreal.CustomMaterialOutputType.CMOT_FLOAT1, [('UV', uv, '')])
black = node(shadow, unreal.MaterialExpressionConstant3Vector, 'ContactBlack',
             constant=unreal.LinearColor(0, 0, 0, 1))
prop(black, '', shadow, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
prop(falloff, '', shadow, unreal.MaterialProperty.MP_OPACITY)
save(shadow)

back = material(FOLDER + '/M_V3D_TileBack')
normal = node(back, unreal.MaterialExpressionVertexNormalWS, 'BackNormal')
local_normal = node(back, unreal.MaterialExpressionTransform, 'BackInstanceNormal',
    transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
    transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_INSTANCE)
connect(normal, '', local_normal, '')
colour = custom(back, 'BackIvoryRim',
    'return lerp(float3(.52,.46,.34),float3(.008,.029,.016),saturate((abs(N.z)-.55)/.35));',
    unreal.CustomMaterialOutputType.CMOT_FLOAT3, [('N', local_normal, '')])
prop(colour, '', back, unreal.MaterialProperty.MP_BASE_COLOR)
prop(scalar(back, 'Roughness', .8), '', back, unreal.MaterialProperty.MP_ROUGHNESS)
prop(scalar(back, 'Specular', .1), '', back, unreal.MaterialProperty.MP_SPECULAR)
save(back, instanced=True)

(OUT / 'materials.json').write_text(json.dumps({'saved': changed,
    'physicalAndroid': 'UNTESTED', 'meshAndUVChanges': False,
    'skin': 'Existing atlas and pores, matte floor with warm subsurface; mobile runtime tint fallback',
    'pips': 'Authored UV islands, constant colours, no palette mip sampling'}, indent=2), encoding='utf-8')
unreal.log('VISUAL3D_MATERIALS_SAVED ' + json.dumps(changed))
