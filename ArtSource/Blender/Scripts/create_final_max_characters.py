"""FinalMax character derivatives on the unchanged seated 101-bone rest rig.

Audited HeavyVisualPass geometry helpers are reused without executing that pass
or modifying its sources. Everything generated here is isolated in FinalMax.
"""
from pathlib import Path
import bpy, math, json, bmesh
from mathutils import Vector, Matrix, Quaternion

ROOT = Path.cwd()
helpers = (ROOT / 'ArtSource/Blender/Scripts/create_heavy_visual_characters.py').read_text()
helpers = helpers.split('\ngenerate_detail_textures()\nreport =')[0]
helpers = helpers.replace('Characters/HeavyVisualPass', 'Characters/FinalMax')
helpers = helpers.replace('Saved/Validation/HeavyVisualPass', 'Saved/Validation/FinalMaxVisual/CharacterDCC')
helpers = helpers.replace('T_Heavy_', 'T_FinalMax_')
helpers = helpers.replace('rough = .65 - .085 * forehead - .09 * nose', 'rough = .72 - .05 * forehead - .06 * nose')
helpers = helpers.replace('np.clip(rough + pores * .018, .48, .72)', 'np.clip(rough + pores * .014, .60, .77)')
helpers = helpers.replace('.63 + .09 * fibres', '.76 + .08 * fibres')
helpers = helpers.replace('radius < .118', 'radius < .103').replace('(.118 - radius)', '(.103 - radius)')
helpers = helpers.replace('radius < .050', 'radius < .043')
helpers = helpers.replace("'Heavy_'", "'FinalMax_'")
exec(compile(helpers, 'audited_heavy_character_helpers', 'exec'), globals())

SLOTS = ['M_Stage5_Skin','M_Stage5_Upper','M_Stage5_Lower','M_Stage5_Hair','M_Stage5_Eyes']
report = {'source_preserved':True, 'new_rest_bones':0, 'variants':[], 'animations':[],
          'palm_pose':'palms facing down, relaxed fingers, elbows near body',
          'contact_timing_seconds':{'release':.42,'authoritative_reveal':.65,'play_duration':.9,'shuffle_duration':2.2}}

def rotation_about(bone, rotation):
    origin = bone.head.copy()
    bone.matrix = Matrix.Translation(origin) @ rotation @ Matrix.Translation(-origin) @ bone.matrix
    bpy.context.view_layer.update()

def aim(bone, endpoint, target):
    origin = bone.head.copy()
    rotation_about(bone, (endpoint-origin).rotation_difference(target-origin).to_matrix().to_4x4())

def blend_smooth(t):
    t = min(1,max(0,t))
    return t*t*(3-2*t)

def source_arm_surface_indices():
    result={}
    for obj in [o for o in bpy.context.scene.objects if o.type=='MESH']:
        indices={g.index for g in obj.vertex_groups if 'Toe' not in g.name and any(word in g.name for word in
            ('Upperarm','Forearm','Hand','Thumb','Index','Mid','Ring','Pinky'))}
        keep=[v.index for v in obj.data.vertices if sum(g.weight for g in v.groups if g.group in indices)>.2]
        if keep: result[obj.name]=keep
    return result

