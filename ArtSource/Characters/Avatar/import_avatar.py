"""Import the Rodin-rigged avatar (CC_Base skeleton, 9 clips) into /Game/Art/V2/Characters/Avatar.
Run: UnrealEditor-Cmd Dominonline.uproject -run=pythonscript -script=<this file>"""
from pathlib import Path

import unreal as ue

SRC = Path(ue.Paths.project_dir()).resolve() / "ArtSource" / "Characters" / "Avatar" / "Rigged"
DEST = "/Game/Art/V2/Characters/Avatar"
lib = ue.EditorAssetLibrary
mel = ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
prop = ue.MaterialProperty


def import_texture(file, name, srgb=True, normal=False):
    task = ue.AssetImportTask()
    task.filename = str(SRC / file)
    task.destination_path = DEST + "/Textures"
    task.destination_name = name
    task.automated = task.save = task.replace_existing = True
    tools.import_asset_tasks([task])
    tex = lib.load_asset(DEST + "/Textures/" + name)
    if not tex:
        raise RuntimeError("Texture import failed: " + name)
    tex.set_editor_property("srgb", srgb)
    if normal:
        tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_NORMALMAP)
    elif not srgb:
        tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
    lib.save_loaded_asset(tex)
    return tex


def build_material(textures):
    name, folder = "M_Avatar", DEST + "/Materials"
    path = folder + "/" + name
    mat = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
        name, folder, ue.Material, ue.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    links = [("BaseColor", prop.MP_BASE_COLOR, ue.MaterialSamplerType.SAMPLERTYPE_COLOR),
             ("Normal", prop.MP_NORMAL, ue.MaterialSamplerType.SAMPLERTYPE_NORMAL),
             ("Roughness", prop.MP_ROUGHNESS, ue.MaterialSamplerType.SAMPLERTYPE_MASKS),
             ("Metallic", prop.MP_METALLIC, ue.MaterialSamplerType.SAMPLERTYPE_MASKS)]
    for i, (key, target, sampler) in enumerate(links):
        node = mel.create_material_expression(mat, ue.MaterialExpressionTextureSample, -500, i * 260)
        node.set_editor_property("texture", textures[key])
        node.set_editor_property("sampler_type", sampler)
        out = "" if key in ("BaseColor", "Normal") else "R"
        assert mel.connect_material_property(node, out, target), key
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mel.recompile_material(mat)
    lib.save_loaded_asset(mat)
    return mat


def import_mesh():
    opts = ue.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = True
    opts.mesh_type_to_import = ue.FBXImportType.FBXIT_SKELETAL_MESH
    opts.import_animations = True
    opts.import_materials = False
    opts.import_textures = False
    opts.create_physics_asset = True
    opts.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
    opts.anim_sequence_import_data.set_editor_property("import_meshes_in_bone_hierarchy", False)
    task = ue.AssetImportTask()
    task.filename = str(SRC / "Avatar_Rigged_PBR.fbx")
    task.destination_path = DEST
    task.destination_name = "SK_Avatar"
    task.options = opts
    task.automated = task.save = task.replace_existing = True
    tools.import_asset_tasks([task])
    return list(task.get_editor_property("imported_object_paths"))


textures = {
    "BaseColor": import_texture("T_Avatar_BaseColor.png", "T_Avatar_BaseColor"),
    "Normal": import_texture("T_Avatar_Normal.png", "T_Avatar_Normal", srgb=False, normal=True),
    "Roughness": import_texture("T_Avatar_Roughness.png", "T_Avatar_Roughness", srgb=False),
    "Metallic": import_texture("T_Avatar_Metallic.png", "T_Avatar_Metallic", srgb=False),
}
material = build_material(textures)
imported = import_mesh()
ue.log("AVATAR imported: " + ", ".join(imported))

mesh = lib.load_asset(DEST + "/SK_Avatar")
if not isinstance(mesh, ue.SkeletalMesh):
    raise RuntimeError("SK_Avatar missing after import")
slots = mesh.get_editor_property("materials")
if not slots:
    raise RuntimeError("SK_Avatar has no material slots")
mats = []
for slot in slots:
    replacement = ue.SkeletalMaterial()
    replacement.set_editor_property("material_interface", material)
    replacement.set_editor_property("material_slot_name", slot.get_editor_property("material_slot_name"))
    mats.append(replacement)
mesh.set_editor_property("materials", mats)
if not lib.save_loaded_asset(mesh):
    raise RuntimeError("Could not save SK_Avatar")
mesh = lib.load_asset(DEST + "/SK_Avatar")
for slot in mesh.get_editor_property("materials"):
    assigned = slot.get_editor_property("material_interface")
    if not assigned or assigned.get_path_name() != material.get_path_name():
        raise RuntimeError("SK_Avatar material assignment failed")

anims = [p for p in lib.list_assets(DEST, recursive=False) if isinstance(lib.load_asset(p), ue.AnimSequence)]
ue.log("AVATAR mesh=%s skeleton=%s slots=%d anims=%d" % (
    mesh.get_path_name(), mesh.get_editor_property("skeleton").get_path_name(), len(mats), len(anims)))
for p in anims:
    ue.log("AVATAR anim " + p)
