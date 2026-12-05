"""Import the Yeni il 2027 cafe decor and shekerbura (ArtSource/Blender/Exports/NewYear) with mobile materials.

Run after create_new_year_props.py:
  UnrealEditor-Cmd Dominonline.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Saves only packages under /Game/Art/V2/Seasonal/NewYear (always cooked with /Game/Art/V2).
Result: Saved/NewYearDecor/ImportResult.json
"""
import json
import traceback
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
FOLDER = '/Game/Art/V2/Seasonal/NewYear'
EXPORTS = ROOT / 'ArtSource/Blender/Exports/NewYear'
OUT = ROOT / 'Saved/NewYearDecor'
VERTEX_COLOR = '/Game/Art/V2/TableProps/M_TP_VertexColor'
assets = unreal.AssetToolsHelpers.get_asset_tools()
api = unreal.MaterialEditingLibrary
P = unreal.MaterialProperty


def expr(material, kind, x, y, **properties):
    node = api.create_material_expression(material, kind, x, y)
    for name, value in properties.items():
        node.set_editor_property(name, value)
    return node


def link(source, target, pin, output=''):
    assert api.connect_material_expressions(source, output, target, pin), (source, target, pin)


def out(node, prop, output=''):
    assert api.connect_material_property(node, output, prop), prop


def const3(material, x, y, rgb):
    return expr(material, unreal.MaterialExpressionConstant3Vector, x, y, constant=unreal.LinearColor(*rgb, 1.0))


def new_material(name, blend=unreal.BlendMode.BLEND_OPAQUE, unlit=False, two_sided=False):
    path = FOLDER + '/Materials/' + name
    mat = unreal.load_asset(path) or assets.create_asset(name, FOLDER + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
    api.delete_all_material_expressions(mat)
    mat.set_editor_property('blend_mode', blend)
    mat.set_editor_property('shading_model',
                            unreal.MaterialShadingModel.MSM_UNLIT if unlit else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property('two_sided', two_sided)
    return mat


def finish(mat):
    api.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


def import_texture(name, kind):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = str(EXPORTS / (name + '.png')), FOLDER + '/Textures', name
    task.automated, task.save, task.replace_existing = True, False, True
    assets.import_asset_tasks([task])
    tex = unreal.load_asset(FOLDER + '/Textures/' + name)
    assert tex, 'texture import failed: ' + name
    if kind == 'normal':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property('srgb', False)
    elif kind == 'linear':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property('srgb', False)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return tex


def prop_textures(prefix):
    return {'Base': import_texture(prefix + '_D', 'color'), 'Normal': import_texture(prefix + '_N', 'normal'),
            'MR': import_texture(prefix + '_MR', 'linear')}


def prop_master(defaults):
    """Textured Rodin props: base colour, DirectX normal, roughness from the glTF MR green channel. No metal (ES3.1)."""
    mat = new_material('M_NY_PropLit')
    base = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, -200, parameter_name='Base',
                texture=defaults['Base'])
    normal = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, 50, parameter_name='Normal',
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, texture=defaults['Normal'])
    mr = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, 300, parameter_name='MR',
              sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, texture=defaults['MR'])
    out(base, P.MP_BASE_COLOR, 'RGB')
    out(normal, P.MP_NORMAL, 'RGB')
    out(mr, P.MP_ROUGHNESS, 'G')
    return finish(mat)


def prop_instance(name, master, textures):
    path = FOLDER + '/Materials/' + name
    mi = unreal.load_asset(path) or assets.create_asset(name, FOLDER + '/Materials', unreal.MaterialInstanceConstant,
                                                        unreal.MaterialInstanceConstantFactoryNew())
    api.set_material_instance_parent(mi, master)
    for parameter, texture in textures.items():
        api.set_material_instance_texture_parameter_value(mi, parameter, texture)
    unreal.EditorAssetLibrary.save_loaded_asset(mi)
    return mi


def glass():
    """Thin clear glass: almost invisible face-on, a cool rim at grazing angles so the house reads through it."""
    mat = new_material('M_NY_Glass', unreal.BlendMode.BLEND_TRANSLUCENT)
    out(const3(mat, -400, -200, (0.78, 0.88, 1.0)), P.MP_BASE_COLOR)
    out(expr(mat, unreal.MaterialExpressionConstant, -400, 0, r=0.06), P.MP_ROUGHNESS)
    out(expr(mat, unreal.MaterialExpressionConstant, -400, 80, r=0.9), P.MP_SPECULAR)
    fres = expr(mat, unreal.MaterialExpressionFresnel, -600, 200, exponent=3.0, base_reflect_fraction=0.04)
    opacity = expr(mat, unreal.MaterialExpressionLinearInterpolate, -300, 200)
    link(expr(mat, unreal.MaterialExpressionConstant, -600, 320, r=0.1), opacity, 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -600, 380, r=0.55), opacity, 'B')
    link(fres, opacity, 'Alpha')
    out(opacity, P.MP_OPACITY)
    return finish(mat)


