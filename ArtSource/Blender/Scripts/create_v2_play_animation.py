"""Bake a 0.9s seated right-arm tile gesture; source mesh/rig remain untouched."""
import bpy, sys, json, math
from pathlib import Path
from mathutils import Vector, Matrix

project = Path(sys.argv[sys.argv.index('--') + 1])
source = project / 'ArtSource/Blender/Exports/Characters/Stage5/SK_V2_CartoonGameMan_Seated.fbx'
dest = project / 'ArtSource/Blender/Exports/Characters/Stage6'
dest.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(source))
rig = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
scene = bpy.context.scene
scene.render.fps = 30
scene.frame_start, scene.frame_end = 1, 28
rest = {b.name: b.matrix.copy() for b in rig.pose.bones}
debug = {b.name: {'head': list(b.head), 'tail': list(b.tail)} for b in rig.pose.bones if b.name in ('CC_Base_R_Upperarm','CC_Base_R_Forearm','CC_Base_R_Hand')}
for frame in range(1, 29):
    scene.frame_set(frame)
    # Hold the reach briefly at release, then return exactly to the rest pose.
    t = (frame - 1) / 30
    amount = min(t / .30, 1) if t < .48 else max(0, (0.9 - t) / .42)
    amount = amount * amount * (3 - 2 * amount)
    for bone in rig.pose.bones:
        bone.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    for name, offset in [('CC_Base_R_Upperarm', Vector((0, -3, 16))), ('CC_Base_R_Forearm', Vector((0, 20, 20)))]:
        bone = rig.pose.bones[name]
        direction = bone.tail - bone.head
        target = direction + offset * amount
        rot = direction.rotation_difference(target.normalized())
        matrix = rot.to_matrix().to_4x4() @ bone.matrix
        matrix.translation = bone.head
        bone.matrix = matrix
        bpy.context.view_layer.update()
    for bone in rig.pose.bones:
        bone.rotation_mode = 'QUATERNION'
        bone.keyframe_insert(data_path='location', frame=frame)
        bone.keyframe_insert(data_path='rotation_quaternion', frame=frame)
        bone.keyframe_insert(data_path='scale', frame=frame)
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.export_scene.fbx(filepath=str(dest/'A_V2_PlayDomino.fbx'), use_selection=True,
    object_types={'ARMATURE'}, add_leaf_bones=False, use_armature_deform_only=True,
    axis_forward='-Y', axis_up='Z', apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS',
    bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
    bake_anim_simplify_factor=0, bake_anim_step=1)
(dest/'play_animation_manifest.json').write_text(json.dumps({'source':str(source.relative_to(project)),
    'duration_seconds':.9,'fps':30,'frames':28,'bones':len(rig.pose.bones),
    'approach':'baked right upperarm/forearm reach; all other bones retain seated rest',
    'rest_right_arm':debug},indent=2))
