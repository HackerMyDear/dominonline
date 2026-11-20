"""Reload the venue assets and write bounds/tri/material info to ArtSource/Venues/verify_report.txt"""
import unreal
lines = []
def tri_of(m):
    for f in (lambda: m.get_num_triangles(0), lambda: m.get_num_triangles(), lambda: unreal.EditorStaticMeshLibrary.get_number_triangles(m, 0)):
        try: return f()
        except Exception: pass
    return "n/a"
for v in ["Atelye", "GolSahili", "NarHeyeti"]:
    p = "/Game/Venues/%s/SM_Venue_%s" % (v, v)
    m = unreal.EditorAssetLibrary.load_asset(p)
    if not m:
        lines.append("%s MISSING" % p); continue
    b = m.get_bounding_box()
    lib = unreal.EditorStaticMeshLibrary
    mats = [str(s.material_slot_name) + "=" + (s.material_interface.get_name() if s.material_interface else "NONE") for s in m.get_editor_property("static_materials")]
    lines.append("%s min=(%.0f,%.0f,%.0f) max=(%.0f,%.0f,%.0f) tris=%s verts=%s slots=%d nanite=%s collision_prims=%s" % (
        p, b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z, tri_of(m), lib.get_number_verts(m, 0), len(mats),
        m.get_editor_property("nanite_settings").enabled,
        str(m.get_editor_property("body_setup").get_editor_property("agg_geom")) [:60] if m.get_editor_property("body_setup") else "nobody"))
    lines.append("  materials: " + "; ".join(mats))
open(unreal.Paths.project_dir() + "ArtSource/Venues/verify_report.txt", "w").write("\n".join(lines))
