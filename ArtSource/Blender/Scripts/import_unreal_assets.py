"""Run with UnrealEditor-Cmd -EnablePlugins=PythonScriptPlugin -ExecutePythonScript=..."""

import json
from pathlib import Path

import unreal


PROJECT = Path(unreal.Paths.project_dir())
EXPORTS = PROJECT / "ArtSource" / "Blender" / "Exports"
ASSETS = [
    ("Validation", "SM_V2_ScaleCube_1m", (100.0, 100.0, 100.0)),
    ("Domino", "SM_V2_DominoTile", (5.0, 2.5, 0.9)),
    ("Furniture", "SM_V2_CafeChair_A", (44.0, 43.0, 80.5)),
    ("Furniture", "SM_V2_DominoTable_Hero", (112.0, 112.0, 76.0)),
]
COLORS = {
    "M_V2_Calibration": (0.5, 0.5, 0.5),
    "M_V2_DominoGroove": (0.10, 0.085, 0.07),
    "M_V2_DominoIvory": (0.78, 0.73, 0.62),
    "M_V2_ChairWood": (0.18, 0.085, 0.045),
    "M_V2_ChairCushion": (0.23, 0.14, 0.10),
    "M_V2_TableWood": (0.14, 0.067, 0.035),
    "M_V2_TableFelt": (0.025, 0.16, 0.12),
}


def preview_material(name):
    path = "/Game/Art/V2/Materials/" + name
    mat = unreal.EditorAssetLibrary.load_asset(path)
    if mat:
        return mat
    factory = unreal.MaterialFactoryNew()
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game/Art/V2/Materials", unreal.Material, factory)
    if not mat:
        raise RuntimeError(f"Could not create preview material {path}")
    node = unreal.MaterialEditingLibrary.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector)
    node.set_editor_property("constant", unreal.LinearColor(*COLORS[name], 1.0))
    if not unreal.MaterialEditingLibrary.connect_material_property(node, "", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError(f"Could not connect preview material {path}")
    unreal.MaterialEditingLibrary.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


def import_one(category, name, expected_cm):
    source = EXPORTS / category / (name + ".fbx")
    if not source.is_file():
        return None
    destination = "/Game/Art/V2/" + category
    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = destination
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = False
    options.import_materials = True
    options.import_textures = False
    options.static_mesh_import_data = unreal.FbxStaticMeshImportData()
    options.static_mesh_import_data.import_uniform_scale = 1.0
    options.static_mesh_import_data.generate_lightmap_u_vs = True
    options.static_mesh_import_data.auto_generate_collision = category != "Domino"
    options.static_mesh_import_data.combine_meshes = True
    task.options = options
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset_path = destination + "/" + name
    mesh = unreal.EditorAssetLibrary.load_asset(asset_path)
    if not mesh:
        raise RuntimeError(f"Import failed: {asset_path}; task paths={task.imported_object_paths}")
    box = mesh.get_bounding_box()
    actual = [box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z]
    # Blender/FBX forward-axis conversion may swap X/Y; the rectangular assets
    # are checked by sorted dimensions and the editor inspection confirms axes.
    if any(abs(a - e) > 0.2 for a, e in zip(sorted(actual), sorted(expected_cm))):
        raise RuntimeError(f"Scale mismatch {name}: {actual} cm expected {expected_cm}")
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    materials = [str(slot.material_slot_name) for slot in mesh.get_editor_property("static_materials")]
    for index, slot_name in enumerate(materials):
        mesh.set_material(index, preview_material(slot_name))
    subsystem.remove_collisions(mesh)
    if category != "Domino":
        subsystem.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
    if category == "Furniture":
        subsystem.set_generate_lightmap_uv(mesh, True)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    uv_channels = subsystem.get_num_uv_channels(mesh, 0)
    if uv_channels < 1:
        raise RuntimeError(f"No UV channels: {name}")
    collision_count = subsystem.get_simple_collision_count(mesh)
    expected_min_z = -0.45 if category == "Domino" else 0.0
    if abs(box.min.z - expected_min_z) > 0.1:
        raise RuntimeError(f"Pivot mismatch {name}: bottom Z {box.min.z} cm; expected {expected_min_z}")
    if category == "Furniture" and collision_count < 1:
        raise RuntimeError(f"Missing simple collision: {name}")
    report = {"asset": asset_path, "dimensions_cm": actual,
              "bounds_min_cm": [box.min.x, box.min.y, box.min.z],
              "bounds_max_cm": [box.max.x, box.max.y, box.max.z],
              "uv_channels": uv_channels, "material_slots": materials,
              "lightmap_coordinate_index": mesh.get_editor_property("light_map_coordinate_index"),
              "simple_collision_shapes": collision_count}
    unreal.log("V2_IMPORT_PASS " + json.dumps(report))
    return report


reports = []
for asset in ASSETS:
    result = import_one(*asset)
    if result:
        reports.append(result)
if not reports:
    raise RuntimeError("No FBX files were imported")
print("V2_IMPORT_COMPLETE " + json.dumps(reports))
