"""Import two budgeted static café patrons into UE 5.8."""

from pathlib import Path

import unreal


root = Path(unreal.Paths.project_dir()) / "ArtSource/Blender/Exports/Fab/Characters/SittingPeople"
dest = "/Game/Art/V2/Fab/Characters/SittingPeople"
tools = unreal.AssetToolsHelpers.get_asset_tools()
api = unreal.MaterialEditingLibrary


for suffix in ("001", "003"):
    tex_name = f"T_Fab_Patron_{suffix}_BaseColor"
    task = unreal.AssetImportTask()
    task.filename = str(root / (tex_name + ".png"))
    task.destination_path = dest + "/Textures"
    task.destination_name = tex_name
    task.automated = True
    task.save = True
    task.replace_existing = True
    tools.import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(dest + "/Textures/" + tex_name)
    if not texture:
        raise RuntimeError("Missing " + tex_name)
    texture.set_editor_property("srgb", True)
    texture.set_editor_property("max_texture_size", 1024)
    unreal.EditorAssetLibrary.save_loaded_asset(texture)

    mat_name = f"M_Fab_Patron_{suffix}"
    mat = unreal.EditorAssetLibrary.load_asset(dest + "/Materials/" + mat_name)
    if not mat:
        mat = tools.create_asset(mat_name, dest + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    for old in api.get_material_expressions(mat):
        api.delete_material_expression(mat, old)
    color = api.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -320, 0)
    color.set_editor_property("texture", texture)
    rough = api.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 220)
    rough.set_editor_property("r", 0.82)
    api.connect_material_property(color, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    api.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    api.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)

    name = f"SM_Fab_Patron_{suffix}"
    task = unreal.AssetImportTask()
    task.filename = str(root / (name + ".fbx"))
    task.destination_path = dest + "/Meshes"
    task.destination_name = name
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
    task.options = options
    tools.import_asset_tasks([task])
    mesh = unreal.EditorAssetLibrary.load_asset(dest + "/Meshes/" + name)
    if not mesh:
        raise RuntimeError("Missing " + name + " " + str(task.imported_object_paths))
    mesh.set_material(0, mat)
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    subsystem.remove_collisions(mesh)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    box = mesh.get_bounding_box()
    unreal.log("FAB_PATRON_PASS {} bounds_cm={} min_z={}".format(
        name, [box.max.x-box.min.x, box.max.y-box.min.y, box.max.z-box.min.z], box.min.z))
