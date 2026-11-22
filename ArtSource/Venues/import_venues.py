"""Import mobile_venues.py output. Run with UnrealEditor-Cmd -run=pythonscript -script=<this file>."""
import json
import re
from pathlib import Path

import unreal as ue

ROOT = Path(ue.Paths.project_dir()).resolve() / "ArtSource" / "Venues"
lib = ue.EditorAssetLibrary
mel = ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
prop = ue.MaterialProperty


def parquet_texture():
    folder = "/Game/Venues/Atelye/Textures"
    name = "T_Atelye_Laid_parquet_BC"
    path = folder + "/" + name
    if not lib.does_asset_exist(path):
        task = ue.AssetImportTask()
        task.filename = str(ROOT / "textures/rectangular_parquet_diff_1k.png")
        task.destination_path = folder
        task.destination_name = name
        task.automated = task.save = True
        tools.import_asset_tasks([task])
    texture = lib.load_asset(path)
    if not texture:
        raise RuntimeError("Missing parquet albedo " + path)
    return texture


def material(venue, key):
    folder = f"/Game/Venues/{venue}/Materials"
    name = f"M_{venue}_{key}"
    path = folder + "/" + name
    mat = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
        name, folder, ue.Material, ue.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)

    def node(kind, x, y):
        return mel.create_material_expression(mat, kind, x, y)

    def scalar(value, target, y):
        constant = node(ue.MaterialExpressionConstant, -250, y)
        constant.set_editor_property("r", value)
        assert mel.connect_material_property(constant, "", target)

    color = node(ue.MaterialExpressionVertexColor, -650, 0)
    if key == "Parquet":
        sample = node(ue.MaterialExpressionTextureSample, -850, -120)
        sample.set_editor_property("texture", parquet_texture())
        tint = node(ue.MaterialExpressionConstant3Vector, -850, 40)
        tint.set_editor_property("constant", ue.LinearColor(1.12, .79, .52, 1))
        color = node(ue.MaterialExpressionMultiply, -560, 0)
        assert mel.connect_material_expressions(sample, "", color, "A")
        assert mel.connect_material_expressions(tint, "", color, "B")
    unlit = key in ("Sky", "Glow")
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT if unlit else ue.MaterialShadingModel.MSM_DEFAULT_LIT)
    if not unlit:
        assert mel.connect_material_property(color, "", prop.MP_BASE_COLOR)
        scalar(.34 if key == "Metal" else .68, prop.MP_ROUGHNESS, 200)
        if key == "Metal":
            scalar(.55, prop.MP_METALLIC, 300)
    bounce = node(ue.MaterialExpressionMultiply, -260, 60)
    factor = node(ue.MaterialExpressionConstant, -520, 120)
    factor.set_editor_property("r", {"Sky": 1.7, "Glow": 4.0, "Parquet": .18}.get(key, .84))
    assert mel.connect_material_expressions(factor, "", bounce, "B")
    assert mel.connect_material_expressions(color, "", bounce, "A")
    assert mel.connect_material_property(bounce, "", prop.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    lib.save_loaded_asset(mat)
    return mat


def import_venue(venue, keys):
    folder = "/Game/Venues/" + venue
    name = "SM_Venue_" + venue
    mats = {key: material(venue, key) for key in keys}
    task = ue.AssetImportTask()
    task.filename = str(ROOT / "mobile" / (name + ".fbx"))
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    task.save = True
    opts = ue.FbxImportUI()
    opts.import_mesh = True
    opts.import_materials = opts.import_textures = opts.import_animations = False
    data = opts.static_mesh_import_data
    data.combine_meshes = True
    data.auto_generate_collision = data.generate_lightmap_u_vs = data.build_nanite = False
    data.vertex_color_import_option = ue.VertexColorImportOption.REPLACE
    task.options = opts
    # A fresh import drops historical FBX material slots (otherwise reimport keeps them).
    path = folder + "/" + name
    if lib.does_asset_exist(path):
        old = lib.load_asset(path)
        if {str(s.material_slot_name) for s in old.get_editor_property("static_materials")} != set(keys):
            if not lib.delete_asset(path):
                raise RuntimeError("Cannot replace generated mesh " + path)
    tools.import_asset_tasks([task])
    mesh = lib.load_asset(path)
    if not mesh or not 0 < mesh.get_num_triangles(0) <= 60000:
        raise RuntimeError("Missing or over-budget mesh " + path)
    for i, slot in enumerate(mesh.get_editor_property("static_materials")):
        mesh.set_material(i, mats[str(slot.material_slot_name)])
    if len(mesh.get_editor_property("static_materials")) != len(keys):
        raise RuntimeError("Unexpected slot count " + path)
    subsystem = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem) or ue.new_object(ue.StaticMeshEditorSubsystem)
    subsystem.enable_section_cast_shadow(mesh, False, 0, mesh.get_material_index("Sky"))
    subsystem.remove_collisions(mesh)
    lib.save_loaded_asset(mesh)
    # The labels cook the whole directory. Retire only assets generated by the old recipe.
    recipes = json.loads((ROOT / f"materials_{venue}.json").read_text())
    for old_name, recipe in recipes.items():
        slug = re.sub(r"[^A-Za-z0-9]+", "_", old_name).strip("_")
        old = folder + f"/Materials/M_{venue}_{slug}"
        if lib.does_asset_exist(old):
            lib.delete_asset(old)
        for kind in recipe["tex"]:
            suffix = {"base": "BC", "rough": "R", "normal": "N"}[kind]
            old = folder + f"/Textures/T_{venue}_{slug}_{suffix}"
            if (slug, suffix) != ("Laid_parquet", "BC") and lib.does_asset_exist(old):
                lib.delete_asset(old)
    ue.log(f"VENUE_MOBILE {venue} {mesh.get_num_triangles(0)} triangles {len(keys)} slots")


for venue, keys in {"Atelye": ("Paint", "Metal", "Parquet", "Sky"),
                    "GolSahili": ("Paint", "Metal", "Sky"),
                    "NarHeyeti": ("Paint", "Metal", "Glow", "Sky")}.items():
    import_venue(venue, keys)
