"""Head-only derivatives of the existing seated sources; no rig/pose/UV changes.
Run from project root with Blender 5.2, --python-exit-code 1. No rendering.
"""
import bpy,sys,math,json,hashlib
from pathlib import Path
from mathutils import Vector
import numpy as np

ROOT=Path.cwd()
sys.path.insert(0,str(Path(__file__).resolve().parent))
from create_final_p0_closure2_characters import Skull,part,rig_contract,digest,triangles

OUT=ROOT/'ArtSource/Blender/Exports/Characters/Visual3DSprint2'
WORK=ROOT/'ArtSource/Blender/Working/Characters/Visual3DSprint2'
EVIDENCE=ROOT/'Saved/Visual3D_Sprint2'
for directory in (OUT,WORK,EVIDENCE):directory.mkdir(parents=True,exist_ok=True)
NAMES=('V3D_Think','V3D_Joy','V3D_Disappointed')

def signature(obj):
    return digest({'vertices':[list(v.co) for v in obj.data.vertices],
        'weights':[[(g.group,g.weight) for g in v.groups] for v in obj.data.vertices],
        'uvs':[[list(d.uv) for d in uv.data] for uv in obj.data.uv_layers]})

def gauss(x,c,w):return math.exp(-((x-c)/w)**2)

def face_delta(p,name):
    x,y,z=p
    if not (150.2<y<165.7 and abs(x)<7 and z>0):return Vector()
    # Taper to zero at the face mask boundary. Keep eyelids/eyes, scalp,
    # neck, fingers and the entire seated body at their original coordinates.
    mask=min(1,(y-150.2)/.7,(165.7-y)/.7,(7-abs(x))/.7,z/.8)
    brow=gauss(abs(x),2.2,1.7)*gauss(y,162.3,.9)
    corner=gauss(abs(x),2.65,1.05)*gauss(y,153.7,.85)
    cheek=gauss(abs(x),4.8,1.3)*gauss(y,156.2,1.5)
    if name=='V3D_Think':delta=Vector((-.10*math.copysign(brow,x),-.48*brow,.10*brow))
    elif name=='V3D_Joy':delta=Vector((.20*math.copysign(corner,x),.82*corner+.25*cheek,.16*cheek))
    else:delta=Vector((-.12*math.copysign(brow,x),.30*brow-.62*corner,.08*brow))
    return delta*max(0,mask)

def add_shapes(obj):
    if obj.data.shape_keys:raise RuntimeError('Unexpected existing shape keys: '+obj.name)
    obj.shape_key_add(name='Basis')
    changed={}
    for name in NAMES:
        key=obj.shape_key_add(name=name);count=0
        for i,v in enumerate(obj.data.vertices):
            delta=face_delta(v.co,name);key.data[i].co=v.co+delta
            count+=delta.length>1e-5
        changed[name]=count
    return changed

def strip(body,arm,name,kind,points,width):
    """Opaque tapered three-lane cards, fitted to the actual front head surface."""
    skull=Skull(body);verts=[];faces=[];flow=[];uvs=[];colors=[]
    for i,(x,y) in enumerate(points):
        taper=max(.08,math.sin(math.pi*i/(len(points)-1))**.55)
        for lane in (-1,0,1):
            yy=y+lane*width*taper
            hit,normal,index,distance=skull.tree.ray_cast(Vector((x,yy,25)),Vector((0,0,-1)),40)
            if hit is None:raise RuntimeError('No facial surface for '+name)
            # Lift along the ray so narrow tips cannot fold when adjacent
            # source face triangles have different interpolated normals.
            verts.append(hit+Vector((0,0,.065+(.07 if lane==0 else 0))))
            flow.append((i/(len(points)-1),(lane+1)/2));uvs.append((.34,.46))
            # Runtime Hair tint provides per-identity dark/grey variation.
            shade=.44+.10*math.sin(i*1.8)**2
            colors.append((shade,shade*.97,shade*.91,1))
    for i in range(len(points)-1):
        if 'Moustache' in name and points[i][0]*points[i+1][0]<0:continue
        for lane in range(2):
            k=i*3+lane;faces.append((k,k+3,k+4,k+1))
    if points[-1][0]<points[0][0]:faces=[tuple(reversed(face)) for face in faces]
    obj=part(name,verts,faces,flow,uvs,colors,arm)
    add_shapes(obj)
    return obj

def mature_hair(body,arm):
    skull=Skull(body);verts=[];faces=[];flow=[];uvs=[];colors=[]
    rings,segments=9,48
    for ring in range(rings+1):
        t=ring/rings
        for col in range(segments+1):
            a=math.tau*col/segments;front=max(0,math.sin(a));back=max(0,-math.sin(a))
            edge=160.4+5.0*front-2.5*back+.16*math.sin(a*11)+.10*math.sin(a*23+.4)
            lo=math.asin(max(-.95,min(.95,(edge-162)/9.6)))
            lat=lo+(math.pi/2-.025-lo)*t
            hit,n,uv=skull.project(a+.12*math.sin(math.pi*t),lat)
            ridge=(.5+.5*math.cos(a*9+t*1.7))**5
            sweep=.65*math.exp(-((a-1.9)/.6)**2)*math.sin(math.pi*t)**1.5
            p=hit+n*(.085+(.35+.16*ridge+.28*front)*math.sin(math.pi*t))+Vector((0,sweep,.12*front*math.sin(math.pi*t)))
            verts.append(p);flow.append((col/segments,t));uvs.append(uv)
            shade=.72+.22*ridge;colors.append((shade,shade*.96,shade*.88,1))
    stride=segments+1
    for ring in range(rings):
        for col in range(segments):
            k=ring*stride+col;faces.append((k+stride,k+stride+1,k+1,k))
    top=len(verts);verts.append(sum(verts[-stride:],Vector())/stride);flow.append((.5,1));uvs.append((.34,.62));colors.append((.7,.67,.61,1))
    for col in range(segments):faces.append((top,rings*stride+col+1,rings*stride+col))
    return part('V3D_Mature_SweptHair',verts,faces,flow,uvs,colors,arm)

