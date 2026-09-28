"""Build a budgeted, rigged seated derivative of CartoonGameMan for Stage 5."""

import json
from pathlib import Path

import bpy
from mathutils import Matrix, Vector


project = Path.cwd()
source = project / "ArtSource/Fab/Characters/CartoonGameMan/free_cartoon_game_man_character_rigged/source/Jake.fbx"
output = project / "ArtSource/Blender/Exports/Characters/Stage5"
output.mkdir(parents=True, exist_ok=True)

bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
bpy.ops.import_scene.fbx(filepath=str(source), use_anim=False)

armature = next(obj for obj in bpy.context.scene.objects if obj.type == "ARMATURE")
armature.animation_data_clear()
for mesh_object in (obj for obj in bpy.context.scene.objects if obj.type == "MESH"):
    if mesh_object.data.shape_keys:
        mesh_object.shape_key_clear()
for pose_bone in armature.pose.bones:
    pose_bone.matrix_basis.identity()


def aim_bone(bone_name, target):
    """Rotate one pose bone in armature space while preserving its head."""
    bpy.context.view_layer.update()
    bone = armature.pose.bones[bone_name]
    origin = bone.head.copy()
    current = (bone.tail - origin).normalized()
    desired = (Vector(target) - origin).normalized()
    rotation = current.rotation_difference(desired).to_matrix().to_4x4()
    bone.matrix = Matrix.Translation(origin) @ rotation @ Matrix.Translation(-origin) @ bone.matrix
    bpy.context.view_layer.update()


# Aim the large limb segments explicitly. The source rig uses separated twist
# bones, so endpoint IK produces poor knees/elbows; rotating the deform chains
# in armature space gives a stable seated silhouette for the default rest pose.
aim_bone("CC_Base_L_Thigh", (8.0, 95.0, 55.0))
aim_bone("CC_Base_R_Thigh", (-8.0, 95.0, 55.0))
aim_bone("CC_Base_L_Calf", (8.0, 52.0, 48.0))
aim_bone("CC_Base_R_Calf", (-8.0, 52.0, 48.0))
aim_bone("CC_Base_L_Foot", (8.0, 50.0, 67.0))
aim_bone("CC_Base_R_Foot", (-8.0, 50.0, 67.0))
aim_bone("CC_Base_L_Upperarm", (27.0, 119.0, 28.0))
aim_bone("CC_Base_R_Upperarm", (-27.0, 119.0, 28.0))
aim_bone("CC_Base_L_Forearm", (13.0, 107.0, 35.0))
aim_bone("CC_Base_R_Forearm", (-13.0, 107.0, 35.0))

bpy.context.view_layer.update()
solved_debug = {
    name: {
        "head": [round(value, 3) for value in armature.pose.bones[name].head],
        "tail": [round(value, 3) for value in armature.pose.bones[name].tail],
    }
    for name in ("CC_Base_L_Thigh", "CC_Base_L_Calf", "CC_Base_L_Foot", "CC_Base_L_Upperarm", "CC_Base_L_Forearm", "CC_Base_L_Hand")
}
# Bake the evaluated skinned coordinates into the mesh before converting the
# solved pose into the armature rest pose. This retains vertex groups and makes
# the exported skeletal mesh sit by default without a runtime animation asset.
depsgraph = bpy.context.evaluated_depsgraph_get()
for mesh_object in (obj for obj in bpy.context.scene.objects if obj.type == "MESH"):
    evaluated = mesh_object.evaluated_get(depsgraph)
    evaluated_mesh = evaluated.to_mesh(preserve_all_data_layers=True, depsgraph=depsgraph)
    if len(evaluated_mesh.vertices) != len(mesh_object.data.vertices):
        raise RuntimeError("Unexpected topology change while baking " + mesh_object.name)
    for source_vertex, posed_vertex in zip(mesh_object.data.vertices, evaluated_mesh.vertices):
        source_vertex.co = posed_vertex.co
    evaluated.to_mesh_clear()
    mesh_object.data.update()
bpy.context.view_layer.objects.active = armature
armature.select_set(True)
bpy.ops.object.mode_set(mode="POSE")
bpy.ops.pose.select_all(action="SELECT")
bpy.ops.pose.armature_apply(selected=False)
bpy.ops.object.mode_set(mode="OBJECT")

# Remove mouth interior geometry that is invisible at gameplay distance.
for name in ("CC_Base_Teeth", "CC_Base_Tongue"):
    obj = bpy.data.objects.get(name)
    if obj:
        bpy.data.objects.remove(obj, do_unlink=True)

