"""Generate the isolated Phase B chair derivative with two authored static LODs.

Run with Blender 5.2 in background mode:
  blender --background --factory-startup --python-exit-code 1 --python create_phase_b_armrest_chair.py

The original chair, character rigs, animation clips and Unreal assets are read-only.
Units, floor-center pivot, FBX axes and seat contact height match the original chair.
The two LOD collections in the new .blend are the complete editable source.
"""

import hashlib
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parents[3]
NAME = "SM_B_HeroArmrestChair"
WORKING = ROOT / "ArtSource/Blender/Working/PhaseB/HeroChairs"
EXPORTS = ROOT / "ArtSource/Blender/Exports/PhaseB/HeroChairs"
MATERIAL_NAMES = ("M_B_ChairWalnut", "M_B_ChairUpholstery")
SEAT_TOP = 0.486
ARM_TOP = 0.660
UV_METERS_PER_UNIT = 2.0


def reset():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = 1.0
    bpy.context.preferences.filepaths.save_version = 0


def make_material(name, color, roughness):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1.0)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*color, 1.0)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Metallic"].default_value = 0.0
    return mat


def finish_part(obj, material, bevel, segments, grain_axis, uv_seed):
    """Preserve local structural grain instead of a generic smart UV projection."""
    obj.data.materials.append(material)
    if bevel:
        mod = obj.modifiers.new("JoineryEdgeRadius", "BEVEL")
        mod.width = bevel
        mod.segments = segments
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=mod.name)
    for layer in list(obj.data.uv_layers):
        obj.data.uv_layers.remove(layer)
    uv = obj.data.uv_layers.new(name="UV0")
    offset_u = ((uv_seed * 7) % 19) / 19.0
    offset_v = ((uv_seed * 11) % 23) / 23.0
    for polygon in obj.data.polygons:
        normal_axis = max(range(3), key=lambda i: abs(polygon.normal[i]))
        # Side faces follow the physical member length. Small end caps project
        # across the member; a separate end-grain texture is deliberately absent.
        long_axis = grain_axis if normal_axis != grain_axis else (grain_axis + 1) % 3
        cross_axis = next(i for i in range(3) if i not in (normal_axis, long_axis))
        for loop_index in polygon.loop_indices:
            co = obj.data.vertices[obj.data.loops[loop_index].vertex_index].co
            uv.data[loop_index].uv = (
                co[cross_axis] / UV_METERS_PER_UNIT + offset_u,
                co[long_axis] / UV_METERS_PER_UNIT + offset_v,
            )
    # Weighted face normals keep broad timber faces flat while the small bevel
    # catches the existing cafe lights. No normal texture or extra section.
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    mod = obj.modifiers.new("JoineryWeightedNormals", "WEIGHTED_NORMAL")
    mod.keep_sharp = True
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=mod.name)
    obj["grain_longitudinal_axis"] = "XYZ"[grain_axis]
    obj["piece_role"] = obj.name
    return obj


def box(name, dims, center, material, bevel, segments, grain_axis, seed):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = dims
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish_part(obj, material, bevel, segments, grain_axis, seed)


def profile_extrusion(name, profile, depth, center, axis, material,
                      bevel, segments, grain_axis, seed):
    """Extrude a simple convex profile without a subdivision surface modifier."""
    vertices = []
    for side in (-depth / 2, depth / 2):
        for a, b in profile:
            if axis == 2:
                vertices.append((a, b, side))
            elif axis == 1:
                vertices.append((a, side, b))
            else:
                raise ValueError(axis)
    count = len(profile)
    faces = [tuple(range(count - 1, -1, -1)), tuple(range(count, 2 * count))]
    for index in range(count):
        following = (index + 1) % count
        faces.append((index, following, following + count, index + count))
    mesh = bpy.data.meshes.new(name + "_Mesh")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.location = center
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    # The X/Z profile extruded along Y has the opposite handedness to X/Y/Z.
    if axis == 1:
        for polygon in mesh.polygons:
            polygon.flip()
        mesh.update()
    return finish_part(obj, material, bevel, segments, grain_axis, seed)


def arm_profile(steps):
    half_width = 0.032
    # End behind the existing reference-pose sleeves; the front stays open for
    # approved tabletop-reaching poses without changing any character animation.
    front, back = -0.155, 0.180
    radius = 0.027
    points = []
    corners = ((half_width - radius, front + radius, -90),
               (half_width - radius, back - radius, 0),
               (-half_width + radius, back - radius, 90),
               (-half_width + radius, front + radius, 180))
    for x, y, start in corners:
        for index in range(steps + 1):
            angle = math.radians(start + index * 90 / steps)
            points.append((x + radius * math.cos(angle),
                           y + radius * math.sin(angle)))
    return points


