"""Reload phone assets and report LOD0, material bindings, local textures and chunk assignment."""
from pathlib import Path
import unreal as ue

lib = ue.EditorAssetLibrary
lines = []
for venue, chunk in [("Atelye", 101), ("GolSahili", 102), ("NarHeyeti", 103)]:
    root = f"/Game/Venues/{venue}"
    mesh = lib.load_asset(root + "/SM_Venue_" + venue)
    label = lib.load_asset(root + "/PAL_Venue_" + venue)
    assert label.get_editor_property("rules").get_editor_property("chunk_id") == chunk and label.get_editor_property("label_assets_in_my_directory")
    tris = mesh.get_num_triangles(0)
    assert 0 < tris <= 60000
    slots = mesh.get_editor_property("static_materials")
    assert len(slots) <= 10
    assert all(slot.material_interface.get_path_name().startswith(root + "/Materials/") for slot in slots)
    textures = []
    for path in lib.list_assets(root, recursive=True):
        if "/Textures/" in path:
            tex = lib.load_asset(path)
            width, height = tex.blueprint_get_size_x(), tex.blueprint_get_size_y()
            assert max(width, height) <= 1024
            textures.append(f"{tex.get_name()} {width}x{height}")
    lines.append(f"{venue}: {tris} triangles, {len(slots)} slots, chunk {chunk}; textures: " +
                 (", ".join(textures) or "none"))
    lines.extend("  " + slot.material_interface.get_path_name() for slot in slots)
Path(ue.Paths.project_dir(), "ArtSource/Venues/verify_report.txt").write_text("\n".join(lines) + "\n")
