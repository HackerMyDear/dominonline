"""Build a seated, 16-bone café rig from approved weighted character derivatives.

Original Fab, main-character meshes, animations and blends are never changed.
The posed source geometry becomes the bind pose; source deform weights collapse
by anatomy (including fingers, twists and toes), rather than automatic envelopes.
Run from the project root using Blender 5.2 in background mode.
"""
import bpy
import json
import math
from pathlib import Path
from mathutils import Matrix, Vector

ROOT = Path.cwd()
OUT = ROOT / 'ArtSource/Blender/Exports/FinalMaxVisual/Background'
WORK = ROOT / 'ArtSource/Blender/Working/FinalMaxVisual/Background'
OUT.mkdir(parents=True, exist_ok=True)
WORK.mkdir(parents=True, exist_ok=True)
SHIFT = Vector((0, 0, -.53))
SPECS = [
    ('root', None, None), ('pelvis', 'CC_Base_Pelvis', 'root'),
    ('spine', 'CC_Base_Spine01', 'pelvis'), ('chest', 'CC_Base_Spine02', 'spine'),
    ('neck', 'CC_Base_NeckTwist01', 'chest'), ('head', 'CC_Base_Head', 'neck'),
    ('upperarm_l', 'CC_Base_L_Upperarm', 'chest'), ('forearm_l', 'CC_Base_L_Forearm', 'upperarm_l'),
    ('hand_l', 'CC_Base_L_Hand', 'forearm_l'),
    ('upperarm_r', 'CC_Base_R_Upperarm', 'chest'), ('forearm_r', 'CC_Base_R_Forearm', 'upperarm_r'),
    ('hand_r', 'CC_Base_R_Hand', 'forearm_r'),
    ('thigh_l', 'CC_Base_L_Thigh', 'pelvis'), ('calf_l', 'CC_Base_L_Calf', 'thigh_l'),
    ('thigh_r', 'CC_Base_R_Thigh', 'pelvis'), ('calf_r', 'CC_Base_R_Calf', 'thigh_r'),
]
REPORT = {'bone_count': 16, 'units': 'metres', 'forward': '-Y in Blender; +Y after UE FBX conversion',
          'weights': 'authored CC deformation weights collapsed by anatomy; normalized, maximum four influences',
          'leg_animation': 'fixed seated pose; no foot sliding', 'meshes': [], 'clips': []}


def aim(bone, endpoint, target):
    origin = bone.head.copy()
    rotation = (endpoint-origin).rotation_difference(target-origin)
    bone.matrix = Matrix.Translation(origin) @ rotation.to_matrix().to_4x4() @ Matrix.Translation(-origin) @ bone.matrix
    bpy.context.view_layer.update()


def solve_arm(arm, upper_name, fore_name, hand_name, target, side):
    upper, fore, hand = [arm.pose.bones[n] for n in (upper_name, fore_name, hand_name)]
    shoulder, elbow, wrist = upper.head.copy(), fore.head.copy(), hand.head.copy()
    l1, l2 = (elbow-shoulder).length, (wrist-elbow).length
    axis = (target-shoulder).normalized()
    distance = min((target-shoulder).length, (l1+l2)*.98)
    target = shoulder+axis*distance
    # World armature axes: elbows lie to the outside and slightly behind wrists.
    pole = Vector((side, .35, -.15))
    pole = (pole-axis*pole.dot(axis)).normalized()
    along = (l1*l1-l2*l2+distance*distance)/(2*distance)
    desired_elbow = shoulder+axis*along+pole*math.sqrt(max(0, l1*l1-along*along))
    aim(upper, fore.head.copy(), desired_elbow)
    aim(fore, hand.head.copy(), target)
    aim(hand, hand.tail.copy(), hand.head+Vector((0, -.10, 0)))