palette = {}
for name, color, roughness in (
    ("M_Stage5_Skin", (0.46, 0.24, 0.14, 1.0), 0.72),
    ("M_Stage5_Upper", (0.055, 0.12, 0.15, 1.0), 0.78),
    ("M_Stage5_Lower", (0.035, 0.045, 0.055, 1.0), 0.84),
    ("M_Stage5_Hair", (0.018, 0.012, 0.009, 1.0), 0.7),
    ("M_Stage5_Eyes", (0.72, 0.72, 0.66, 1.0), 0.5),
):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    mat.roughness = roughness
    palette[name] = mat


def replace_materials(obj, names, preserve_eyelash=False):
    old_names = [slot.material.name if slot.material else "" for slot in obj.material_slots]
    old_indices = [poly.material_index for poly in obj.data.polygons]
    obj.data.materials.clear()
    for name in names:
        obj.data.materials.append(palette[name])
    for poly, old_index in zip(obj.data.polygons, old_indices):
        old_name = old_names[old_index] if old_index < len(old_names) else ""
        poly.material_index = 1 if preserve_eyelash and "Eyelash" in old_name else 0


mesh_settings = {
    "CC_Base_Body": (0.56, ["M_Stage5_Skin", "M_Stage5_Hair"], True),
    "TrendyLongSleevesShirt_v01_7902_Shape": (0.48, ["M_Stage5_Upper"], False),
    "Pants_14249_Shape": (0.48, ["M_Stage5_Lower"], False),
    "hnsshoes_6176_Shape": (0.55, ["M_Stage5_Lower"], False),
    "RL_HairMesh": (0.42, ["M_Stage5_Hair"], False),
    "CC_Base_Eye": (1.0, ["M_Stage5_Eyes"], False),
}

source_triangles = 105357
for name, (ratio, materials, preserve_eyelash) in mesh_settings.items():
    obj = bpy.data.objects.get(name)
    if not obj:
        continue
    replace_materials(obj, materials, preserve_eyelash)
    if ratio < 1.0:
        modifier = obj.modifiers.new("Stage5AndroidLOD0", "DECIMATE")
        modifier.ratio = ratio
        modifier.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
        while obj.modifiers.find(modifier.name) > 0:
            bpy.ops.object.modifier_move_up(modifier=modifier.name)
        bpy.ops.object.modifier_apply(modifier=modifier.name)
        obj.select_set(False)

meshes = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]
triangles = sum(sum(max(0, len(poly.vertices) - 2) for poly in obj.data.polygons) for obj in meshes)

bpy.ops.object.select_all(action="DESELECT")
armature.select_set(True)
for obj in meshes:
    obj.select_set(True)
bpy.context.view_layer.objects.active = armature

fbx_path = output / "SK_V2_CartoonGameMan_Seated.fbx"
bpy.ops.export_scene.fbx(
    filepath=str(fbx_path),
    use_selection=True,
    object_types={"ARMATURE", "MESH"},
    global_scale=1.0,
    apply_unit_scale=True,
    apply_scale_options="FBX_SCALE_UNITS",
    axis_forward="-Y",
    axis_up="Z",
    use_space_transform=True,
    bake_space_transform=False,
    add_leaf_bones=False,
    use_armature_deform_only=True,
    mesh_smooth_type="FACE",
    use_mesh_modifiers=True,
    use_triangles=True,
    bake_anim=False,
    embed_textures=False,
)

mins = Vector((min((obj.matrix_world @ v.co).x for obj in meshes for v in obj.data.vertices),
               min((obj.matrix_world @ v.co).y for obj in meshes for v in obj.data.vertices),
               min((obj.matrix_world @ v.co).z for obj in meshes for v in obj.data.vertices)))
maxs = Vector((max((obj.matrix_world @ v.co).x for obj in meshes for v in obj.data.vertices),
               max((obj.matrix_world @ v.co).y for obj in meshes for v in obj.data.vertices),
               max((obj.matrix_world @ v.co).z for obj in meshes for v in obj.data.vertices)))
report = {
    "source": str(source.relative_to(project)),
    "output": str(fbx_path.relative_to(project)),
    "source_triangles": source_triangles,
    "lod0_triangles": triangles,
    "mesh_count": len(meshes),
    "material_slots": sorted({slot.material.name for obj in meshes for slot in obj.material_slots if slot.material}),
    "bone_count": len(armature.data.bones),
    "bounds_m": [round(maxs.x - mins.x, 4), round(maxs.y - mins.y, 4), round(maxs.z - mins.z, 4)],
    "animations": 0,
    "pose": "Blender IK seated rest pose",
    "solved_debug": solved_debug,
}
(output / "main_opponent_manifest.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
print("STAGE5_MAIN_OPPONENT " + json.dumps(report))
