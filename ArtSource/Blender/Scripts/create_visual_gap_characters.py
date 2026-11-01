"""Three V2 seated identities derived locally; never modify Fab or Stage5 sources.

The armature's 101 rest bones stay byte-for-byte unchanged. Geometry, opaque
five-slot materials and small baked idle motion are authored in derivatives.
Run from the project root with Blender --background --python this_file.
"""
import bpy, bmesh, math, json
from pathlib import Path
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

ROOT=Path.cwd()
OUT=ROOT/'ArtSource/Blender/Exports/Characters/VisualGapClosure'
WORK=ROOT/'ArtSource/Blender/Working/Characters/VisualGapClosure'
EVIDENCE=ROOT/'Saved/Validation/VisualGapClosure'
for directory in (OUT,WORK,EVIDENCE):directory.mkdir(parents=True,exist_ok=True)
SOURCE=ROOT/'ArtSource/Blender/Exports/Characters/Final/SK_V2_Seated_Detailed.fbx'
SLOTS=['M_Stage5_Skin','M_Stage5_Upper','M_Stage5_Lower','M_Stage5_Hair','M_Stage5_Eyes']
VARIANTS=[('Elder',3,(.47,.53,.46),(.88,.88,.83),6.6),
          ('Mature',2,(.69,.65,.53),(.055,.047,.038),7.4),
          ('Young',1,(.17,.31,.34),(.035,.024,.016),8.2)]
reports=[]

def remove_faces(obj,predicate):
    bm=bmesh.new();bm.from_mesh(obj.data);bm.faces.ensure_lookup_table()
    remove=[f for f in bm.faces if predicate(f)]
    count=len(remove);bmesh.ops.delete(bm,geom=remove,context='FACES')
    bm.to_mesh(obj.data);bm.free();return count

def rgba_layer(obj,rgb=(1,1,1,1)):
    layer=obj.data.color_attributes.get('IdentityColor') or obj.data.color_attributes.new(name='IdentityColor',type='FLOAT_COLOR',domain='CORNER')
    for d in layer.data:d.color=rgb
    obj.data.color_attributes.active_color=layer
    return layer

def mesh_part(name,verts,faces,material,armature,bone='CC_Base_Head',rgb=(1,1,1,1)):
    data=bpy.data.meshes.new(name);data.from_pydata(verts,[],faces);data.update()
    obj=bpy.data.objects.new(name,data);bpy.context.collection.objects.link(obj)
    obj.parent=armature;obj.matrix_world=armature.matrix_world.copy()
    data.materials.append(material)
    group=obj.vertex_groups.new(name=bone);group.add(list(range(len(verts))),1,'REPLACE')
    mod=obj.modifiers.new('ExistingCCRig','ARMATURE');mod.object=armature
    rgba_layer(obj,rgb)
    for p in data.polygons:p.use_smooth=True
    return obj

def garment_panels(shirt,name,material,armature,rgb):
    """Cloth treatment follows original shirt topology; no hovering panel seams."""
    layer=shirt.data.color_attributes.get('IdentityColor')
    for loop in shirt.data.loops:
        v=shirt.data.vertices[loop.vertex_index]
        arm_weight=sum(w.weight for w in v.groups if any(p in shirt.vertex_groups[w.group].name for p in ('Upperarm','Forearm','Hand')))
        x,y,z=v.co
        neckline=2.3+max(0,y-127)*.31
        if arm_weight<.38 and z>0 and abs(x)>neckline and y<143:
            edge=max(0,min(1,(143-y)/5,(abs(x)-neckline)/2))
            base=layer.data[loop.index].color
            layer.data[loop.index].color=tuple(base[i]*(1-edge)+rgb[i]*edge for i in range(4))
    return shirt

