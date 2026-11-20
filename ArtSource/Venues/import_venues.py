"""Import the three exported cafe venue FBX files into UE 5.8 as single static meshes.
Run: UnrealEditor-Cmd Dominonline.uproject -run=pythonscript -script=<this file> -unattended -nop4 -nosplash -NoAutoSave"""
import json, re
from pathlib import Path

import unreal

root = Path(unreal.Paths.project_dir()) / "ArtSource" / "Venues"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
VENUES = ["Atelye", "GolSahili", "NarHeyeti"]


def slug(s):
    return re.sub(r"[^A-Za-z0-9]+", "_", s).strip("_")


def import_texture(dest, name, file, kind):
    t = unreal.AssetImportTask()
    t.filename = str(root / "textures" / file)
    t.destination_path = dest + "/Textures"
    t.destination_name = name
    t.automated = True; t.save = True; t.replace_existing = True
    tools.import_asset_tasks([t])
    tex = unreal.EditorAssetLibrary.load_asset(dest + "/Textures/" + name)
    if not tex:
        raise RuntimeError("texture import failed " + file)
    tex.set_editor_property("max_texture_size", 1024)
    if kind == "normal":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    elif kind == "rough":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
    else:
        tex.set_editor_property("srgb", True)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return tex


def const(mat, v, x, y):
    n = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
    n.set_editor_property("r", v)
    return n


def make_material(dest, venue, mname, d):
    name = "M_%s_%s" % (venue, slug(mname))
    path = dest + "/Materials/" + name
    mat = unreal.EditorAssetLibrary.load_asset(path)
    if not mat:
        mat = tools.create_asset(name, dest + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    for old in mel.get_material_expressions(mat):
        mel.delete_material_expression(mat, old)
    tex = d.get("tex", {})
    # base colour
    if "base" in tex:
        n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 0)
        n.set_editor_property("texture", import_texture(dest, "T_%s_%s_BC" % (venue, slug(mname)), tex["base"], "base"))
        mel.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 0)
        b = d["base"]
        c.set_editor_property("constant", unreal.LinearColor(b[0], b[1], b[2], 1.0))
        mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # roughness
    if "rough" in tex:
        n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 220)
        n.set_editor_property("texture", import_texture(dest, "T_%s_%s_R" % (venue, slug(mname)), tex["rough"], "rough"))
        mel.connect_material_property(n, "R", unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        mel.connect_material_property(const(mat, d["rough"], -400, 220), "", unreal.MaterialProperty.MP_ROUGHNESS)
    if "normal" in tex:
        n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 440)
        n.set_editor_property("texture", import_texture(dest, "T_%s_%s_N" % (venue, slug(mname)), tex["normal"], "normal"))
        mel.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)
    if d["metal"] > 0.001:
        mel.connect_material_property(const(mat, d["metal"], -400, 660), "", unreal.MaterialProperty.MP_METALLIC)
    if d.get("emis"):
        e = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 800)
        e.set_editor_property("constant", unreal.LinearColor(*d["emis"], 1.0))
        mel.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    opacity = d["alpha"]
    if d.get("transmission", 0) > 0.5:
        opacity = 0.12
    if opacity < 0.99:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        mel.connect_material_property(const(mat, max(opacity, 0.05), -400, 900), "", unreal.MaterialProperty.MP_OPACITY)
    else:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


for venue in VENUES:
    dest = "/Game/Venues/" + venue
    mats = json.load(open(root / ("materials_%s.json" % venue)))
    made = {k: make_material(dest, venue, k, v) for k, v in mats.items()}

    t = unreal.AssetImportTask()
    t.filename = str(root / ("SM_Venue_%s.fbx" % venue))
    t.destination_path = dest
    t.destination_name = "SM_Venue_" + venue
    t.automated = True; t.save = True; t.replace_existing = True; t.replace_existing_settings = True
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_as_skeletal = False
    o.import_materials = False
    o.import_textures = False
    o.import_animations = False
    o.static_mesh_import_data = unreal.FbxStaticMeshImportData()
    o.static_mesh_import_data.combine_meshes = True
    o.static_mesh_import_data.auto_generate_collision = False
    o.static_mesh_import_data.generate_lightmap_u_vs = False
    o.static_mesh_import_data.build_nanite = False
    t.options = o
    tools.import_asset_tasks([t])
    mesh = unreal.EditorAssetLibrary.load_asset(dest + "/SM_Venue_" + venue)
    if not mesh:
        raise RuntimeError("mesh import failed " + venue)
    for i, slot in enumerate(mesh.get_editor_property("static_materials")):
        sn = str(slot.material_slot_name)
        m = made.get(sn) or next((made[k] for k in made if slug(k) == slug(sn)), None)
        if m:
            mesh.set_material(i, m)
        else:
            unreal.log_warning("VENUE no material for slot " + sn)
    try:
        mesh.set_editor_property("nanite_settings", unreal.MeshNaniteSettings(enabled=False))
    except Exception as e:
        unreal.log_warning("nanite set: %s" % e)
    unreal.EditorStaticMeshLibrary.remove_collisions(mesh)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)

for venue in VENUES:
    mesh = unreal.EditorAssetLibrary.load_asset("/Game/Venues/%s/SM_Venue_%s" % (venue, venue))
    b = mesh.get_bounding_box()
    sub = unreal.EditorStaticMeshLibrary
    try:
        tris = sub.get_number_verts(mesh, 0)
        polys = "verts=%s" % tris
    except Exception as e:
        polys = "verts=?"
    try:
        tri = sub.get_number_polygons(mesh, 0)
    except Exception:
        tri = "?"
    unreal.log("VENUE_REPORT %s min=(%.0f,%.0f,%.0f) max=(%.0f,%.0f,%.0f) %s tris=%s slots=%d nanite=%s" % (
        venue, b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z, polys, tri,
        len(mesh.get_editor_property("static_materials")), mesh.get_editor_property("nanite_settings").enabled))
