"""Import V2 detail maps and create one master plus inexpensive instances."""

from pathlib import Path

import unreal


ROOT = Path(unreal.Paths.project_dir())
TEXTURES = ROOT / "ArtSource" / "Blender" / "Textures"
TEXTURE_FOLDER = "/Game/Art/V2/Materials/Textures"
MATERIAL_FOLDER = "/Game/Art/V2/Materials"
INSTANCE_FOLDER = MATERIAL_FOLDER + "/Instances"


def import_texture(name):
    destination = TEXTURE_FOLDER + "/" + name
    task = unreal.AssetImportTask()
    task.filename = str(TEXTURES / (name + ".png"))
    task.destination_path = TEXTURE_FOLDER
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(destination)
    if not texture:
        raise RuntimeError("Could not import " + destination)
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("never_stream", True)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    return texture


felt_texture = import_texture("T_V2_FeltWeave")
wood_texture = import_texture("T_V2_WalnutGrain")

master_path = MATERIAL_FOLDER + "/M_V2_Surface_Master"
master = unreal.EditorAssetLibrary.load_asset(master_path)
created_master = False
if not master:
    master = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_V2_Surface_Master", MATERIAL_FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    created_master = True
if not master:
    raise RuntimeError("Could not create M_V2_Surface_Master")

material_api = unreal.MaterialEditingLibrary

if created_master:
    def expression(kind, name, value, position):
        node = material_api.create_material_expression(master, kind, position[0], position[1])
        node.set_editor_property(name, value)
        return node

    color = expression(unreal.MaterialExpressionVectorParameter, "parameter_name", "Color", (-700, 0))
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    roughness = expression(unreal.MaterialExpressionScalarParameter, "parameter_name", "Roughness", (-700, 180))
    roughness.set_editor_property("default_value", 0.7)
    specular = expression(unreal.MaterialExpressionScalarParameter, "parameter_name", "Specular", (-700, 320))
    specular.set_editor_property("default_value", 0.2)
    metallic = expression(unreal.MaterialExpressionScalarParameter, "parameter_name", "Metallic", (-700, 460))
    metallic.set_editor_property("default_value", 0.0)
    detail_strength = expression(unreal.MaterialExpressionScalarParameter, "parameter_name", "DetailStrength", (-700, 600))
    detail_strength.set_editor_property("default_value", 0.0)
    texture_tiling = expression(unreal.MaterialExpressionScalarParameter, "parameter_name", "TextureTiling", (-900, 800))
    texture_tiling.set_editor_property("default_value", 5.0)

    texcoord = material_api.create_material_expression(master, unreal.MaterialExpressionTextureCoordinate, -900, 980)
    uv_scale = material_api.create_material_expression(master, unreal.MaterialExpressionMultiply, -500, 850)
    sample = material_api.create_material_expression(master, unreal.MaterialExpressionTextureSampleParameter2D, -250, 850)
    sample.set_editor_property("parameter_name", "DetailTexture")
    one = material_api.create_material_expression(master, unreal.MaterialExpressionConstant, -250, 1080)
    one.set_editor_property("r", 1.0)
    strength_lerp = material_api.create_material_expression(master, unreal.MaterialExpressionLinearInterpolate, 0, 850)
    detail_multiply = material_api.create_material_expression(master, unreal.MaterialExpressionMultiply, 220, 100)

    material_api.connect_material_expressions(texcoord, "", uv_scale, "A")
    material_api.connect_material_expressions(texture_tiling, "", uv_scale, "B")
    material_api.connect_material_expressions(uv_scale, "", sample, "Coordinates")
    material_api.connect_material_expressions(one, "", strength_lerp, "A")
    material_api.connect_material_expressions(sample, "R", strength_lerp, "B")
    material_api.connect_material_expressions(detail_strength, "", strength_lerp, "Alpha")
    material_api.connect_material_expressions(color, "", detail_multiply, "A")
    material_api.connect_material_expressions(strength_lerp, "", detail_multiply, "B")
    material_api.connect_material_property(detail_multiply, "", unreal.MaterialProperty.MP_BASE_COLOR)
    material_api.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    material_api.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)
    material_api.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
    unreal.MaterialEditingLibrary.recompile_material(master)
    unreal.EditorAssetLibrary.save_loaded_asset(master)

INSTANCES = {
    "MI_V2_TableFelt": ((0.008, 0.040, 0.019), 0.92, 0.14, 0.0, felt_texture, 0.20, 7.0),
    "MI_V2_TableWood": ((0.075, 0.031, 0.014), 0.53, 0.22, 0.0, wood_texture, 0.20, 3.0),
    "MI_V2_ChairWood": ((0.068, 0.027, 0.012), 0.58, 0.20, 0.0, wood_texture, 0.17, 3.0),
    "MI_V2_ChairCushion": ((0.11, 0.047, 0.025), 0.82, 0.14, 0.0, None, 0.0, 1.0),
    "MI_V2_DominoIvory": ((0.46, 0.39, 0.27), 0.72, 0.14, 0.0, None, 0.0, 1.0),
    "MI_V2_DominoSelected": ((0.90, 0.61, 0.20), 0.62, 0.18, 0.0, None, 0.0, 1.0),
    "MI_V2_DominoGroove": ((0.002, 0.002, 0.001), 0.90, 0.06, 0.0, None, 0.0, 1.0),
}

for name, (rgb, rough, spec, metal, texture, strength, tiling) in INSTANCES.items():
    asset_path = INSTANCE_FOLDER + "/" + name
    instance = unreal.EditorAssetLibrary.load_asset(asset_path)
    if not instance:
        factory = unreal.MaterialInstanceConstantFactoryNew()
        instance = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, INSTANCE_FOLDER, unreal.MaterialInstanceConstant, factory)
    if not instance:
        raise RuntimeError("Could not create " + asset_path)
    material_api.set_material_instance_parent(instance, master)
    material_api.set_material_instance_vector_parameter_value(
        instance, "Color", unreal.LinearColor(*rgb, 1.0))
    for parameter, value in (("Roughness", rough), ("Specular", spec),
                             ("Metallic", metal), ("DetailStrength", strength),
                             ("TextureTiling", tiling)):
        material_api.set_material_instance_scalar_parameter_value(instance, parameter, value)
    if texture:
        material_api.set_material_instance_texture_parameter_value(instance, "DetailTexture", texture)
    material_api.update_material_instance(instance)
    unreal.EditorAssetLibrary.save_loaded_asset(instance)
    unreal.log("V2_MATERIAL_PASS " + asset_path)

print("V2_MATERIALS_COMPLETE", len(INSTANCES))