def plate():
    mat = new_material('M_NY_Plate')
    out(const3(mat, -400, -100, (0.80, 0.76, 0.68)), P.MP_BASE_COLOR)
    out(expr(mat, unreal.MaterialExpressionConstant, -400, 50, r=0.3), P.MP_ROUGHNESS)
    return finish(mat)


def bulbs():
    """Unlit twinkling bulb: Colour x Intensity x (0.5..1 sine, phase from PerInstanceRandom). One ISM per colour."""
    mat = new_material('M_NY_Bulb', unlit=True)
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    colour = expr(mat, unreal.MaterialExpressionVectorParameter, -900, -200, parameter_name='Color',
                  default_value=unreal.LinearColor(1.0, 0.6, 0.15, 1.0))
    intensity = expr(mat, unreal.MaterialExpressionScalarParameter, -900, -40, parameter_name='Intensity', default_value=1.0)
    time = expr(mat, unreal.MaterialExpressionTime, -1100, 100)
    speed = expr(mat, unreal.MaterialExpressionMultiply, -950, 100)
    link(time, speed, 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -1100, 180, r=1.6), speed, 'B')
    phase = expr(mat, unreal.MaterialExpressionMultiply, -950, 240)
    link(expr(mat, unreal.MaterialExpressionPerInstanceRandom, -1100, 260), phase, 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -1100, 340, r=6.283), phase, 'B')
    angle = expr(mat, unreal.MaterialExpressionAdd, -800, 160)
    link(speed, angle, 'A')
    link(phase, angle, 'B')
    sine = expr(mat, unreal.MaterialExpressionSine, -680, 160, period=6.283)
    link(angle, sine, '')
    twinkle = expr(mat, unreal.MaterialExpressionLinearInterpolate, -540, 160)
    link(expr(mat, unreal.MaterialExpressionConstant, -680, 260, r=0.5), twinkle, 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -680, 320, r=1.0), twinkle, 'B')
    half = expr(mat, unreal.MaterialExpressionMultiply, -600, 400)
    biased = expr(mat, unreal.MaterialExpressionAdd, -720, 400)
    link(sine, biased, 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -860, 440, r=1.0), biased, 'B')
    link(biased, half, 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -720, 480, r=0.5), half, 'B')
    link(half, twinkle, 'Alpha')
    lit = expr(mat, unreal.MaterialExpressionMultiply, -400, -100)
    link(colour, lit, 'A')
    link(intensity, lit, 'B')
    final = expr(mat, unreal.MaterialExpressionMultiply, -250, 0)
    link(lit, final, 'A')
    link(twinkle, final, 'B')
    out(final, P.MP_EMISSIVE_COLOR)
    finish(mat)
    made = {}
    for name, rgb in (('Gold', (1.0, 0.62, 0.16)), ('Red', (1.0, 0.08, 0.05)), ('Green', (0.15, 1.0, 0.25)),
                      ('Blue', (0.2, 0.45, 1.0))):
        path = FOLDER + '/Materials/MI_NY_Bulb_' + name
        mi = unreal.load_asset(path) or assets.create_asset('MI_NY_Bulb_' + name, FOLDER + '/Materials',
                                                            unreal.MaterialInstanceConstant,
                                                            unreal.MaterialInstanceConstantFactoryNew())
        api.set_material_instance_parent(mi, mat)
        api.set_material_instance_vector_parameter_value(mi, 'Color', unreal.LinearColor(*rgb, 1.0))
        unreal.EditorAssetLibrary.save_loaded_asset(mi)
        made[name] = mi
    return made


def window_snow(flakes):
    """Unlit night sky with two panning snow layers (falling = negative V speed)."""
    mat = new_material('M_NY_WindowSnow', unlit=True, two_sided=True)
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    sky = expr(mat, unreal.MaterialExpressionLinearInterpolate, -500, -250)
    link(const3(mat, -800, -320, (0.006, 0.012, 0.032)), sky, 'A')
    link(const3(mat, -800, -240, (0.03, 0.05, 0.09)), sky, 'B')
    vmask = expr(mat, unreal.MaterialExpressionComponentMask, -900, -150, r=False, g=True, b=False, a=False)
    link(uv, vmask, '')
    link(vmask, sky, 'Alpha')
    layers = []
    for i, (tiling, speed_x, speed_y, weight) in enumerate(((1.0, 0.012, -0.07, 0.9), (1.9, -0.01, -0.12, 0.55))):
        scaled = expr(mat, unreal.MaterialExpressionMultiply, -1050, 120 + i * 200)
        link(uv, scaled, 'A')
        link(expr(mat, unreal.MaterialExpressionConstant, -1200, 180 + i * 200, r=tiling), scaled, 'B')
        pan = expr(mat, unreal.MaterialExpressionPanner, -900, 120 + i * 200, speed_x=speed_x, speed_y=speed_y)
        link(scaled, pan, 'Coordinate')
        sample = expr(mat, unreal.MaterialExpressionTextureSample, -700, 120 + i * 200, texture=flakes)
        link(pan, sample, 'UVs')
        weighted = expr(mat, unreal.MaterialExpressionMultiply, -500, 120 + i * 200)
        link(sample, weighted, 'A', 'A')
        link(expr(mat, unreal.MaterialExpressionConstant, -700, 260 + i * 200, r=weight), weighted, 'B')
        layers.append(weighted)
    flakes_sum = expr(mat, unreal.MaterialExpressionAdd, -350, 200)
    link(layers[0], flakes_sum, 'A')
    link(layers[1], flakes_sum, 'B')
    flake_colour = expr(mat, unreal.MaterialExpressionMultiply, -220, 120)
    link(const3(mat, -400, 60, (0.85, 0.9, 1.0)), flake_colour, 'A')
    link(flakes_sum, flake_colour, 'B')
    final = expr(mat, unreal.MaterialExpressionAdd, -100, 0)
    link(sky, final, 'A')
    link(flake_colour, final, 'B')
    out(final, P.MP_EMISSIVE_COLOR)
    return finish(mat)