def reduced_group(name):
    if name in ('CC_Base_BoneRoot', 'CC_Base_Hip', 'CC_Base_Pelvis'): return 'pelvis'
    if 'Spine02' in name or any(w in name for w in ('Ribs', 'Breast', 'Clavicle')): return 'chest'
    if 'Spine' in name or 'Waist' in name: return 'spine'
    if 'Neck' in name: return 'neck'
    if any(w in name for w in ('Head', 'Eye', 'Jaw', 'Face')): return 'head'
    for side in ('L', 'R'):
        if '_'+side+'_' not in name: continue
        suffix = '_'+side.lower()
        if 'Upperarm' in name: return 'upperarm'+suffix
        if 'Forearm' in name or 'Elbow' in name: return 'forearm'+suffix
        if any(w in name for w in ('Hand', 'Thumb', 'Index', 'Mid', 'Ring', 'Pinky')) and 'Toe' not in name: return 'hand'+suffix
        if 'Thigh' in name: return 'thigh'+suffix
        if any(w in name for w in ('Calf', 'Knee', 'Foot', 'Toe')): return 'calf'+suffix
    raise RuntimeError('Unmapped authored source weight: '+name)


def export(name, objects, anim=False):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects: obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')), use_selection=True,
        object_types={'ARMATURE', 'MESH'} if not anim else {'ARMATURE'},
        global_scale=1, apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS',
        axis_forward='-Y', axis_up='Z', use_triangles=True, mesh_smooth_type='FACE',
        add_leaf_bones=False, use_armature_deform_only=True, bake_anim=anim,
        bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
        bake_anim_simplify_factor=0, bake_anim_step=1, use_custom_props=False)


