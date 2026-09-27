"""Inspect the locally downloaded sitting people FBX without modifying it."""

import json
from pathlib import Path

import bpy


project = Path.cwd()
source = project / "ArtSource/Fab/Characters/Sitting_people_x_5_11-72419306/fbx/sitting_people_x_5_11.fbx"
bpy.ops.import_scene.fbx(filepath=str(source))
result = {"people": [], "images": []}
for obj in bpy.context.scene.objects:
    if obj.type != "MESH":
        continue
    material = obj.active_material
    result["people"].append({
        "name": obj.name,
        "triangles": sum(len(poly.vertices) - 2 for poly in obj.data.polygons),
        "materials": [slot.material.name if slot.material else None for slot in obj.material_slots],
        "dimensions_m": list(obj.dimensions),
        "location_m": list(obj.location),
        "bounds_local_m": [list(map(min, zip(*(v.co[:] for v in obj.data.vertices)))),
                           list(map(max, zip(*(v.co[:] for v in obj.data.vertices))))],
        "image_nodes": [
            {"name": node.name, "image": node.image.name if node.image else None,
             "size": list(node.image.size) if node.image else None}
            for mat_slot in obj.material_slots if mat_slot.material and mat_slot.material.use_nodes
            for node in mat_slot.material.node_tree.nodes if node.type == "TEX_IMAGE"
        ],
    })
for image in bpy.data.images:
    if image.type == "IMAGE":
        result["images"].append({"name": image.name, "size": list(image.size),
                                 "packed": bool(image.packed_file), "path": image.filepath})
output = project / "Saved/SittingPeopleAudit.json"
output.write_text(json.dumps(result, indent=2), encoding="utf-8")
print("SITTING_AUDIT " + str(output))