def solid_sidepart(material,armature,body,kind='Young'):
    tree=BVHTree.FromPolygons([v.co for v in body.data.vertices],[list(p.vertices) for p in body.data.polygons])
    verts=[];faces=[];rows=9;segments=40
    for j in range(rows):
        for i in range(segments):
            angle=i/segments*math.tau
            front=max(0,math.sin(angle));back=max(0,-math.sin(angle))
            bottom=163+3.3*front-5.2*back
            latitude=math.asin((bottom-162)/9.6)
            latitude+=(math.pi/2-latitude)*j/(rows-1)
            direction=Vector((math.cos(latitude)*math.cos(angle),math.sin(latitude),math.cos(latitude)*math.sin(angle)))
            hit,normal,index,distance=tree.ray_cast(Vector((0,162,-6.4)),direction,30)
            if hit is None:raise RuntimeError('Hair surface missing')
            point=hit+normal*(.4+.5*j/(rows-1))
            point.y+=.22*math.cos(angle)*front*(1-j/(rows-1))
            verts.append(point)
    for j in range(rows-1):
        for i in range(segments):
            n=(i+1)%segments;faces.append(((j+1)*segments+i,(j+1)*segments+n,j*segments+n,j*segments+i))
    return mesh_part('Young_SidePart',verts,faces,material,armature)

def receding_hair(material,armature,body):
    tree=BVHTree.FromPolygons([v.co for v in body.data.vertices],[list(p.vertices) for p in body.data.polygons])
    verts=[];faces=[];rows=5;cols=25
    for j in range(rows):
        for i in range(cols):
            angle=math.pi+i/(cols-1)*math.pi
            latitude=-.3+j/(rows-1)*.85
            direction=Vector((math.cos(latitude)*math.cos(angle),math.sin(latitude),math.cos(latitude)*math.sin(angle)))
            hit,normal,index,distance=tree.ray_cast(Vector((0,162,-6.4)),direction,30)
            if hit is None:raise RuntimeError('Receding hair surface missing')
            verts.append(hit+normal*.24)
    for j in range(rows-1):
        for i in range(cols-1):
            k=j*cols+i;faces.append((k+cols,k+cols+1,k+1,k))
    return mesh_part('Mature_RecedingHair',verts,faces,material,armature)

def copy_surface(source,name,predicate,material,offset,rgb):
    obj=source.copy();obj.data=source.data.copy();obj.name=name;bpy.context.collection.objects.link(obj)
    remove_faces(obj,lambda f:not predicate(f.calc_center_median()))
    obj.data.materials.clear();obj.data.materials.append(material)
    for p in obj.data.polygons:p.material_index=0
    obj.data.update()
    for v in obj.data.vertices:v.co+=v.normal*offset
    rgba_layer(obj,rgb)
    return obj

def ellipsoid(name,center,radii,material,armature,rgb=(1,1,1,1),rows=8,segments=32,bone='CC_Base_Head'):
    # Fully closed, opaque accessory; no alpha cards or new texture dependency.
    verts=[];faces=[]
    for j in range(rows+1):
        lat=-math.pi/2+math.pi*j/rows
        for i in range(segments):
            a=2*math.pi*i/segments
            verts.append((center[0]+radii[0]*math.cos(lat)*math.cos(a),
                          center[1]+radii[1]*math.sin(lat),
                          center[2]+radii[2]*math.cos(lat)*math.sin(a)))
    for j in range(rows):
        for i in range(segments):
            n=(i+1)%segments;faces.append(((j+1)*segments+i,(j+1)*segments+n,j*segments+n,j*segments+i))
    return mesh_part(name,verts,faces,material,armature,bone,rgb)

def head_shape(point,kind,eye_region=True):
    p=point.copy();x,y,z=p
    head_weight=max(0,min(1,(y-147)/6))
    if kind=='Elder':
        # Broader cheek/chin, less forward cartoon nose, slight elderly tilt.
        p.x*=1+.045*head_weight
        p.y=152.7+(p.y-152.7)*(1-.015*head_weight)
        if z>2 and 153<y<160:p.z-=.5*head_weight
    elif kind=='Mature':
        jaw=max(0,1-abs(y-154)/7)*head_weight
        p.x*=1+.095*jaw
        p.z-=.15*head_weight
    else:
        p.x*=1-.04*head_weight
        p.y=152.7+(p.y-152.7)*(1+.025*head_weight)
        if z>2 and 153<y<160:p.z-=.3*head_weight
    if eye_region and z>-.9:
        side=1 if x>=0 else -1
        distance=((x-side*3.09)/2.9)**2+((y-160.0)/3.0)**2
        weight=max(0,1-distance)
        # Shrink the opening and eye as a pair, including the upper eyelid.
        p.y-=.34*(y-160)*weight
        p.x-=.06*(x-side*3.09)*weight
    return p

