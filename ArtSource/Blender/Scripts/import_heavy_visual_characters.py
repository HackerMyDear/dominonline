"""Coordinated full-Unreal-Editor import of the targeted character derivative.

Do not execute in a game-mode/Slate-free bridge. Existing animations, skeleton,
original libraries and maps are untouched. This script owns character assets only.
"""
import unreal
import json
from pathlib import Path

ROOT = Path(unreal.Paths.project_dir())
SOURCE = ROOT / 'ArtSource/Blender/Exports/Characters/HeavyVisualPass'
OUT = ROOT / 'Saved/Validation/HeavyVisualPass'
OUT.mkdir(parents=True, exist_ok=True)
CHAR = '/Game/Art/V2/Characters/MainOpponents'
api = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {'assets': [], 'variants': [], 'new_grooms': 0, 'skin_subsurface': False,
          'animations_changed': False, 'new_skeleton_bones': 0, 'hair_blend_mode': 'opaque'}
expressions = {}


def texture(name, size, data=False):
    task = unreal.AssetImportTask()
    task.filename = str(SOURCE / (name + '.png'))
    task.destination_path = CHAR + '/Textures'
    task.destination_name = name
    task.automated, task.replace_existing, task.save = True, True, True
    tools.import_asset_tasks([task])
    obj = unreal.load_asset(CHAR + '/Textures/' + name)
    if not obj:
        raise RuntimeError('Missing heavy texture ' + name)
    obj.set_editor_property('max_texture_size', size)
    obj.set_editor_property('srgb', not data)
    obj.set_editor_property('never_stream', False)
    if data:
        obj.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_DEFAULT)
    unreal.EditorAssetLibrary.save_loaded_asset(obj)
    report['assets'].append(obj.get_path_name())
    return obj


def material(name):
    mat = unreal.load_asset(CHAR + '/Materials/' + name)
    if not mat:
        raise RuntimeError('Existing identity material required ' + name)
    # UE 5.8 can assert while deleting expressions still held by Python wrappers.
    # Reuse one pool entry per required node; surplus old nodes stay disconnected.
    expressions[mat.get_path_name()] = list(api.get_material_expressions(mat))
    return mat


def node(mat, kind, **properties):
    pool = expressions[mat.get_path_name()]
    obj = next((expression for expression in pool if isinstance(expression, kind)), None)
    if obj is None:
        obj = api.create_material_expression(mat, kind)
    else:
        pool.remove(obj)
    for key, value in properties.items():
        obj.set_editor_property(key, value)
    return obj


def connect(source, output, target, input_name):
    if not api.connect_material_expressions(source, output, target, input_name):
        raise RuntimeError('Heavy material connection failed: '
            + source.get_class().get_name() + ' output=' + repr(output)
            + ' -> ' + target.get_class().get_name() + ' input=' + repr(input_name))


def prop(source, output, mat, property_name):
    if not api.connect_material_property(source, output, property_name):
        raise RuntimeError('Heavy material property failed: '
            + source.get_class().get_name() + ' output=' + repr(output)
            + ' -> ' + mat.get_path_name() + ' property=' + str(property_name))


def constant(mat, value):
    return node(mat, unreal.MaterialExpressionConstant, r=value)


def vector(mat, x, y, z):
    return node(mat, unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(x, y, z, 1))


def parameter(mat):
    return node(mat, unreal.MaterialExpressionVectorParameter, parameter_name='Color',
                default_value=unreal.LinearColor(1, 1, 1, 1))


def binary(mat, kind, a, a_output, b, b_output):
    result = node(mat, kind)
    connect(a, a_output, result, 'A')
    connect(b, b_output, result, 'B')
    return result


def sample(mat, tex, uv=0, normal=False):
    coordinate = node(mat, unreal.MaterialExpressionTextureCoordinate, coordinate_index=uv)
    result = node(mat, unreal.MaterialExpressionTextureSample, texture=tex)
    result.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal
        else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if tex.get_editor_property('srgb')
        else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    connect(coordinate, '', result, '')
    return result


def save(mat):
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property('two_sided', False)
    api.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    api.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    report['assets'].append(mat.get_path_name())


response = texture('T_Heavy_SkinResponse', 512, True)
hair_response = texture('T_Heavy_HairResponse', 256, True)
eye_texture = texture('T_Heavy_Eyes', 512)
source_normal = unreal.load_asset(CHAR + '/Textures/T_V2_OpponentNormalAtlas')
if not source_normal:
    raise RuntimeError('Existing approved source normal is required')