def author_pose(arm, baseline, clip, kind, seconds, duration):
    for bone in arm.pose.bones: bone.matrix_basis=baseline[bone.name]
    bpy.context.view_layer.update()
    t=seconds/duration
    breath=math.sin(t*math.tau)
    reach=0
    if clip=='PlayDomino':
        # Peak hand extension coincides with the preserved .42 s release.
        reach=blend_smooth(seconds/.42) if seconds<=.42 else 1-blend_smooth((seconds-.42)/.48)
    elif clip=='Shuffle':
        reach=math.sin(math.pi*t)**2
    phase={'Young':2.8,'Mature':1.4,'Elder':.2}[kind]
    glance=max(0,math.sin(t*math.tau+phase))**10 if clip.startswith('Idle') else 0
    rotation_about(arm.pose.bones['CC_Base_Spine02'], Matrix.Rotation(.0025*breath+.024*reach,4,'X'))
    rotation_about(arm.pose.bones['CC_Base_Head'], Matrix.Rotation(.006*breath+.011*glance,4,'X') @
        Matrix.Rotation((.048 if kind=='Young' else -.042 if kind=='Elder' else .031)*glance,4,'Y'))
    for side,sign in [('L',1),('R',-1)]:
        upper,fore,hand=[arm.pose.bones[f'CC_Base_{side}_{n}'] for n in ('Upperarm','Forearm','Hand')]
        shoulder,elbow,wrist=upper.head.copy(),fore.head.copy(),hand.head.copy()
        move=reach if clip=='Shuffle' or side=='R' else 0
        # The hands sit just above the rail, with unequal resting positions.
        rest_z=29.8 if side=='R' else 31.5
        x=sign*(14.0 if kind=='Young' else 15.8 if kind=='Mature' else 13.5)
        z=rest_z+18*move
        if clip=='PlayDomino': x+=sign*(-8.5*move)
        elif clip=='Shuffle': x+=sign*(3.5*math.sin(t*math.pi*5+(0 if side=='R' else .7))*move)
        target=Vector((x,135.8+.45*breath+.65*move,z))
        l1,l2=(elbow-shoulder).length,(wrist-elbow).length
        axis=(target-shoulder).normalized()
        distance=min((target-shoulder).length,(l1+l2)*.975)
        target=shoulder+axis*distance
        pole=Vector((sign,-.80,-.10))
        pole=(pole-axis*pole.dot(axis)).normalized()
        along=(l1*l1-l2*l2+distance*distance)/(2*distance)
        desired_elbow=shoulder+axis*along+pole*math.sqrt(max(0,l1*l1-along*along))
        aim(upper,fore.head.copy(),desired_elbow)
        aim(fore,hand.head.copy(),target)
        # Set roll explicitly. A direction-only aim left the old palms vertical.
        forward=Vector((-sign*.15,0,1)).normalized()
        palm_x=Vector((0,-sign,0))
        across=palm_x.cross(forward).normalized()
        matrix=Matrix((palm_x,forward,across)).transposed().to_4x4()
        matrix.translation=hand.head.copy()
        hand.matrix=matrix
        bpy.context.view_layer.update()
        for finger in ('Index','Mid','Ring','Pinky','Thumb'):
            for segment in range(1,4):
                bone=arm.pose.bones.get(f'CC_Base_{side}_{finger}{segment}')
                if not bone: continue
                curl=(.10,.16,.10)[segment-1]*(.70 if finger=='Thumb' else 1)
                if clip=='Shuffle': curl*=1-.65*move
                if clip=='PlayDomino' and side=='R': curl+=.08*(1-move)
                bone.rotation_mode='QUATERNION'
                bone.rotation_quaternion=bone.rotation_quaternion @ Quaternion((0,0,1),-sign*curl)
        bpy.context.view_layer.update()

def export_animation(arm, clip, kind, duration):
    arm.animation_data_clear()
    baseline={b.name:b.matrix_basis.copy() for b in arm.pose.bones}
    scene=bpy.context.scene
    scene.render.fps=30
    scene.frame_start,scene.frame_end=0,round(duration*30)
    action=bpy.data.actions.new('A_V2_'+clip)
    arm.animation_data_create();arm.animation_data.action=action
    arm_indices=source_arm_surface_indices()
    surface_min=999; wrist_min=999; sample_count=0
    for frame in range(scene.frame_end+1):
        scene.frame_set(frame)
        author_pose(arm,baseline,clip,kind,frame/30,duration)
        # Evaluate every frame, including finger tips and sleeve surfaces, in
        # source rig centimetres. Hero rail top is 76 cm after the -53 cm offset.
        deps=bpy.context.evaluated_depsgraph_get()
        for name,indices in arm_indices.items():
            obj=bpy.data.objects[name];evaluated=obj.evaluated_get(deps);mesh=evaluated.to_mesh()
            transform=arm.matrix_world.inverted()@obj.matrix_world
            for index in indices:
                point=transform@mesh.vertices[index].co
                if point.z>32 and abs(point.x)<53.76:
                    surface_min=min(surface_min,point.y-53)
                    sample_count+=1
            evaluated.to_mesh_clear()
        wrist_min=min(wrist_min,*(arm.pose.bones[f'CC_Base_{s}_Hand'].head.y-53 for s in ('L','R')))
        for bone in arm.pose.bones:
            bone.rotation_mode='QUATERNION'
            for channel in ('location','rotation_quaternion','scale'):bone.keyframe_insert(data_path=channel,frame=frame)
    if surface_min<76.15: raise RuntimeError(f'{clip}: table rim clearance too low: {surface_min}')
    bpy.ops.object.select_all(action='DESELECT');arm.select_set(True);bpy.context.view_layer.objects.active=arm
    bpy.ops.export_scene.fbx(filepath=str(OUT/f'A_V2_{clip}.fbx'),use_selection=True,object_types={'ARMATURE'},
        apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',
        add_leaf_bones=False,use_armature_deform_only=True,bake_anim=True,bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0,bake_anim_step=1)
    result={'clip':clip,'duration_seconds':duration,'bones':101,'min_weighted_arm_surface_inside_rim_cm':surface_min,
        'minimum_wrist_height_cm':wrist_min,'rim_top_cm':76,'all_frames_checked':scene.frame_end+1,'weighted_vertex_samples':sample_count}
    report['animations'].append(result)
    print('FINAL_MAX_POSE_PASS '+json.dumps(result))
    # Restore the exact source baseline before generating another clip.
    arm.animation_data_clear()
    for bone in arm.pose.bones:bone.matrix_basis=baseline[bone.name]
    bpy.context.view_layer.update()