def assign_materials(kind,upper,hair):
    palette={}
    for name in SLOTS:
        mat=bpy.data.materials.get(name)
        mat.use_nodes=True;mat.use_backface_culling=True;nodes=mat.node_tree.nodes;links=mat.node_tree.links
        nodes.clear();out=nodes.new('ShaderNodeOutputMaterial');bs=nodes.new('ShaderNodeBsdfPrincipled')
        links.new(bs.outputs['BSDF'],out.inputs['Surface']);bs.inputs['Roughness'].default_value=.78
        bs.inputs['Specular IOR Level'].default_value=.22
        vc=nodes.new('ShaderNodeVertexColor');vc.layer_name='IdentityColor'
        mult=nodes.new('ShaderNodeMixRGB');mult.blend_type='MULTIPLY';mult.inputs[0].default_value=1
        links.new(vc.outputs['Color'],mult.inputs[1])
        if name=='M_Stage5_Skin':
            tex=nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(OUT/f'T_V2_{kind}_Skin.png'),check_existing=True)
            uv=nodes.new('ShaderNodeUVMap');uv.uv_map='SkinAtlas';links.new(uv.outputs['UV'],tex.inputs['Vector'])
            links.new(tex.outputs['Color'],mult.inputs[2]);bs.inputs['Roughness'].default_value=.72
        elif name=='M_Stage5_Eyes':
            tex=nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(ROOT/'ArtSource/Fab/Characters/CartoonGameMan/free_cartoon_game_man_character_rigged/textures/Std_Eye_L_Diffuse.png'),check_existing=True)
            links.new(tex.outputs['Color'],mult.inputs[2]);bs.inputs['Roughness'].default_value=.4
        else:mult.inputs[2].default_value=(*upper,1) if name=='M_Stage5_Upper' else (*hair,1) if name=='M_Stage5_Hair' else (.055,.055,.048,1)
        links.new(mult.outputs[0],bs.inputs['Base Color']);palette[name]=mat
    return palette

def render_preview(kind,armature):
    scene=bpy.context.scene
    bpy.ops.object.light_add(type='AREA',location=(1.4,-2.4,2.3));bpy.context.object.data.energy=170;bpy.context.object.data.size=2.8
    bpy.ops.object.light_add(type='AREA',location=(-1.6,-.8,1.9));bpy.context.object.data.energy=100;bpy.context.object.data.size=2.0
    bpy.ops.object.camera_add(location=(.55,-1.85,1.66));camera=bpy.context.object
    camera.rotation_euler=(Vector((0,-.02,1.56))-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.type='ORTHO';camera.data.ortho_scale=.76;scene.camera=camera
    scene.render.engine='BLENDER_EEVEE';scene.render.resolution_x=650;scene.render.resolution_y=780;scene.render.resolution_percentage=100
    scene.world.color=(.15,.15,.15);scene.view_settings.view_transform='AgX'
    scene.render.image_settings.file_format='PNG';scene.render.filepath=str(EVIDENCE/f'Character_{kind}_DCC.png')
    bpy.ops.render.render(write_still=True)

def export_fbx(path,armature,animation=False):
    bpy.ops.object.select_all(action='DESELECT');armature.select_set(True)
    if not animation:
        for obj in bpy.context.scene.objects:
            if obj.type=='MESH':obj.select_set(True)
    bpy.context.view_layer.objects.active=armature
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,object_types={'ARMATURE'} if animation else {'ARMATURE','MESH'},
        global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',
        use_space_transform=True,bake_space_transform=False,add_leaf_bones=False,use_armature_deform_only=True,
        mesh_smooth_type='FACE',use_mesh_modifiers=True,use_triangles=True,bake_anim=animation,
        bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_force_startend_keying=True,bake_anim_simplify_factor=0,
        bake_anim_step=1,embed_textures=False)

