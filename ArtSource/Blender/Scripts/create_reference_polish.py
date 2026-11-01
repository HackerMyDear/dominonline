"""Opaque close-cropped hair, restrained face correction and baked sweep on the existing rig.
Original Fab and the previous pass blends/exports are read-only. No new bones/grooms.
"""
import bpy, math, json, shutil, sys
from pathlib import Path
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from export_static_mesh import reset_scene, material, finish
root=Path.cwd(); out=root/'ArtSource/Blender/Exports/Characters/ReferencePolish'; work=root/'ArtSource/Blender/Working/Characters/ReferencePolish'
out.mkdir(parents=True,exist_ok=True);work.mkdir(parents=True,exist_ok=True)
old=root/'ArtSource/Blender/Exports/Characters/VisualGapClosure'; report=[]

def export(path,arm,animation=False):
    bpy.ops.object.select_all(action='DESELECT');arm.select_set(True)
    if not animation:
        for o in bpy.context.scene.objects:
            if o.type=='MESH':o.select_set(True)
    bpy.context.view_layer.objects.active=arm
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,object_types={'ARMATURE'} if animation else {'ARMATURE','MESH'},
        global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',
        use_space_transform=True,bake_space_transform=False,add_leaf_bones=False,use_armature_deform_only=True,
        mesh_smooth_type='FACE',use_mesh_modifiers=True,use_triangles=True,bake_anim=animation,
        bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_force_startend_keying=True,bake_anim_simplify_factor=0,
        bake_anim_step=1,embed_textures=False)

for kind in ('Young','Mature','Elder'):
    bpy.ops.wm.open_mainfile(filepath=str(root/f'ArtSource/Blender/Working/Characters/VisualGapClosure/SK_V2_Seated_{kind}.blend'))
    bpy.context.preferences.filepaths.save_version=0
    arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE');arm.animation_data_clear()
    rest={b.name:[list(r) for r in b.matrix_local] for b in arm.data.bones}
    body=bpy.data.objects['CC_Base_Body']
    for v in body.data.vertices:
        x,y,z=v.co
        if z>-.7 and y>151:
            brow=math.exp(-((abs(x)-1.8)/2.2)**2-((y-162.5)/1.1)**2)
            v.co.y+=.19*brow;v.co.z-=.26*brow
            nose=math.exp(-(x/1.8)**2-((y-157.5)/3.0)**2)*max(0,min(1,(z-1.6)/3))
            v.co.z-=.32*nose
    body.data.update()
    layer=body.data.color_attributes.get('IdentityColor')
    for loop in body.data.loops:
        x,y,z=body.data.vertices[loop.vertex_index].co
        # Cover the source's two painted neck marks with continuous skin. Feather
        # at the jaw; the existing atlas/normal is retained on the whole face.
        # Exposed neck and hands share the face slot but not its head UV atlas.
        # Mask the complete exposed body below the jaw, including back-facing
        # neck vertices; a front-Z cutoff left two visible dark islands.
        neck=max(0,min(1,(151.8-y)/1.8))
        layer.data[loop.index].color=(1,1,1,neck)
    tree=BVHTree.FromPolygons([v.co for v in body.data.vertices],[list(p.vertices) for p in body.data.polygons])
    for o in list(bpy.context.scene.objects):
        if o.name in ('Young_SidePart','Mature_RecedingHair'):
            colors=o.data.color_attributes.get('IdentityColor')
            for v in o.data.vertices:
                direction=(v.co-Vector((0,162,-6.4))).normalized()
                hit,n,idx,distance=tree.ray_cast(Vector((0,162,-6.4)),direction,30)
                if hit is not None:
                    # A 4.5–6.0 mm shell also clears the reduced scalp at LOD1.
                    angle=math.atan2(direction.z,direction.x)
                    ridge=.45+.15*(.5+.5*math.sin(angle*27+direction.y*48))
                    v.co=hit+n*ridge
            for loop in o.data.loops:
                v=o.data.vertices[loop.vertex_index].co
                fibre=.72+.24*math.sin(v.x*11+v.y*17)+.09*math.sin(v.z*34)
                colors.data[loop.index].color=(fibre,fibre*.96,fibre*.9,1)
            o.data.update()
        elif o.name.startswith('Elder_FlatCap'):
            for v in o.data.vertices:
                v.co.y=168.2+(v.co.y-168.6)*.64
                v.co.y+=.035*math.sin(v.co.x*2)*math.cos(v.co.z*2)
            o.data.update()
    for o in bpy.context.scene.objects:
        if o.type=='MESH':
            for p in o.data.polygons:p.use_smooth=True
            o.data.update();o.data.normals_split_custom_set_from_vertices([v.normal for v in o.data.vertices])
    if rest!={b.name:[list(r) for r in b.matrix_local] for b in arm.data.bones}:raise RuntimeError('Rig changed')
    export(out/f'SK_V2_Seated_{kind}.fbx',arm)
    bpy.ops.wm.save_as_mainfile(filepath=str(work/f'SK_V2_Seated_{kind}.blend'))
    for name in (f'A_V2_Idle_{kind}.fbx',f'T_V2_{kind}_Skin.png','T_V2_OpponentNormalAtlas.png'):
        shutil.copy2(old/name,out/name)
    report.append({'identity':kind,'bones':len(rest),'neck_vertex_mask':True,'hair':'close-cropped opaque' if kind!='Elder' else 'lower cloth cap'})

