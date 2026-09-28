"""Import the Stage 5 rigged seated opponent and lightweight materials into UE."""

import json
from pathlib import Path

import unreal


project = Path(unreal.Paths.project_dir())
source = project / "ArtSource/Blender/Exports/Characters/Stage5/SK_V2_CartoonGameMan_Seated.fbx"
root = "/Game/Art/V2/Characters/MainOpponents"
mesh_path = root + "/Meshes/SK_V2_CartoonGameMan_Seated"
clean_skeleton_path = root + "/Skeletons/SKEL_V2_CartoonGameMan"
material_root = root + "/Materials"
tools = unreal.AssetToolsHelpers.get_asset_tools()
material_api = unreal.MaterialEditingLibrary


def create_color_material(name, color, roughness):
    path = material_root + "/" + name
    material = unreal.EditorAssetLibrary.load_asset(path)
    if not material:
        material = tools.create_asset(name, material_root, unreal.Material, unreal.MaterialFactoryNew())
    if not material:
        raise RuntimeError("Could not create " + path)
    for expression in material_api.get_material_expressions(material):
        material_api.delete_material_expression(material, expression)
    tint = material_api.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -320, 0)
    tint.set_editor_property("parameter_name", "Color")
    tint.set_editor_property("default_value", unreal.LinearColor(*color, 1.0))
    rough = material_api.create_material_expression(material, unreal.MaterialExpressionConstant, -320, 180)
    rough.set_editor_property("r", roughness)
    material_api.connect_material_property(tint, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    material_api.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    material_api.set_material_usage(material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    material_api.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)
    return material


materials = {
    "M_Stage5_Skin": create_color_material("M_V2_Opponent_Skin", (0.46, 0.24, 0.14), 0.72),
    "M_Stage5_Upper": create_color_material("M_V2_Opponent_Upper", (0.055, 0.12, 0.15), 0.78),
    "M_Stage5_Lower": create_color_material("M_V2_Opponent_Lower", (0.035, 0.045, 0.055), 0.84),
    "M_Stage5_Hair": create_color_material("M_V2_Opponent_Hair", (0.018, 0.012, 0.009), 0.70),
    "M_Stage5_Eyes": create_color_material("M_V2_Opponent_Eyes", (0.72, 0.72, 0.66), 0.50),
}

task = unreal.AssetImportTask()
task.filename = str(source)
task.destination_path = root + "/Meshes"
task.destination_name = "SK_V2_CartoonGameMan_Seated"
task.automated = True
task.save = True
task.replace_existing = True
options = unreal.FbxImportUI()
options.import_mesh = True
options.import_as_skeletal = True
options.import_animations = False
options.import_materials = False
options.import_textures = False
options.create_physics_asset = False
existing_skeleton = unreal.EditorAssetLibrary.load_asset(clean_skeleton_path)
if existing_skeleton:
    options.skeleton = existing_skeleton
options.skeletal_mesh_import_data = unreal.FbxSkeletalMeshImportData()
options.skeletal_mesh_import_data.import_uniform_scale = 1.0
task.options = options
tools.import_asset_tasks([task])

mesh = unreal.EditorAssetLibrary.load_asset(mesh_path)
if not mesh:
    raise RuntimeError("Skeletal import failed: " + str(task.imported_object_paths))

imported_skeleton = mesh.get_editor_property("skeleton")
if imported_skeleton and imported_skeleton.get_path_name().split(".")[0] != clean_skeleton_path:
    old_skeleton_path = imported_skeleton.get_path_name().split(".")[0]
    if not unreal.EditorAssetLibrary.rename_asset(old_skeleton_path, clean_skeleton_path):
        raise RuntimeError("Could not move skeleton to " + clean_skeleton_path)
    imported_skeleton = unreal.EditorAssetLibrary.load_asset(clean_skeleton_path)

slot_report = []
skeletal_materials = mesh.get_editor_property("materials")
replacement_materials = []
for index, slot in enumerate(skeletal_materials):
    slot_name = str(slot.get_editor_property("material_slot_name"))
    imported_name = str(slot.get_editor_property("imported_material_slot_name"))
    chosen = materials.get(imported_name) or materials.get(slot_name)
    replacement = unreal.SkeletalMaterial()
    replacement.set_editor_property("material_interface", chosen or slot.get_editor_property("material_interface"))
    replacement.set_editor_property("material_slot_name", slot.get_editor_property("material_slot_name"))
    replacement_materials.append(replacement)
    slot_report.append({"index": index, "slot": slot_name, "imported": imported_name,
                        "assigned": chosen.get_name() if chosen else None})
mesh.set_editor_property("materials", replacement_materials)

lod_status = "deferred"
try:
    subsystem = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    if hasattr(subsystem, "regenerate_lod"):
        lod_result = subsystem.regenerate_lod(mesh, 2, True, False)
        lod_status = "generated" if lod_result else "generation-returned-false"
except Exception as error:
    unreal.log_warning("STAGE5_LOD_DEFERRED " + repr(error))

unreal.EditorAssetLibrary.save_loaded_asset(mesh)
assigned_after_save = [
    str(slot.get_editor_property("material_interface").get_path_name())
    if slot.get_editor_property("material_interface") else None
    for slot in mesh.get_editor_property("materials")
]
report = {
    "mesh": mesh_path,
    "skeleton": str(imported_skeleton.get_path_name()),
    "materials": slot_report,
    "assigned_after_save": assigned_after_save,
    "lod_status": lod_status,
    "bounds_cm": [round(value, 2) for value in (
        mesh.get_bounds().box_extent.x * 2,
        mesh.get_bounds().box_extent.y * 2,
        mesh.get_bounds().box_extent.z * 2,
    )],
}
unreal.log("STAGE5_IMPORT_PASS " + json.dumps(report))
print("STAGE5_IMPORT_PASS " + json.dumps(report))
