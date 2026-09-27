"""Import the selected Fab café set into UE 5.8 with capped PBR maps."""

from pathlib import Path

import unreal


root = Path(unreal.Paths.project_dir()) / "ArtSource" / "Fab" / "RoundTableAndChairs"
source = root / "source" / "Round table and chairs"
dest = "/Game/Art/V2/Fab/RoundTableAndChairs"
texture_dest = dest + "/Textures"
material_dest = dest + "/Materials"
mesh_dest = dest + "/Meshes"
tools = unreal.AssetToolsHelpers.get_asset_tools()
editor = unreal.MaterialEditingLibrary


def import_texture(prefix, name, file_name, is_color=False, is_normal=False):
    asset_name = "T_Fab_" + prefix + "_" + name
    task = unreal.AssetImportTask()
    task.filename = str(source / file_name)
    task.destination_path = texture_dest
    task.destination_name = asset_name
    task.automated = True
    task.save = True
    task.replace_existing = True
    tools.import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(texture_dest + "/" + asset_name)
    if not texture:
        raise RuntimeError("Missing imported texture " + asset_name)
    texture.set_editor_property("srgb", is_color)
    texture.set_editor_property("max_texture_size", 1024)
    if is_normal:
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)
    return texture


def material(prefix, file_prefix):
    maps = {
        "BaseColor": import_texture(prefix, "BaseColor", file_prefix + "_Base_color.png", True),
        "Normal": import_texture(prefix, "Normal", file_prefix + "_Normal_DirectX.png", is_normal=True),
        "Roughness": import_texture(prefix, "Roughness", file_prefix + "_Roughness.png"),
        "AO": import_texture(prefix, "AO", file_prefix + "_Mixed_AO.png"),
    }
    name = "M_Fab_" + prefix
    path = material_dest + "/" + name
    mat = unreal.EditorAssetLibrary.load_asset(path)
    if not mat:
        mat = tools.create_asset(name, material_dest, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError("Could not create " + path)
    for old in editor.get_material_expressions(mat):
        editor.delete_material_expression(mat, old)
    for row, (map_name, prop) in enumerate((
        ("BaseColor", unreal.MaterialProperty.MP_BASE_COLOR),
        ("Normal", unreal.MaterialProperty.MP_NORMAL),
        ("Roughness", unreal.MaterialProperty.MP_ROUGHNESS),
        ("AO", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION),
    )):
        sample = editor.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -320, row * 210)
        sample.set_editor_property("texture", maps[map_name])
        editor.connect_material_property(sample, "RGB" if map_name in {"BaseColor", "Normal"} else "R", prop)
    editor.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


table_mat = material("RoundTable", "Round_table")
chair_mat = material("Chair", "Chair")

task = unreal.AssetImportTask()
task.filename = str(source / "Round_table_and_chairs.fbx")
task.destination_path = mesh_dest
task.destination_name = "SM_Fab_RoundTableAndChairs"
task.automated = True
task.save = True
task.replace_existing = True
options = unreal.FbxImportUI()
options.import_mesh = True
options.import_as_skeletal = False
options.import_materials = False
options.import_textures = False
options.static_mesh_import_data = unreal.FbxStaticMeshImportData()
options.static_mesh_import_data.combine_meshes = True
options.static_mesh_import_data.auto_generate_collision = False
options.static_mesh_import_data.generate_lightmap_u_vs = True
task.options = options
tools.import_asset_tasks([task])
mesh_path = mesh_dest + "/SM_Fab_RoundTableAndChairs"
mesh = unreal.EditorAssetLibrary.load_asset(mesh_path)
if not mesh:
    raise RuntimeError("Missing imported mesh: " + str(task.imported_object_paths))
for slot_index, slot in enumerate(mesh.get_editor_property("static_materials")):
    slot_name = str(slot.material_slot_name).lower()
    mesh.set_material(slot_index, chair_mat if "chair" in slot_name else table_mat)
subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
subsystem.remove_collisions(mesh)
unreal.EditorAssetLibrary.save_loaded_asset(mesh)
box = mesh.get_bounding_box()
unreal.log("FAB_ROUND_TABLE_PASS bounds_cm={} slots={} triangles_source=4948".format(
    [box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z],
    [str(slot.material_slot_name) for slot in mesh.get_editor_property("static_materials")]))