# Bake the compatible sweep offline using the final seated mesh.
exec(compile((root/'ArtSource/Blender/Scripts/create_shuffle_animation.py').read_text(),'create_shuffle_animation.py','exec'),{})
(out/'reference_character_manifest.json').write_text(json.dumps({'variants':report,'shuffle_duration':2.2,'new_bones':0},indent=2))
exec(compile((root/'ArtSource/Blender/Scripts/create_shuffle_arms.py').read_text(),'create_shuffle_arms.py','exec'),{})

# Closed armudu shell and a separate inexpensive opaque amber volume.
reset_scene();brass=material('M_Ref_Brass',(.24,.16,.065));glass=material('M_Ref_Glass',(.25,.36,.42));tea=material('M_Ref_Tea',(.24,.055,.006))
def lathe(name,profile,mat):
    verts=[];faces=[];N=32
    for r,z in profile:
        for i in range(N):a=i*math.tau/N;verts.append((r*math.cos(a),r*math.sin(a),z))
    for j in range(len(profile)-1):
        for i in range(N):k=(i+1)%N;faces.append((j*N+i,j*N+k,(j+1)*N+k,(j+1)*N+i))
    data=bpy.data.meshes.new(name);data.from_pydata(verts,[],faces);data.update();o=bpy.data.objects.new(name,data);bpy.context.collection.objects.link(o);data.materials.append(mat)
    color=data.color_attributes.new(name='IdentityColor',type='FLOAT_COLOR',domain='CORNER')
    for loop in data.loops:
        z=data.vertices[loop.vertex_index].co.z
        factor=.52+.48*max(0,min(1,(z-.01)/.045));color.data[loop.index].color=(factor,factor,factor,1)
    data.color_attributes.active_color=color
    for p in data.polygons:p.use_smooth=True
    return o
parts=[lathe('Saucer',[(0,0),(.018,0),(.039,.001),(.040,.004),(.039,.006),(.026,.003),(0,.003)],brass),
       lathe('GlassShell',[(0,.004),(.014,.004),(.023,.014),(.0235,.024),(.018,.042),(.020,.057),(.026,.070),(.025,.072),(.0238,.069),(.018,.056),(.0165,.041),(.021,.024),(.021,.014),(.012,.007),(0,.007)],glass),
       lathe('AmberTea',[(0,.008),(.012,.008),(.0205,.015),(.0205,.024),(.016,.041),(.017,.052),(.018,.054),(0,.054)],tea)]
finish('SM_Ref_ArmuduTea','ReferencePolish',parts,(0,0,0),(.08,.08,.072))
print('REFERENCE_POLISH_DCC_PASS')