def frost(texture):
    mat = new_material('M_NY_Frost', unreal.BlendMode.BLEND_TRANSLUCENT, unlit=True, two_sided=True)
    out(const3(mat, -400, -100, (0.55, 0.66, 0.78)), P.MP_EMISSIVE_COLOR)
    sample = expr(mat, unreal.MaterialExpressionTextureSample, -600, 100, texture=texture)
    scaled = expr(mat, unreal.MaterialExpressionMultiply, -300, 100)
    link(sample, scaled, 'A', 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -500, 250, r=0.85), scaled, 'B')
    out(scaled, P.MP_OPACITY)
    return finish(mat)


def import_mesh(name, materials, vertex_colours):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = str(EXPORTS / (name + '.fbx')), FOLDER + '/Meshes', name
    task.automated, task.save, task.replace_existing = True, False, True
    options = unreal.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    options.import_mesh, options.import_materials, options.import_textures = True, False, False
    data = options.static_mesh_import_data
    data.set_editor_property('combine_meshes', True)
    data.set_editor_property('vertex_color_import_option',
                             unreal.VertexColorImportOption.REPLACE if vertex_colours else unreal.VertexColorImportOption.IGNORE)
    data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property('generate_lightmap_u_vs', False)
    data.set_editor_property('auto_generate_collision', False)
    task.options = options
    assets.import_asset_tasks([task])
    mesh = unreal.load_asset(FOLDER + '/Meshes/' + name)
    assert mesh, 'import failed: ' + name
    slots = mesh.get_editor_property('static_materials')
    names = []
    for i, slot in enumerate(slots):
        slot_name = str(slot.get_editor_property('material_slot_name'))
        names.append(slot_name)
        mat = next((m for key, m in materials.items() if key in slot_name), materials.get('*'))
        mesh.set_material(i, mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    box = mesh.get_bounding_box()
    size = box.max - box.min
    return {'path': mesh.get_path_name(), 'slots': names, 'size_cm': [round(size.x, 2), round(size.y, 2), round(size.z, 2)]}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    result = {'status': 'RUNNING', 'meshes': []}
    (OUT / 'ImportResult.json').write_text(json.dumps(result))
    try:
        vertex = unreal.load_asset(VERTEX_COLOR)
        assert vertex, 'missing ' + VERTEX_COLOR
        globe_tex = prop_textures('T_NY_SnowGlobe')
        master = prop_master(globe_tex)
        globe_mi = prop_instance('MI_NY_SnowGlobe', master, globe_tex)
        shek_mi = prop_instance('MI_NY_Shekerbura', master, prop_textures('T_NY_Shekerbura'))
        bulb = bulbs()
        snow = window_snow(import_texture('T_NY_SnowFlakes', 'color'))
        frost_mat = frost(import_texture('T_NY_Frost', 'color'))
        result['meshes'] = [
            import_mesh('SM_NY_SnowGlobe', {'M_NY_Glass': glass(), '*': globe_mi}, False),
            import_mesh('SM_NY_Shekerbura', {'M_NY_Plate': plate(), '*': shek_mi}, False),
            import_mesh('SM_NY_Yolka', {'*': vertex}, True),
            import_mesh('SM_NY_Gifts', {'*': vertex}, True),
            import_mesh('SM_NY_Wire', {'*': vertex}, True),
            import_mesh('SM_NY_Bulb', {'*': bulb['Gold']}, False),
            import_mesh('SM_NY_Card', {'*': snow}, False),
        ]
        result['frost'] = frost_mat.get_path_name()
        unreal.EditorAssetLibrary.save_directory(FOLDER, only_if_is_dirty=True, recursive=True)
        result['status'] = 'PASS'
    except Exception:
        result['status'] = 'FAILED'
        result['error'] = traceback.format_exc()
    (OUT / 'ImportResult.json').write_text(json.dumps(result, indent=2))
    unreal.log('NEW_YEAR_IMPORT_' + result['status'])


main()