def export(path,arm):
    bpy.ops.object.select_all(action='DESELECT');arm.select_set(True)
    for obj in bpy.context.scene.objects:
        if obj.type=='MESH':obj.select_set(True)
    bpy.context.view_layer.objects.active=arm
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,object_types={'ARMATURE','MESH'},
        global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',
        use_space_transform=True,bake_space_transform=False,add_leaf_bones=False,use_armature_deform_only=True,
        mesh_smooth_type='FACE',use_mesh_modifiers=False,use_triangles=True,bake_anim=False,embed_textures=False)

def detail_normal():
    n=256;yy,xx=np.mgrid[0:n,0:n]/n
    # Periodic analytic microrelief, seam-free and deterministic. No photo/license.
    height=.45*np.sin(math.tau*xx*29)*np.sin(math.tau*yy*31)+.22*np.cos(math.tau*(xx*47+yy*43))
    dx=np.roll(height,-1,1)-np.roll(height,1,1);dy=np.roll(height,-1,0)-np.roll(height,1,0)
    vector=np.stack((-dx*.20,-dy*.20,np.ones_like(dx)),axis=2)
    vector/=np.linalg.norm(vector,axis=2)[:,:,None]
    data=np.ones((n,n,4),dtype=np.float32);data[:,:,:3]=vector*.5+.5
    img=bpy.data.images.new('T_V3D_SkinMicroNormal',width=n,height=n,alpha=True)
    img.colorspace_settings.name='Non-Color';img.pixels.foreach_set(data.ravel())
    img.file_format='PNG';img.filepath_raw=str(OUT/'T_V3D_SkinMicroNormal.png');img.save()
    return {'size':n,'periodic':True,'normal_xy_std':float(vector[:,:,:2].std())}

report={'source_skeleton_bones':101,'new_bones':0,'opaque_accessories':True,'variants':[]}
for kind in ('Young','Mature','Elder'):
    for lod in (0,1):
        suffix='' if lod==0 else '_LOD1'
        source=ROOT/f'ArtSource/Blender/Working/Characters/FinalP0Closure2/SK_V2_Seated_{kind}{suffix}.blend'
        source_sha=hashlib.sha256(source.read_bytes()).hexdigest()
        bpy.ops.wm.open_mainfile(filepath=str(source));bpy.context.preferences.filepaths.save_version=0
        arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE');arm.animation_data_clear()
        contract=rig_contract(arm)
        original={o.name:signature(o) for o in bpy.context.scene.objects if o.type=='MESH'}
        body=bpy.data.objects['CC_Base_Body'];changes=add_shapes(body)
        # Existing Young quiff and Elder fitted cloth cap remain intact.
        if kind=='Mature':mature_hair(body,arm)
        for sign in (-1,1):
            points=[]
            for i in range(17):
                t=i/16;x=sign*(1.15+4.6*t);y=162.0+.42*math.sin(math.pi*t)-.30*t
                points.append((x,y))
            strip(body,arm,f'V3D_{kind}_Brow_{sign}',kind,points,.19 if kind!='Elder' else .24)
        points=[]
        # Two wings below the nostril rim, with an open philtrum. A single
        # bridge across the front-most nose surface reads as black nostrils.
        for sign in (-1,1):
            xs=[-3.25+2.95*i/16 for i in range(17)] if sign<0 else [.30+2.95*i/16 for i in range(17)]
            for x in xs:
                y=154.35-.24*(abs(x)/3.25)**1.25
                points.append((x,y))
        strip(body,arm,f'V3D_{kind}_Moustache',kind,points,{'Young':.12,'Mature':.19,'Elder':.24}[kind])
        assert rig_contract(arm)==contract and len(arm.data.bones)==101
        assert all(signature(bpy.data.objects[name])==sig for name,sig in original.items()),'Original base vertices/UVs/weights must be identical'
        count=sum(triangles(o) for o in bpy.context.scene.objects if o.type=='MESH')
        assert count<36000
        export(OUT/f'SK_V2_Seated_{kind}{suffix}.fbx',arm)
        bpy.ops.wm.save_as_mainfile(filepath=str(WORK/f'SK_V2_Seated_{kind}{suffix}.blend'))
        assert hashlib.sha256(source.read_bytes()).hexdigest()==source_sha
        report['variants'].append({'kind':kind,'lod':lod,'triangles':count,'morph_vertices':changes,
            'rig_sha256':digest(contract),'source_sha256':source_sha,'original_base_uv_weights_unchanged':True})
report['detail_normal']=detail_normal()
(EVIDENCE/'character-dcc.json').write_text(json.dumps(report,indent=2))
print('VISUAL3D_SPRINT2_DCC_PASS '+json.dumps(report))
