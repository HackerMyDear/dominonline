"""Audit Stage 5 source character files without modifying them."""

import json
from pathlib import Path

import bpy


project = Path.cwd()


def clear_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)


def mesh_report(obj):
    triangles = sum(max(0, len(poly.vertices) - 2) for poly in obj.data.polygons)
    return {
        "name": obj.name,
        "triangles": triangles,
        "vertices": len(obj.data.vertices),
        "materials": [slot.material.name if slot.material else None for slot in obj.material_slots],
        "dimensions_m": [round(value, 4) for value in obj.dimensions],
        "shape_keys": len(obj.data.shape_keys.key_blocks) if obj.data.shape_keys else 0,
        "armature": next((mod.object.name for mod in obj.modifiers if mod.type == "ARMATURE" and mod.object), None),
    }


def scene_report(label):
    meshes = [mesh_report(obj) for obj in bpy.context.scene.objects if obj.type == "MESH"]
    armatures = []
    for obj in bpy.context.scene.objects:
        if obj.type == "ARMATURE":
            key_names = [
                "CC_Base_BoneRoot", "CC_Base_Hip", "CC_Base_Pelvis",
                "CC_Base_L_Thigh", "CC_Base_L_Calf", "CC_Base_L_Foot",
                "CC_Base_R_Thigh", "CC_Base_R_Calf", "CC_Base_R_Foot",
                "CC_Base_Spine01", "CC_Base_Spine02", "CC_Base_Head",
                "CC_Base_L_Upperarm", "CC_Base_L_Forearm", "CC_Base_L_Hand",
                "CC_Base_R_Upperarm", "CC_Base_R_Forearm", "CC_Base_R_Hand",
            ]
            armatures.append({
                "name": obj.name,
                "bones": len(obj.data.bones),
                "bone_names": [bone.name for bone in obj.data.bones],
                "dimensions_m": [round(value, 4) for value in obj.dimensions],
                "actions": [action.name for action in bpy.data.actions],
                "object_matrix": [[round(value, 4) for value in row] for row in obj.matrix_world],
                "key_bones": {
                    name: {
                        "head": [round(value, 4) for value in obj.data.bones[name].head_local],
                        "tail": [round(value, 4) for value in obj.data.bones[name].tail_local],
                        "parent": obj.data.bones[name].parent.name if obj.data.bones[name].parent else None,
                    }
                    for name in key_names if name in obj.data.bones
                },
            })
    return {
        "label": label,
        "meshes": meshes,
        "mesh_count": len(meshes),
        "triangles": sum(item["triangles"] for item in meshes),
        "material_slot_count": sum(len(item["materials"]) for item in meshes),
        "unique_materials": sorted({name for item in meshes for name in item["materials"] if name}),
        "armatures": armatures,
    }


reports = []

clear_scene()
bpy.ops.import_scene.fbx(filepath=str(project / "ArtSource/Fab/Characters/CartoonGameMan/free_cartoon_game_man_character_rigged/source/Jake.fbx"))
reports.append(scene_report("CartoonGameMan_FBX"))

clear_scene()
bpy.ops.import_scene.fbx(filepath=str(project / "ArtSource/Fab/Characters/Sitting_people_x_5_11-72419306/fbx/sitting_people_x_5_11.fbx"))
reports.append(scene_report("SittingPeople5_FBX"))

out = project / "ArtSource/Blender/Exports/Characters/Stage5"
out.mkdir(parents=True, exist_ok=True)
(out / "audit.json").write_text(json.dumps(reports, indent=2) + "\n", encoding="utf-8")
print("STAGE5_AUDIT " + json.dumps(reports))
