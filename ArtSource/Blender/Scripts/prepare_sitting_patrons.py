"""Create small, reversible background-only derivatives from the Fab FBX."""

import json
from pathlib import Path

import bpy
from mathutils import Vector


project = Path.cwd()
source = project / "ArtSource/Fab/Characters/Sitting_people_x_5_11-72419306/fbx/sitting_people_x_5_11.fbx"
output = project / "ArtSource/Blender/Exports/Fab/Characters/SittingPeople"
output.mkdir(parents=True, exist_ok=True)
bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
bpy.ops.import_scene.fbx(filepath=str(source))
selected = {"001": 0.12, "003": 0.17}
manifest = []

for suffix, ratio in selected.items():
    obj = next(o for o in bpy.context.scene.objects if o.type == "MESH" and o.name.endswith(suffix))
    source_triangles = sum(len(poly.vertices) - 2 for poly in obj.data.polygons)
    image_nodes = [node for node in obj.active_material.node_tree.nodes if node.type == "TEX_IMAGE"]
    color = image_nodes[0].image
    texture_path = output / f"T_Fab_Patron_{suffix}_BaseColor.png"
    color.filepath_raw = str(texture_path)
    color.file_format = "PNG"
    color.save()

    # Move the imported geometry into a floor-centered local coordinate frame.
    world = obj.matrix_world.copy()
    obj.data = obj.data.copy()
    for vertex in obj.data.vertices:
        vertex.co = world @ vertex.co
    obj.matrix_world.identity()
    mins = Vector((min(v.co.x for v in obj.data.vertices),
                   min(v.co.y for v in obj.data.vertices),
                   min(v.co.z for v in obj.data.vertices)))
    maxs = Vector((max(v.co.x for v in obj.data.vertices),
                   max(v.co.y for v in obj.data.vertices),
                   max(v.co.z for v in obj.data.vertices)))
    floor_center = Vector(((mins.x + maxs.x) / 2, (mins.y + maxs.y) / 2, mins.z))
    for vertex in obj.data.vertices:
        vertex.co -= floor_center
    modifier = obj.modifiers.new("BackgroundLOD", "DECIMATE")
    modifier.ratio = ratio
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    triangles = sum(len(poly.vertices) - 2 for poly in obj.data.polygons)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    mesh_path = output / f"SM_Fab_Patron_{suffix}.fbx"
    bpy.ops.export_scene.fbx(
        filepath=str(mesh_path), use_selection=True, object_types={"MESH"},
        global_scale=1.0, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
        axis_forward="-Y", axis_up="Z", use_space_transform=True,
        bake_space_transform=False, use_mesh_modifiers=True, use_triangles=True,
        mesh_smooth_type="FACE", bake_anim=False, embed_textures=False)
    manifest.append({"source_mesh": obj.name, "source_triangles": source_triangles,
                     "export_triangles": triangles, "dimensions_m": list(obj.dimensions),
                     "mesh": str(mesh_path.relative_to(project)),
                     "base_color": str(texture_path.relative_to(project))})

(output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
print("FAB_PATRON_EXPORT " + json.dumps(manifest))
