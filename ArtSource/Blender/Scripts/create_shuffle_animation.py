"""Offline two-arm reach/sweep bake on the unchanged 101-bone seated rig."""
import bpy, math
from pathlib import Path
from mathutils import Vector, Matrix

root=Path.cwd()
bpy.ops.wm.open_mainfile(filepath=str(root/'ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_Mature.blend'))
arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
arm.animation_data_clear()
baseline={b.name:b.matrix_basis.copy() for b in arm.pose.bones}
scene=bpy.context.scene;scene.render.fps=30;scene.frame_start=0;scene.frame_end=66
arm.animation_data_create();arm.animation_data.action=bpy.data.actions.new('A_V2_Shuffle')
names=['CC_Base_Spine02']+[f'CC_Base_{s}_{b}' for s in ('L','R') for b in ('Upperarm','Forearm','Hand')]

def aim(bone, endpoint, desired):
    origin=bone.head.copy()
    q=(endpoint-origin).rotation_difference(desired-origin)
    bone.matrix=Matrix.Translation(origin)@q.to_matrix().to_4x4()@Matrix.Translation(-origin)@bone.matrix
    bpy.context.view_layer.update()

for frame in range(67):
    scene.frame_set(frame)
    for b in arm.pose.bones:b.matrix_basis=baseline[b.name]
    bpy.context.view_layer.update()
    t=frame/66;reach=math.sin(math.pi*t)**.55;sweep=math.sin(4*math.pi*t)*reach
    spine=arm.pose.bones[names[0]];origin=spine.head.copy()
    spine.matrix=Matrix.Translation(origin)@Matrix.Rotation(.32*reach,4,'X')@Matrix.Translation(-origin)@spine.matrix
    bpy.context.view_layer.update()
    for side,sign in [('L',1),('R',-1)]:
        upper=arm.pose.bones[f'CC_Base_{side}_Upperarm'];fore=arm.pose.bones[f'CC_Base_{side}_Forearm'];hand=arm.pose.bones[f'CC_Base_{side}_Hand']
        shoulder=upper.head.copy();elbow=fore.head.copy();wrist=hand.head.copy()
        target=wrist.lerp(Vector((sign*(13+4*sweep),131.5,48+2*sweep*sign)),reach)
        l1=(elbow-shoulder).length;l2=(wrist-elbow).length
        axis=(target-shoulder).normalized();distance=min((target-shoulder).length,(l1+l2)*.985)
        target=shoulder+axis*distance
        pole=Vector((sign,0,0));pole=(pole-axis*pole.dot(axis)).normalized()
        along=(l1*l1-l2*l2+distance*distance)/(2*distance)
        desired_elbow=shoulder+axis*along+pole*math.sqrt(max(0,l1*l1-along*along))
        aim(upper,fore.head.copy(),desired_elbow)
        aim(fore,hand.head.copy(),target)
        hand.rotation_mode='QUATERNION'
        # The arm's posed hand orientation is retained to avoid wrist snapping.
    for name in names:
        b=arm.pose.bones[name];b.rotation_mode='QUATERNION';b.keyframe_insert(data_path='rotation_quaternion',frame=frame)
        b.keyframe_insert(data_path='location',frame=frame)
bpy.ops.object.select_all(action='DESELECT');arm.select_set(True);bpy.context.view_layer.objects.active=arm
bpy.ops.export_scene.fbx(filepath=str(root/'ArtSource/Blender/Exports/Characters/ReferencePolish/A_V2_Shuffle.fbx'),
    use_selection=True,object_types={'ARMATURE'},global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
    axis_forward='-Y',axis_up='Z',use_space_transform=True,bake_space_transform=False,add_leaf_bones=False,
    use_armature_deform_only=True,bake_anim=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,
    bake_anim_force_startend_keying=True,bake_anim_simplify_factor=0,bake_anim_step=1)
print('SHUFFLE_REACH_BAKE_PASS')