skin_mats = {}
for kind in ('Young', 'Mature', 'Elder'):
    tex = unreal.load_asset(CHAR + '/Textures/T_V2_' + kind + '_Skin')
    mat = material('M_V2_Identity_' + kind + '_Skin')
    albedo, packed = sample(mat, tex, 1), sample(mat, response, 1)
    vertex = node(mat, unreal.MaterialExpressionVertexColor)
    clean = vector(mat, .52, .28, .18)
    neck = node(mat, unreal.MaterialExpressionLinearInterpolate)
    connect(albedo, 'RGB', neck, 'A')
    connect(clean, '', neck, 'B')
    connect(vertex, 'A', neck, 'Alpha')
    colour = binary(mat, unreal.MaterialExpressionMultiply, neck, '', vertex, '')
    colour = binary(mat, unreal.MaterialExpressionMultiply, colour, '', parameter(mat), 'RGB')
    colour = binary(mat, unreal.MaterialExpressionMultiply, colour, '', packed, 'A')
    prop(colour, '', mat, unreal.MaterialProperty.MP_BASE_COLOR)
    prop(packed, 'R', mat, unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(mat, .24), '', mat, unreal.MaterialProperty.MP_SPECULAR)

    normal = sample(mat, source_normal, 1, True)
    soft = node(mat, unreal.MaterialExpressionLinearInterpolate)
    connect(vector(mat, 0, 0, 1), '', soft, 'A')
    connect(normal, 'RGB', soft, 'B')
    connect(constant(mat, .44), '', soft, 'Alpha')
    xy = binary(mat, unreal.MaterialExpressionAppendVector, packed, 'G', packed, 'B')
    pore_xy = node(mat, unreal.MaterialExpressionConstantBiasScale, bias=-.5, scale=.32)
    connect(xy, '', pore_xy, '')
    pore = binary(mat, unreal.MaterialExpressionAppendVector, pore_xy, '', constant(mat, 0), '')
    combined = binary(mat, unreal.MaterialExpressionAdd, soft, '', pore, '')
    normalized = node(mat, unreal.MaterialExpressionNormalize)
    connect(combined, '', normalized, '')
    exposed = node(mat, unreal.MaterialExpressionLinearInterpolate)
    connect(normalized, '', exposed, 'A')
    connect(vector(mat, 0, 0, 1), '', exposed, 'B')
    connect(vertex, 'A', exposed, 'Alpha')
    prop(exposed, '', mat, unreal.MaterialProperty.MP_NORMAL)
    save(mat)
    skin_mats[kind] = mat

hair = material('M_V2_Identity_Hair')
vertex = node(hair, unreal.MaterialExpressionVertexColor)
packed = sample(hair, hair_response)
colour = binary(hair, unreal.MaterialExpressionMultiply, vertex, '', parameter(hair), 'RGB')
colour = binary(hair, unreal.MaterialExpressionMultiply, colour, '', packed, 'R')
prop(colour, '', hair, unreal.MaterialProperty.MP_BASE_COLOR)
prop(packed, 'G', hair, unreal.MaterialProperty.MP_ROUGHNESS)
prop(constant(hair, .20), '', hair, unreal.MaterialProperty.MP_SPECULAR)
save(hair)

eyes = material('M_V2_Identity_Eyes')
albedo = sample(eyes, eye_texture)
colour = binary(eyes, unreal.MaterialExpressionMultiply, albedo, 'RGB', parameter(eyes), 'RGB')
prop(colour, '', eyes, unreal.MaterialProperty.MP_BASE_COLOR)
prop(constant(eyes, .27), '', eyes, unreal.MaterialProperty.MP_ROUGHNESS)
prop(constant(eyes, .30), '', eyes, unreal.MaterialProperty.MP_SPECULAR)
save(eyes)

skeleton = unreal.load_asset(CHAR + '/Skeletons/SKEL_V2_CartoonGameMan')
lod = unreal.load_asset(CHAR + '/Meshes/LOD_V2_Identity')
skeletal = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
if not skeleton or not lod:
    raise RuntimeError('Existing identity skeleton/LOD settings required')
shared = {'M_Stage5_Hair': hair, 'M_Stage5_Eyes': eyes,
          'M_Stage5_Upper': unreal.load_asset(CHAR + '/Materials/M_V2_Identity_Upper'),
          'M_Stage5_Lower': unreal.load_asset(CHAR + '/Materials/M_V2_Identity_Lower')}
for kind in ('Young', 'Mature', 'Elder'):
    task = unreal.AssetImportTask()
    task.filename = str(SOURCE / f'SK_V2_Seated_{kind}.fbx')
    task.destination_path = CHAR + '/Meshes'
    task.destination_name = 'SK_V2_Seated_' + kind
    task.automated, task.save, task.replace_existing = True, True, True
    options = unreal.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    options.import_as_skeletal, options.import_mesh = True, True
    options.import_materials, options.import_textures, options.import_animations = False, False, False
    options.create_physics_asset, options.skeleton = False, skeleton
    options.skeletal_mesh_import_data = unreal.FbxSkeletalMeshImportData()
    options.skeletal_mesh_import_data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    options.skeletal_mesh_import_data.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
    task.options = options
    tools.import_asset_tasks([task])
    mesh = unreal.load_asset(CHAR + '/Meshes/' + task.destination_name)
    if not mesh or mesh.get_editor_property('skeleton') != skeleton:
        raise RuntimeError('Heavy identity skeleton compatibility ' + kind)
    slots = list(mesh.get_editor_property('materials'))
    materials = dict(shared, M_Stage5_Skin=skin_mats[kind])
    for slot in slots:
        name = str(slot.get_editor_property('material_slot_name'))
        if name not in materials:
            raise RuntimeError('Unexpected heavy slot ' + name)
        slot.set_editor_property('material_interface', materials[name])
    if len(slots) != 5:
        raise RuntimeError('Five opaque identity slots required')
    mesh.set_editor_property('materials', slots)
    mesh.set_editor_property('lod_settings', lod)
    if not skeletal.regenerate_lod(mesh, 2, True, True):
        raise RuntimeError('Heavy identity LOD generation ' + kind)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    report['assets'].append(mesh.get_path_name())
    report['variants'].append({'identity': kind, 'mesh': mesh.get_path_name(),
        'lod_count': skeletal.get_lod_count(mesh),
        'lod_vertices': [skeletal.get_num_verts(mesh, i) for i in range(skeletal.get_lod_count(mesh))],
        'slots': [str(slot.get_editor_property('material_slot_name')) for slot in slots]})

report['assets'] = list(dict.fromkeys(report['assets']))
(OUT / 'heavy_character_import_assets.json').write_text(json.dumps(report, indent=2))
unreal.log('HEAVY_VISUAL_CHARACTERS_IMPORT_PASS ' + json.dumps(report))