generate_detail_textures()
for kind in ('Young','Mature','Elder'):
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/f'ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_{kind}.blend'))
    bpy.context.preferences.filepaths.save_version=0
    arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE');arm.animation_data_clear()
    rest={b.name:[list(row) for row in b.matrix_local] for b in arm.data.bones}
    assert len(rest)==101
    body=bpy.data.objects['CC_Base_Body']
    smooth_and_relax_face(body,kind)
    # Anatomy-specific differences retain the original UV and skinning.
    for v in body.data.vertices:
        x,y,z=v.co
        if y<150:continue
        jaw=gauss(y,153.7,3.7)*gauss(abs(x),4.2,3.0)
        cheek=gauss(y,157.0,2.2)*gauss(abs(x),4.0,1.8)
        if kind=='Young': v.co.x*=1-.035*jaw;v.co.z+=.12*cheek
        elif kind=='Mature':v.co.x*=1+.030*jaw;v.co.z+=.20*cheek
        else:v.co.x*=1+.018*cheek;v.co.z-=.08*gauss(y,165.1,2.2)
    for obj in list(bpy.context.scene.objects):
        if obj.name in {'Young_SidePart','Mature_RecedingHair'}:bpy.data.objects.remove(obj,do_unlink=True)
        elif obj.name=='Elder_FlatCap':refine_cap(obj)
        elif obj.name=='Elder_CapPeak':
            # A shorter practical peak follows the forehead rather than a wide saucer.
            for v in obj.data.vertices:v.co.x*=.93;v.co.z=2.8+(v.co.z-2.8)*.72
            colour=obj.data.color_attributes.get('IdentityColor')
            for pixel in colour.data:pixel.color=(.052,.056,.049,1)
    hair=add_hair('FinalMax_'+kind+'_Hair',body,arm,kind,partial=kind!='Young')
    # Elder's forehead atlas contains hard painted zig-zag wrinkles. A small
    # vertex blend below the cap softens those without flattening eye sockets.
    if kind=='Elder':
        layer=body.data.color_attributes.get('IdentityColor')
        for loop in body.data.loops:
            x,y,z=body.data.vertices[loop.vertex_index].co
            if z>-.5 and abs(x)<6.3 and 163.0<y<167.3:
                value=.42*gauss(y,165.1,1.8)
                layer.data[loop.index].color[3]=max(layer.data[loop.index].color[3],value)
    for obj in bpy.context.scene.objects:
        if obj.type=='MESH':clear_custom_normals(obj)
    assert rest=={b.name:[list(row) for row in b.matrix_local] for b in arm.data.bones}
    export_fbx(OUT/f'SK_V2_Seated_{kind}.fbx',arm)
    setup_preview_materials(kind)
    bpy.ops.wm.save_as_mainfile(filepath=str(WORK/f'SK_V2_Seated_{kind}.blend'))
    render_preview(kind)
    triangles=sum(sum(len(p.vertices)-2 for p in obj.data.polygons) for obj in bpy.context.scene.objects if obj.type=='MESH')
    report['variants'].append({'identity':kind,'bones':101,'triangles_lod0_dcc':triangles,
        'hair_triangles':sum(len(p.vertices)-2 for p in hair.data.polygons),'opaque_slots':SLOTS,
        'mesh_material_response':'smooth normals; restrained normal strength; separate roughness/pore response',
        'hair':'side swept part' if kind=='Young' else 'receding side/back scalp' if kind=='Mature' else 'grey sides under shaped cloth flat cap'})
    export_animation(arm,'Idle_'+kind,kind,{'Young':6.7,'Mature':7.3,'Elder':8.1}[kind])
    if kind=='Mature':
        export_animation(arm,'PlayDomino',kind,.9)
        export_animation(arm,'Shuffle',kind,2.2)

(OUT/'final_max_character_manifest.json').write_text(json.dumps(report,indent=2))
print('FINAL_MAX_CHARACTERS_DCC_PASS '+json.dumps(report))