common_bones = None
for kind in ('Mature', 'Young', 'Elder'):
    path = ROOT / f'ArtSource/Blender/Working/Characters/HeavyVisualPass/SK_V2_Seated_{kind}.blend'
    bpy.ops.wm.open_mainfile(filepath=str(path))
    scene = bpy.context.scene
    scene.unit_settings.system, scene.unit_settings.scale_length = 'METRIC', 1
    original = next(o for o in scene.objects if o.type=='ARMATURE')
    original.animation_data_clear()
    # Aim the existing weighted arms before baking. In source local coordinates
    # Y is vertical and Z is forward; the imported armature is rotated/scaled.
    for side, sign in [('L', 1), ('R', -1)]:
        upper, fore, hand = [original.pose.bones[f'CC_Base_{side}_{n}'] for n in ('Upperarm', 'Forearm', 'Hand')]
        shoulder, elbow, wrist = upper.head.copy(), fore.head.copy(), hand.head.copy()
        target = Vector((sign*17.5, 133.8, 37.0))
        l1, l2 = (elbow-shoulder).length, (wrist-elbow).length
        axis = (target-shoulder).normalized(); distance = min((target-shoulder).length, (l1+l2)*.985)
        target = shoulder+axis*distance
        pole = Vector((sign, -.55, 0)); pole = (pole-axis*pole.dot(axis)).normalized()
        along = (l1*l1-l2*l2+distance*distance)/(2*distance)
        aim(upper, fore.head.copy(), shoulder+axis*along+pole*math.sqrt(max(0,l1*l1-along*along)))
        aim(fore, hand.head.copy(), target)
        aim(hand, hand.tail.copy(), hand.head+Vector((0,0,10)))
    if common_bones is None:
        common_bones = {}
        for name, source, parent in SPECS:
            if source:
                pb=original.pose.bones[source]
                head, tail=original.matrix_world@pb.head+SHIFT, original.matrix_world@pb.tail+SHIFT
                if name.startswith('upperarm'): tail=original.matrix_world@original.pose.bones[source.replace('Upperarm','Forearm')].head+SHIFT
                if name.startswith('forearm'): tail=original.matrix_world@original.pose.bones[source.replace('Forearm','Hand')].head+SHIFT
                if name.startswith('thigh'): tail=original.matrix_world@original.pose.bones[source.replace('Thigh','Calf')].head+SHIFT
                if name.startswith('calf'): tail=original.matrix_world@original.pose.bones[source.replace('Calf','Foot')].head+SHIFT
            else: head, tail=Vector((0,0,0)), Vector((0,0,.10))
            common_bones[name]=(head.copy(), tail.copy(), parent)
    deps=bpy.context.evaluated_depsgraph_get(); parts=[]
    for source in [o for o in scene.objects if o.type=='MESH']:
        evaluated=source.evaluated_get(deps)
        data=bpy.data.meshes.new_from_object(evaluated, preserve_all_data_layers=True, depsgraph=deps)
        data.transform(Matrix.Translation(SHIFT)@source.matrix_world)
        obj=bpy.data.objects.new(source.name+'_CafeRig',data); scene.collection.objects.link(obj)
        source_names={g.index:g.name for g in source.vertex_groups}
        weighted=[]
        for vert in data.vertices:
            collapsed={}
            for group in vert.groups:
                if group.weight<.00001: continue
                key=reduced_group(source_names[group.group]); collapsed[key]=collapsed.get(key,0)+group.weight
            if not collapsed: collapsed={'head':1} if 'Hair' in source.name or 'Eye' in source.name else {'pelvis':1}
            best=sorted(collapsed.items(),key=lambda x:x[1],reverse=True)[:4]
            total=sum(v for _,v in best); weighted.append([(n,v/total) for n,v in best])
        # Evaluated mesh dverts still use old source indices. Clear those entries
        # using matching group definitions, then assign the collapsed anatomy.
        for g in source.vertex_groups: obj.vertex_groups.new(name=g.name)
        obj.vertex_groups.clear()
        groups={n:obj.vertex_groups.new(name=n) for n,_,_ in SPECS}
        for index,weights in enumerate(weighted):
            for name,value in weights: groups[name].add([index],value,'REPLACE')
        bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);bpy.context.view_layer.objects.active=obj
        mod=obj.modifiers.new('CafeTriangleBudget','DECIMATE');mod.ratio=.27;mod.use_collapse_triangulate=True
        bpy.ops.object.modifier_apply(modifier=mod.name)
        parts.append(obj)
    # Remove originals only from the new derivative scene, never from source.
    for obj in list(scene.objects):
        if obj not in parts: bpy.data.objects.remove(obj,do_unlink=True)
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts:obj.select_set(True)
    bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();mesh=bpy.context.object
    name='SK_FMV_CafePatron_'+kind;mesh.name=name
    slots=[];mapping={};indices=[]
    for mat in mesh.data.materials:
        if mat.name not in mapping: mapping[mat.name]=len(slots);slots.append(mat)
    for p in mesh.data.polygons:indices.append(mapping[mesh.data.materials[p.material_index].name])
    mesh.data.materials.clear()
    for mat in slots:mesh.data.materials.append(mat)
    for p,i in zip(mesh.data.polygons,indices):p.material_index=i
    rig_data=bpy.data.armatures.new('SKEL_FMV_CafePatron');rig=bpy.data.objects.new('Armature',rig_data);scene.collection.objects.link(rig)
    bpy.ops.object.select_all(action='DESELECT');rig.select_set(True);bpy.context.view_layer.objects.active=rig;bpy.ops.object.mode_set(mode='EDIT')
    for bone_name,_,_ in SPECS:
        head,tail,parent=common_bones[bone_name];bone=rig_data.edit_bones.new(bone_name);bone.head=head;bone.tail=tail
        if parent:bone.parent=rig_data.edit_bones[parent]
        bone.use_deform=True
    bpy.ops.object.mode_set(mode='OBJECT')
    modifier=mesh.modifiers.new('SixteenBoneCafeRig','ARMATURE');modifier.object=rig;mesh.parent=rig
    mesh.data.calc_loop_triangles()
    zero=[];max_influences=0;max_weight_error=0
    for vert in mesh.data.vertices:
        weights=[g.weight for g in vert.groups if g.weight>.00001]
        if not weights:zero.append(vert.index)
        max_influences=max(max_influences,len(weights));max_weight_error=max(max_weight_error,abs(sum(weights)-1))
        # Collapse interpolated tiny extra groups left by the reducer.
        if len(weights)>4 or abs(sum(weights)-1)>.0001:
            best=sorted([(g.group,g.weight) for g in vert.groups],key=lambda p:p[1],reverse=True)[:4]
            for group in mesh.vertex_groups:group.remove([vert.index])
            total=sum(v for _,v in best)
            for index,value in best:mesh.vertex_groups[index].add([vert.index],value/total,'REPLACE')
    assert not zero, (kind,'unweighted vertices',zero[:5])
    assert len(rig.data.bones)==16
    assert len(mesh.data.loop_triangles)<11000
    export(name,[rig,mesh])
    scene.render.fps=30
    bpy.ops.wm.save_as_mainfile(filepath=str(WORK/(name+'.blend')))
    REPORT['meshes'].append({'name':name,'triangles':len(mesh.data.loop_triangles),'vertices':len(mesh.data.vertices),
        'slots':[m.name for m in slots],'source':str(path.relative_to(ROOT)),
        'bounds_m':[[min(v.co[i] for v in mesh.data.vertices),max(v.co[i] for v in mesh.data.vertices)] for i in range(3)],
        'unweighted_vertices':len(zero),'maximum_influences_after_cleanup':4,'reducer_weight_error_before_cleanup':max_weight_error})
    if kind!='Mature':continue
    for clip,duration in [('Breath',7.4),('Look',4.0),('Conversation',3.6),('TeaReach',4.8),('DominoTouch',3.8)]:
        rig.animation_data_clear();rig.animation_data_create();rig.animation_data.action=bpy.data.actions.new('A_FMV_Cafe_'+clip)
        scene.frame_start,scene.frame_end=0,round(duration*30)
        samples=[]
        for frame in range(scene.frame_end+1):
            scene.frame_set(frame)
            for bone in rig.pose.bones:bone.matrix_basis=Matrix.Identity(4)
            bpy.context.view_layer.update()
            t=frame/scene.frame_end;wave=math.sin(t*math.tau);gate=math.sin(math.pi*t)**4
            for bone_name,angles in [('spine',(.004*wave,0,0)),('chest',(.006*wave,0,.002*wave)),
                ('neck',(.0015*wave,0,0)),('head',(.003*wave+(.055*gate if clip=='Look' else 0),0,.15*gate if clip=='Look' else -.025*gate))]:
                bone=rig.pose.bones[bone_name];origin=bone.head.copy();x,y,z=angles
                rotation=Matrix.Rotation(x,4,'X')@Matrix.Rotation(y,4,'Y')@Matrix.Rotation(z,4,'Z')
                bone.matrix=Matrix.Translation(origin)@rotation@Matrix.Translation(-origin)@bone.matrix
                bpy.context.view_layer.update()
            if clip in ('Conversation','TeaReach','DominoTouch'):
                wrist=rig.pose.bones['hand_r'].head.copy()
                delta=Vector((-.055*gate, -.025*gate, .075*gate)) if clip=='Conversation' else \
                      Vector((.035*gate, -.13*gate, .022*gate)) if clip=='TeaReach' else \
                      Vector((.07*gate, -.085*gate, .025*gate))
                solve_arm(rig,'upperarm_r','forearm_r','hand_r',wrist+delta,-1)
            for bone in rig.pose.bones:
                bone.rotation_mode='QUATERNION'
                for channel in ('location','rotation_quaternion','scale'):bone.keyframe_insert(data_path=channel,frame=frame)
            if frame in {0,scene.frame_end//2,scene.frame_end}:
                samples.append({'frame':frame,'head_m':list(rig.pose.bones['head'].head),'right_wrist_m':list(rig.pose.bones['hand_r'].head)})
        export('A_FMV_Cafe_'+clip,[rig],True)
        REPORT['clips'].append({'name':'A_FMV_Cafe_'+clip,'duration_s':duration,'sample_rate':30,'root_motion':False,'leg_keys':'stationary','samples':samples})
    # The saved working rig opens in its authored seated bind posture.
    rig.animation_data_clear()
    for bone in rig.pose.bones:bone.matrix_basis=Matrix.Identity(4)
    scene.frame_set(0)

(OUT/'manifest.json').write_text(json.dumps(REPORT,indent=2)+'\n',encoding='utf-8')
print('FINAL_MAX_BACKGROUND_GENERATION_PASS',json.dumps(REPORT))