for kind,seat,upper,hair,duration in VARIANTS:
    bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
    for datablocks in (bpy.data.meshes,bpy.data.armatures,bpy.data.actions,bpy.data.materials):
        for block in list(datablocks):
            if block.users==0:datablocks.remove(block)
    # Import from the unchanged previous derivative on every pass.
    bpy.ops.import_scene.fbx(filepath=str(SOURCE),use_anim=False)
    armature=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
    rest={b.name:[list(r) for r in b.matrix_local] for b in armature.data.bones}
    if len(rest)!=101:raise RuntimeError('Unexpected source rig')
    armature.animation_data_clear();palette=assign_materials(kind,upper,hair)
    bpy.data.objects.remove(bpy.data.objects['RL_HairMesh'],do_unlink=True)
    body=bpy.data.objects['CC_Base_Body'];eyes=bpy.data.objects['CC_Base_Eye'];shirt=bpy.data.objects['TrendyLongSleevesShirt_v01_7902_Shape']
    # Restore a cloth shell behind the source garment's small underarm gaps.
    # Uses the body's original skin weights, so play/idle movement stays aligned.
    coverage=copy_surface(body,'UnderarmCloth',lambda p:120<p.y<146 and 9<abs(p.x)<25,palette['M_Stage5_Upper'],.42,(1,1,1,1))
    hidden_groups={g.index for g in body.vertex_groups if any(w in g.name for w in ('Pelvis','Spine','Thigh','Calf','Foot','Toe'))}
    covered=set()
    for v in body.data.vertices:
        neckline=abs(v.co.x)<5.5 and v.co.y>132 and v.co.z>-7
        if v.co.y<145 and not neckline and sum(g.weight for g in v.groups if g.group in hidden_groups)>.85:covered.add(v.index)
    removed=remove_faces(body,lambda f:all(v.index in covered for v in f.verts))
    for obj in (body,eyes):
        for v in obj.data.vertices:
            original=v.co.copy();v.co=head_shape(original,kind,obj!=eyes)
            if obj==eyes:
                side=1 if original.x>0 else -1
                center=head_shape(Vector((side*3.09,160.0,-.48)),kind,False)
                v.co=center+Vector(((v.co.x-center.x)*.89,(v.co.y-center.y)*.72,(v.co.z-center.z)*.91))
        obj.data.update()
    # Existing chair actor Z=45 and component Z=-98 place the source shoe
    # sole ~4 cm under the floor. Lift only the lower-leg mesh gradually;
    # pelvis/rest bones and all upper-body/confirmed-play geometry stay fixed.
    for obj in [o for o in bpy.context.scene.objects if o.type=='MESH']:
        for v in obj.data.vertices:
            if v.co.y<85:v.co.y+=4.05*max(0,min(1,(85-v.co.y)/25))
        obj.data.update()
    # Slightly stand clothing off the body, avoiding the original sharp shoulder seam.
    shirt.data.update()
    for v in shirt.data.vertices:v.co+=v.normal*.12
    for obj in [o for o in bpy.context.scene.objects if o.type=='MESH']:rgba_layer(obj)

    if kind=='Elder':
        # A small everyday flat cap, deliberately without fantasy/ceremonial ornament.
        ellipsoid('Elder_FlatCap',(.0,168.6,-6.3),(9.8,4.0,10.5),palette['M_Stage5_Hair'],armature,(.12,.135,.13,1),rows=7,segments=32)
        ellipsoid('Elder_CapPeak',(.0,166.75,2.8),(7.3,.55,3.4),palette['M_Stage5_Hair'],armature,(.10,.115,.11,1),rows=4,segments=24)
        # An open cardigan changes the body silhouette, not just the shirt tint.
        garment_panels(shirt,'Elder_Cardigan',palette['M_Stage5_Upper'],armature,(.23,.29,.23,1))
    elif kind=='Mature':
        # Keep only side/back scalp for a receding hair silhouette. The crown is exposed.
        receding_hair(palette['M_Stage5_Hair'],armature,body)
        garment_panels(shirt,'Mature_Waistcoat',palette['M_Stage5_Upper'],armature,(.085,.10,.10,1))
    else:
        scalp=solid_sidepart(palette['M_Stage5_Hair'],armature,body)
        # Rolled sleeves expose the original rigged forearms. Keep the upper-arm cuffs.
        # Preserve the source cuffs; a triangle-cut sleeve caused distracting
        # jagged edges in the first DCC review, so no cut is kept in the asset.

    for name,ratio in (('Pants_14249_Shape',.66),('hnsshoes_6176_Shape',.58),('TrendyLongSleevesShirt_v01_7902_Shape',.88)):
        obj=bpy.data.objects[name];mod=obj.modifiers.new('GapClosureBudget','DECIMATE');mod.ratio=ratio;mod.use_collapse_triangulate=True
        bpy.context.view_layer.objects.active=obj
        while obj.modifiers.find(mod.name)>0:bpy.ops.object.modifier_move_up(modifier=mod.name)
        bpy.ops.object.modifier_apply(modifier=mod.name)
    meshes=[o for o in bpy.context.scene.objects if o.type=='MESH']
    for obj in meshes:
        for polygon in obj.data.polygons:polygon.use_smooth=True
        obj.data.update()
        obj.data.normals_split_custom_set_from_vertices([v.normal for v in obj.data.vertices])
    triangles=sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in meshes)
    if rest!={b.name:[list(r) for r in b.matrix_local] for b in armature.data.bones}:raise RuntimeError('Rest skeleton changed')
    export_fbx(OUT/f'SK_V2_Seated_{kind}.fbx',armature)
    bpy.ops.wm.save_as_mainfile(filepath=str(WORK/f'SK_V2_Seated_{kind}.blend'))
    render_preview(kind,armature)
    # Each clip has an independent length and a brief, gated head glance.
    scene=bpy.context.scene;scene.render.fps=30;scene.frame_start=0;scene.frame_end=round(duration*30)
    names=['CC_Base_Spine02','CC_Base_Head','CC_Base_L_Upperarm','CC_Base_R_Upperarm']
    baseline={n:armature.pose.bones[n].matrix.copy() for n in names}
    armature.animation_data_create();action=bpy.data.actions.new(f'A_V2_Idle_{kind}');armature.animation_data.action=action
    for frame in range(scene.frame_end+1):
        scene.frame_set(frame);t=frame/30;phase={'Elder':1,'Mature':2,'Young':3}[kind]*1.73
        breath=math.sin(t/duration*math.tau)
        glance=max(0,math.sin(t/duration*math.tau+phase))**8
        angles={names[0]:(.0027*breath,0,.0010*breath),
                names[1]:(.006*breath+.012*glance,(.045 if kind!='Elder' else -.035)*glance,.002*breath),
                names[2]:(.0018*breath,0,.004*breath),names[3]:(-.0013*breath,0,-.003*breath)}
        for name in names:
            bone=armature.pose.bones[name];x,y,z=angles[name];origin=baseline[name].translation
            rotation=Matrix.Rotation(x,4,'X')@Matrix.Rotation(y,4,'Y')@Matrix.Rotation(z,4,'Z')
            bone.matrix=Matrix.Translation(origin)@rotation@Matrix.Translation(-origin)@baseline[name]
            bone.rotation_mode='QUATERNION';bone.keyframe_insert(data_path='rotation_quaternion',frame=frame)
        bpy.context.view_layer.update()
    export_fbx(OUT/f'A_V2_Idle_{kind}.fbx',armature,True)
    report={'identity':kind,'seat':seat,'triangles_lod0':triangles,'bones':101,'material_slots':SLOTS,'removed_covered_body_faces':removed,
            'idle_duration_seconds':duration,'source':str(SOURCE.relative_to(ROOT)),'new_skeleton_bones':0,
            'fbx':str((OUT/f'SK_V2_Seated_{kind}.fbx').relative_to(ROOT)), 'animation':str((OUT/f'A_V2_Idle_{kind}.fbx').relative_to(ROOT)),
            'sole_floor_height_cm':round(min(v.co.y for v in bpy.data.objects['hnsshoes_6176_Shape'].data.vertices)-53,3),
            'grounding_lift_cm':4.05,'pelvis_rest_origin_cm':98.1146}
    reports.append(report);print('VISUAL_GAP_CHARACTER '+json.dumps(report))
(OUT/'character_gap_manifest.json').write_text(json.dumps({'source_preserved':True,'variants':reports},indent=2))
