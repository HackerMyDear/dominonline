"""Shared, deterministic static-mesh setup and FBX export for Blender 5.2."""

import json
from pathlib import Path

import bpy
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[3]
WORKING = ROOT / "ArtSource" / "Blender" / "Working"
EXPORTS = ROOT / "ArtSource" / "Blender" / "Exports"


def reset_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = 1.0
    bpy.context.preferences.filepaths.save_version = 0


def material(name, color):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1.0)
    mat.use_nodes = True
    mat.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value = (*color, 1.0)
    return mat


def box(name, dimensions, center, mat, bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(mat)
    if bevel:
        modifier = obj.modifiers.new("SoftEdges", "BEVEL")
        modifier.width = bevel
        modifier.segments = 2
        bpy.ops.object.modifier_apply(modifier=modifier.name)
        modifier = obj.modifiers.new("WeightedNormals", "WEIGHTED_NORMAL")
        modifier.keep_sharp = True
        bpy.ops.object.modifier_apply(modifier=modifier.name)
    return obj


def finish(name, category, parts, pivot, expected_dimensions):
    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = name
    obj.data.name = name + "_Mesh"

    # Joining keeps the active part's origin. Preserve world-space geometry when
    # moving that origin to the required asset pivot.
    pivot = Vector(pivot)
    for vertex in obj.data.vertices:
        vertex.co += obj.location - pivot
    obj.location = (0.0, 0.0, 0.0)
    bpy.context.view_layer.update()

    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(island_margin=0.015)
    bpy.ops.object.mode_set(mode="OBJECT")
    obj.data.uv_layers.active.name = "UV0"

    actual = tuple(round(value, 6) for value in obj.dimensions)
    expected = tuple(expected_dimensions)
    if any(abs(a - e) > 0.0001 for a, e in zip(actual, expected)):
        raise RuntimeError(f"{name}: dimensions {actual} != {expected}")
    if any(abs(value) > 0.000001 for value in obj.location):
        raise RuntimeError(f"{name}: pivot is not at origin")

    working_dir = WORKING / category
    export_dir = EXPORTS / category
    working_dir.mkdir(parents=True, exist_ok=True)
    export_dir.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(working_dir / (name + ".blend")))

    bpy.ops.export_scene.fbx(
        filepath=str(export_dir / (name + ".fbx")),
        use_selection=True,
        object_types={"MESH"},
        global_scale=1.0,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        axis_forward="-Y",
        axis_up="Z",
        use_space_transform=True,
        bake_space_transform=False,
        use_mesh_modifiers=True,
        use_triangles=True,
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        bake_anim=False,
        path_mode="AUTO",
        embed_textures=False,
    )
    manifest = {
        "name": name,
        "dimensions_m": actual,
        "pivot": "center" if category == "Domino" else "floor_center",
        "material_slots": [mat.name for mat in obj.data.materials],
        "uv_channels": [layer.name for layer in obj.data.uv_layers],
        "blender_version": bpy.app.version_string,
    }
    (export_dir / (name + ".json")).write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print("ASSET_OK", json.dumps(manifest, sort_keys=True))