def tapered_leg(name, x, y, material, segments, seed):
    # Mild taper with only 6mm foot splay, retaining the original floor footprint.
    top, bottom, z_top = 0.043, 0.031, 0.426
    foot_x, foot_y = math.copysign(0.006, x), math.copysign(0.006, y)
    vertices = []
    for z, width, dx, dy in ((0, bottom, foot_x, foot_y),
                            (z_top, top, 0, 0)):
        for px, py in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            vertices.append((px * width / 2 + dx, py * width / 2 + dy, z))
    faces = ((3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4),
             (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7))
    mesh = bpy.data.meshes.new(name + "_Mesh")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.location = (x, y, 0)
    bpy.context.view_layer.objects.active = obj
    return finish_part(obj, material, 0.0035, segments, 2, seed)


def bounds(obj):
    vertices = [obj.matrix_world @ vertex.co for vertex in obj.data.vertices]
    return {
        "min_m": [round(min(vertex[i] for vertex in vertices), 6) for i in range(3)],
        "max_m": [round(max(vertex[i] for vertex in vertices), 6) for i in range(3)],
    }


def make_lod(lod, wood, upholstery):
    segments = 2 if lod == 0 else 1
    prefix = f"LOD{lod}_"
    parts = []
    def member(name, dims, center, mat, bevel, axis):
        part = box(prefix + name, dims, center, mat, bevel, segments, axis, len(parts))
        parts.append(part)
        return part

    # These surfaces have exactly the original dimensions/contact elevations.
    member("SeatFrame", (0.440, 0.430, 0.045), (0, 0, 0.445), wood, 0.007, 0)
    member("SeatCushion", (0.385, 0.360, 0.018), (0, -0.005, 0.477),
           upholstery, 0.007, 1)
    for x in (-0.190, 0.190):
        for y in (-0.180, 0.180):
            parts.append(tapered_leg(prefix + f"Leg_{x}_{y}", x, y, wood, segments, len(parts)))
    for x in (-0.198, 0.198):
        member(f"BackPost_{x}", (0.044, 0.038, 0.350), (x, 0.180, 0.620),
               wood, 0.005, 2)
    # A restrained bowed crest references traditional tea-house joinery, without
    # ornamental high-poly carving or silhouette changes to the seated character.
    crest = [(-0.212, 0.735), (0.212, 0.735), (0.212, 0.790),
             (0.145, 0.800), (0.0, 0.805), (-0.145, 0.800), (-0.212, 0.790)]
    parts.append(profile_extrusion(prefix + "BackCrest", crest, 0.038,
                                  (0, 0.180, 0), 1, wood, 0.003, segments, 0, len(parts)))
    member("BackLowerRail", (0.372, 0.036, 0.032), (0, 0.181, 0.544), wood, 0.004, 0)
    member("BackUpholstery", (0.345, 0.030, 0.195), (0, 0.180, 0.6425),
           upholstery, 0.009, 2)
    member("FrontStretcher", (0.350, 0.025, 0.026), (0, -0.180, 0.220), wood, 0.003, 0)
    member("RearStretcher", (0.350, 0.025, 0.026), (0, 0.180, 0.220), wood, 0.003, 0)
    for x in (-0.190, 0.190):
        member(f"SideStretcher_{x}", (0.024, 0.335, 0.026), (x, 0, 0.230), wood, 0.003, 1)
    for x in (-0.245, 0.245):
        parts.append(profile_extrusion(prefix + f"ArmCap_{x}", arm_profile(3 if lod == 0 else 2),
                                      0.034, (x, 0, ARM_TOP - 0.017), 2,
                                      wood, 0.004, segments, 1, len(parts)))
    for x in (-0.228, 0.228):
        member(f"ArmFrontPost_{x}", (0.032, 0.032, 0.180), (x, -0.140, 0.538),
               wood, 0.004, 2)

    bpy.context.view_layer.update()
    pieces = {obj.name.removeprefix(prefix): bounds(obj) for obj in parts}
    bpy.ops.object.select_all(action="DESELECT")
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = NAME if lod == 0 else NAME + "_LOD1"
    obj.data.name = obj.name + "_Mesh"
    # Join retains the active seat origin; shift vertices to the preserved floor pivot.
    for vertex in obj.data.vertices:
        vertex.co += obj.location
    obj.location = (0, 0, 0)
    bpy.context.view_layer.update()
    # Export exactly two named slots in stable order, irrespective of join order.
    mats = list(obj.data.materials)
    indices = [MATERIAL_NAMES.index(mats[p.material_index].name) for p in obj.data.polygons]
    obj.data.materials.clear()
    obj.data.materials.append(wood)
    obj.data.materials.append(upholstery)
    for polygon, index in zip(obj.data.polygons, indices):
        polygon.material_index = index
    obj.data.calc_loop_triangles()
    triangles = len(obj.data.loop_triangles)
    per_slot = {name: sum(t.material_index == index for t in obj.data.loop_triangles)
                for index, name in enumerate(MATERIAL_NAMES)}
    assert triangles < (3000 if lod == 0 else 1600), triangles
    assert len(obj.data.uv_layers) == 1
    assert bounds(obj)["min_m"][2] == 0
    assert abs(bounds(obj)["max_m"][2] - 0.805) < 0.0001
    collection = bpy.data.collections.new(f"LOD{lod}_Export")
    bpy.context.scene.collection.children.link(collection)
    for original in list(obj.users_collection):
        original.objects.unlink(obj)
    collection.objects.link(obj)
    obj["floor_center_pivot"] = True
    obj["seat_contact_top_m"] = SEAT_TOP
    obj["arm_contact_top_m"] = ARM_TOP
    obj["lod_index"] = lod
    return obj, {"lod": lod, "triangles": triangles, "vertices": len(obj.data.vertices),
                 "triangles_by_slot": per_slot, "bounds": bounds(obj), "pieces": pieces,
                 "bevel_segments": segments, "uv_channels": ["UV0"]}


