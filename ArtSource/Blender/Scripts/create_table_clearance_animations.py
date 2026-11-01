"""Raise forearms onto the table without changing the mesh or rest skeleton."""
import bpy, math, json
from pathlib import Path
from mathutils import Vector, Matrix

root = Path.cwd()
out = root / 'ArtSource/Blender/Exports/Characters/TableClearance'
out.mkdir(parents=True, exist_ok=True)
report = []

def aim(bone, endpoint, target):
    origin = bone.head.copy()
    rotation = (endpoint-origin).rotation_difference(target-origin)
    bone.matrix = Matrix.Translation(origin) @ rotation.to_matrix().to_4x4() @ Matrix.Translation(-origin) @ bone.matrix
    bpy.context.view_layer.update()

for clip, kind, duration in [('Idle_Young','Young',6.7),('Idle_Mature','Mature',7.3),('Idle_Elder','Elder',8.1),('PlayDomino','Mature',.9),('Shuffle','Mature',2.2)]:
    source = root / f'ArtSource/Blender/Working/Characters/VisualGapClosure/SK_V2_Seated_{kind}.blend'
    if not source.exists():
        source = root / f'ArtSource/Blender/Working/Characters/VisualGap/SK_V2_Seated_{kind}.blend'
    bpy.ops.wm.open_mainfile(filepath=str(source))
    arm = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
    arm.animation_data_clear()
    baseline = {b.name:b.matrix_basis.copy() for b in arm.pose.bones}
    scene = bpy.context.scene
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 0, round(duration*30)
    arm.animation_data_create()
    arm.animation_data.action = bpy.data.actions.new('A_V2_'+clip)
    lowest = 999
    for frame in range(scene.frame_end+1):
        scene.frame_set(frame)
        for bone in arm.pose.bones:
            bone.matrix_basis = baseline[bone.name]
        bpy.context.view_layer.update()
        t = frame / scene.frame_end
        if clip.startswith('Idle_'):
            breath = math.sin(t*math.tau)
            glance = max(0,math.sin(t*math.tau+{'Elder':1,'Mature':2,'Young':3}[kind]*1.73))**8
            for name, angles in [('CC_Base_Spine02',(.0027*breath,0,.0010*breath)),
                                 ('CC_Base_Head',(.006*breath+.012*glance,(.045 if kind!='Elder' else -.035)*glance,.002*breath))]:
                bone=arm.pose.bones[name]
                origin=bone.head.copy()
                x,y,z=angles
                rotation=Matrix.Rotation(x,4,'X')@Matrix.Rotation(y,4,'Y')@Matrix.Rotation(z,4,'Z')
                bone.matrix=Matrix.Translation(origin)@rotation@Matrix.Translation(-origin)@bone.matrix
                bpy.context.view_layer.update()
        reach = math.sin(math.pi*t)**2 if clip in ('Shuffle','PlayDomino') else 0
        for side, sign in [('L',1),('R',-1)]:
            upper, fore, hand = [arm.pose.bones[f'CC_Base_{side}_{n}'] for n in ('Upperarm','Forearm','Hand')]
            shoulder, elbow, wrist = upper.head.copy(), fore.head.copy(), hand.head.copy()
            movement = reach if clip == 'Shuffle' or side == 'R' else 0
            target = Vector((sign*(18+3*math.sin(t*4*math.pi)*movement),134.5,38+12*movement))
            l1, l2 = (elbow-shoulder).length, (wrist-elbow).length
            axis = (target-shoulder).normalized()
            distance = min((target-shoulder).length,(l1+l2)*.985)
            target = shoulder+axis*distance
            pole = Vector((sign, .3, 0))
            pole = (pole-axis*pole.dot(axis)).normalized()
            along = (l1*l1-l2*l2+distance*distance)/(2*distance)
            desired_elbow = shoulder+axis*along+pole*math.sqrt(max(0,l1*l1-along*along))
            aim(upper,fore.head.copy(),desired_elbow)
            aim(fore,hand.head.copy(),target)
            # Keep the hand along the tabletop, avoiding hanging fingers.
            aim(hand,hand.tail.copy(),hand.head+Vector((0,0,10)))
            lowest = min(lowest,fore.head.y,hand.head.y,hand.tail.y)
        for bone in arm.pose.bones:
            bone.rotation_mode = 'QUATERNION'
            for channel in ('location','rotation_quaternion','scale'):
                bone.keyframe_insert(data_path=channel,frame=frame)
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=str(out/f'A_V2_{clip}.fbx'),use_selection=True,object_types={'ARMATURE'},
        apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',
        add_leaf_bones=False,use_armature_deform_only=True,bake_anim=True,bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,bake_anim_step=1)
    report.append({'clip':clip,'lowest_elbow_wrist_cm':lowest-53,'bones':len(arm.pose.bones)})
(out/'manifest.json').write_text(json.dumps(report,indent=2))
