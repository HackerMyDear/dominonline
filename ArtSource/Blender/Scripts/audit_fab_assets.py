"""Inspect locally downloaded Fab sources without changing them.

Run with Blender --background --python audit_fab_assets.py.
"""

import json
from collections import Counter
from pathlib import Path
import struct

import bpy


project = Path.cwd()
root = project / "ArtSource" / "Fab"
files = sorted(p for p in root.rglob("*") if p.is_file())
report = {"file_count": len(files), "extensions": dict(Counter(p.suffix.lower() or "[no extension]" for p in files)), "packs": {}}

def image_size(path):
    """Read common image headers without creating Blender datablocks."""
    try:
        with path.open("rb") as stream:
            header = stream.read(32)
        if header.startswith(b"\x89PNG\r\n\x1a\n"):
            return list(struct.unpack(">II", header[16:24]))
        if header.startswith(b"\xff\xd8"):
            with path.open("rb") as stream:
                stream.read(2)
                while True:
                    if stream.read(1) != b"\xff":
                        continue
                    marker = stream.read(1)
                    while marker == b"\xff":
                        marker = stream.read(1)
                    if marker in {b"\xd8", b"\xd9"}:
                        continue
                    length = struct.unpack(">H", stream.read(2))[0]
                    if marker in {bytes([value]) for value in (0xC0, 0xC1, 0xC2, 0xC3, 0xC5, 0xC6, 0xC7, 0xC9, 0xCA, 0xCB, 0xCD, 0xCE, 0xCF)}:
                        data = stream.read(5)
                        height, width = struct.unpack(">HH", data[1:5])
                        return [width, height]
                    stream.seek(length - 2, 1)
    except Exception:
        return None
    return None

for pack in sorted(p for p in root.iterdir() if p.is_dir()):
    pack_files = [p for p in files if pack in p.parents]
    textures = []
    for path in pack_files:
        if path.suffix.lower() not in {".png", ".jpg", ".jpeg", ".tga"}:
            continue
        try:
            textures.append({"path": str(path.relative_to(root)), "size": image_size(path)})
        except Exception as error:
            textures.append({"path": str(path.relative_to(root)), "error": str(error)})
    report["packs"][pack.name] = {"file_count": len(pack_files), "textures": textures, "models": []}
    for path in pack_files:
        if path.suffix.lower() != ".fbx":
            continue
        bpy.ops.object.select_all(action="SELECT")
        bpy.ops.object.delete(use_global=False)
        try:
            bpy.ops.import_scene.fbx(filepath=str(path))
            meshes = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]
            armatures = [obj for obj in bpy.context.scene.objects if obj.type == "ARMATURE"]
            report["packs"][pack.name]["models"].append({
                "path": str(path.relative_to(root)),
                "mesh_count": len(meshes),
                "armature_count": len(armatures),
                "meshes": [{
                    "name": obj.name,
                    "triangles": sum(len(poly.vertices) - 2 for poly in obj.data.polygons),
                    "materials": [slot.material.name if slot.material else None for slot in obj.material_slots],
                    "dimensions": list(obj.dimensions),
                    "location": list(obj.location),
                } for obj in meshes],
            })
        except Exception as error:
            report["packs"][pack.name]["models"].append({"path": str(path.relative_to(root)), "error": str(error)})

output = project / "Saved" / "FabAudit.json"
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(json.dumps(report, indent=2), encoding="utf-8")
print("FAB_AUDIT " + str(output))