def export(obj, path):
    bpy.ops.object.select_all(action="DESELECT")
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={"MESH"},
                             global_scale=1.0, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_UNITS", axis_forward="-Y", axis_up="Z",
                             use_space_transform=True, bake_space_transform=False,
                             use_mesh_modifiers=True, use_triangles=True, mesh_smooth_type="FACE",
                             add_leaf_bones=False, bake_anim=False, path_mode="AUTO", embed_textures=False)


def main():
    reset()
    wood = make_material(MATERIAL_NAMES[0], (0.060, 0.036, 0.022), 0.58)
    upholstery = make_material(MATERIAL_NAMES[1], (0.110, 0.072, 0.043), 0.82)
    objects, reports = [], []
    for lod in (0, 1):
        obj, report = make_lod(lod, wood, upholstery)
        objects.append(obj)
        reports.append(report)
    WORKING.mkdir(parents=True, exist_ok=True)
    EXPORTS.mkdir(parents=True, exist_ok=True)
    # Only this derivative's directories are written. No original .blend is opened.
    for obj in objects:
        path = EXPORTS / (obj.name + ".fbx")
        export(obj, path)
    objects[1].hide_set(True)
    bpy.ops.object.select_all(action="DESELECT")
    objects[0].select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.wm.save_as_mainfile(filepath=str(WORKING / (NAME + ".blend")))
    manifest = {
        "name": NAME,
        "source_reference": "ArtSource/Blender/Working/Furniture/SM_V2_CafeChair_A.blend (read-only)",
        "blender_version": bpy.app.version_string,
        "pivot": "floor_center",
        "dimensions_m": [round(value, 6) for value in objects[0].dimensions],
        "axis_convention": "Blender rear +Y, front -Y; FBX forward -Y, up Z; units meters",
        "material_slots": list(MATERIAL_NAMES),
        "seat_cushion_top_m": SEAT_TOP,
        "arm_contact_top_m": ARM_TOP,
        "arm_interior_width_m": 0.426,
        "arm_cap_front_back_m": [-0.155, 0.180],
        "static_contact_scope": "Approved idle/play/shuffle and source reference poses; no new resting animation",
        "uv0": "Per-member longitudinal direction in V, cross-member U; 2 meters per UV unit",
        "wood_shader_contract": "M_B_HeroWalnut sample coordinates (UV.V*3, UV.U*12)",
        "end_grain_limitation": "Small member caps project the same walnut; no dedicated end-grain texture",
        "collisions": "Visual-only derivative; no added gameplay collision",
        "animation_scope": "No animation assets, rigs, IK or state machines read/write by generator",
        "lods": reports,
        "files": {},
    }
    for path in (WORKING / (NAME + ".blend"), EXPORTS / (NAME + ".fbx"),
                 EXPORTS / (NAME + "_LOD1.fbx")):
        manifest["files"][path.relative_to(ROOT).as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
    (EXPORTS / (NAME + ".json")).write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print("PHASE_B_ARMREST_CHAIR_READY", json.dumps({"lod_triangles": [r["triangles"] for r in reports],
                                                    "dimensions_m": manifest["dimensions_m"]}))


if __name__ == "__main__":
    main()
