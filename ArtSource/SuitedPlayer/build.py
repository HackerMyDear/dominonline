"""Tailored domino player, manually profiled from the supplied turnaround."""
import bpy, math, sys
from pathlib import Path
from mathutils import Vector, Quaternion
from math import sin,cos,pi
import numpy as np

out=Path(__file__).resolve().parent
photo=Path(sys.argv[-1])
bpy.ops.wm.read_factory_settings(use_empty=True)
im=bpy.data.images.load(str(photo))
w,h=im.size; pixels=np.empty(w*h*4,np.float32); im.pixels.foreach_get(pixels)
pixels=pixels.reshape(h,w,4)[::-1]
scale=1.86/(793-25)
def xyz(x,y,d=0): return ((x-177)*scale,-d*scale,(793-y)*scale)
bpy.ops.object.armature_add()
rig=bpy.context.object; rig.name='SK_SuitedPlayer'
bpy.ops.object.mode_set(mode='EDIT')
eb=rig.data.edit_bones; eb.remove(eb[0])
def bone(n,a,b,p=None):
    e=eb.new(n);e.head=xyz(*a);e.tail=xyz(*b)
    if p:e.parent=eb[p]
bone('root',(177,793),(177,745))
bone('pelvis',(177,418),(177,346),'root')
bone('spine',(177,346),(177,246),'pelvis')
bone('chest',(177,246),(177,148),'spine')
bone('neck',(177,148),(177,113),'chest')
bone('head',(177,113),(177,27),'neck')
def mx(x,s):return 177+s*(x-177)
for s,suf in [(1,'.L'),(-1,'.R')]:
    for name,a,b,parent in [('clavicle',(177,153),(254,163),'chest'),('upperarm',(254,163),(277,275),'clavicle'),('forearm',(277,275),(282,396),'upperarm'),('hand',(282,396),(280,429),'forearm'),('thigh',(217,407),(225,580),'pelvis'),('calf',(225,580),(240,748),'thigh'),('foot',(240,748),(252,782,44),'calf')]:
        def mir(v):return (mx(v[0],s),*v[1:])
        bone(name+suf,mir(a),mir(b),parent if parent in ('chest','pelvis') else parent+suf)
    for i,n in enumerate(['thumb','index','middle','ring','pinky']):
        x=267+i*5
        bone(n+suf,mir((x,418)),mir((x-1,449-abs(2-i)*3)), 'hand'+suf)
bpy.ops.object.mode_set(mode='OBJECT')
# Each row gives image height, left/right outline and front/back profile depth.
def shell(name,rows,weights,backoffset=982,side=True):
    rows=sorted(rows); N=80; verts=[]; faces=[]; uv=[]
    def sample(x,y):
        return pixels[np.clip(np.rint(y).astype(int),0,h-1),np.clip(np.rint(x).astype(int),0,w-1)]
    # Unwrap each tailor-made surface into its own periodic photo atlas.
    H=max(64,int(rows[-1][0]-rows[0][0])*2); W=512
    yy=np.linspace(rows[-1][0]-.2,rows[0][0]+.2,H)[:,None]
    A=np.linspace(-pi,pi,W)[None,:]
    def interp(k):return np.interp(yy,[v[0] for v in rows],[v[k] for v in rows])
    l,rr,f,b=[interp(k) for k in (1,2,3,4)]
    px=(l+rr)/2+(rr-l)*.48*np.sin(A)
    dep=(f+b)/2+(f-b)*.48*np.cos(A)
    front=sample(px,yy)
    # Rear panel width and centre differ slightly between photographs.
    rear=sample(1159-(px-177)*.96,yy+1)
    mix=np.clip((-np.cos(A)-.12)/.42,0,1)[...,None]
    rgba=front*(1-mix)+rear*mix
    if side:
        prof=sample(699+dep,yy+1)
        blend=(np.clip((np.abs(np.sin(A))-.73)/.25,0,1)**2)[...,None]
        rgba=rgba*(1-blend)+prof*blend
    atlas=bpy.data.images.new(name+' • albedo',W,H,alpha=False)
    atlas.colorspace_settings.name='sRGB'
    atlas.pixels.foreach_set(np.ascontiguousarray(rgba,dtype=np.float32).ravel())
    atlas.pack()
    m=bpy.data.materials.new(name);m.use_nodes=True;p=m.node_tree.nodes.get('Principled BSDF')
    node=m.node_tree.nodes.new('ShaderNodeTexImage');node.image=atlas;m.node_tree.links.new(node.outputs[0],p.inputs['Base Color'])
    p.inputs['Roughness'].default_value=.73
    for j,(y,l,rr,f,b) in enumerate(rows):
        for i in range(N):
            a=-pi+2*pi*i/N; x=(l+rr)/2+(rr-l)/2*sin(a)
            depth=(f+b)/2+(f-b)/2*cos(a)
            if name=='Head':
                depth+=11*math.exp(-((y-80)/10)**2-(a/.23)**2)
            verts.append(xyz(x,y,depth))
        if j:
            for i in range(N):
                i2=(i+1)%N
                faces.append(((j-1)*N+i,j*N+i,j*N+i2,(j-1)*N+i2))
                top=(rows[-1][0]-rows[j-1][0])/(rows[-1][0]-rows[0][0])
                bot=(rows[-1][0]-y)/(rows[-1][0]-rows[0][0])
                uv.extend([(i/N,top),(i/N,bot),((i+1)/N,bot),((i+1)/N,top)])
    for j in [0,len(rows)-1]:
        face=tuple(j*N+i for i in (range(N) if j==0 else reversed(range(N))))
        faces.append(face);uv.extend([(.5,1 if j==0 else 0)]*N)
    me=bpy.data.meshes.new(name);me.from_pydata(verts,[],faces);me.materials.append(m)
    layer=me.uv_layers.new()
    for i,v in enumerate(uv):layer.data[i].uv=v
    for poly in me.polygons:poly.use_smooth=True
    o=bpy.data.objects.new(name,me);bpy.context.collection.objects.link(o)
    for bn,cy,width in weights:
        g=o.vertex_groups.new(name=bn)
        for j,row in enumerate(rows):
            scores=[math.exp(-min(600,((row[0]-ctr)/wid)**2)) for _,ctr,wid in weights]
            val=scores[[t[0] for t in weights].index(bn)]/sum(scores)
            if val>.0001:g.add(list(range(j*N,(j+1)*N)),val,'REPLACE')
    mod=o.modifiers.new('Skin','ARMATURE');mod.object=rig;o.parent=rig
shell('Head',[(25,170,184,1,-8),(28,158,195,13,-19),(36,149,202,24,-28),(49,145,207,32,-35),(62,145,207,34,-36),(70,145,207,36,-36),(78,145,206,36,-34),(84,146,205,35,-34),(93,149,202,35,-30),(102,152,200,34,-23),(112,160,194,32,-12),(118,170,185,23,-7)],[('head',75,50)])
shell('Neck',[(96,158,194,19,-18),(122,154,199,22,-21),(144,146,209,24,-29)],[('neck',130,30)])
shell('Tailored jacket',[(123,153,199,19,-24),(133,129,222,29,-32),(146,96,253,36,-39),(160,84,269,40,-45),(184,84,270,46,-50),(218,91,265,51,-50),(255,95,261,54,-46),(294,96,258,55,-44),(335,95,258,55,-45),(365,92,261,54,-47),(397,88,264,53,-49),(416,87,265,48,-48),(426,91,261,43,-45)],[('chest',190,82),('spine',298,64),('pelvis',397,58)])
for s,suf in [(1,'.L'),(-1,'.R')]:
    def mirrored(rows):return [(y,min(mx(l,s),mx(u,s)),max(mx(l,s),mx(u,s)),f,b) for y,l,u,f,b in rows]
    shell('Sleeve'+suf,mirrored([(147,248,255,13,-23),(156,244,272,24,-33),(178,242,280,27,-35),(219,248,288,25,-35),(264,255,295,21,-29),(283,257,297,21,-28),(332,262,300,20,-24),(385,265,302,20,-22),(397,265,298,18,-20)]),[('upperarm'+suf,204,45),('forearm'+suf,344,60)],side=False)
    shell('Palm'+suf,mirrored([(394,267,296,15,-14),(403,265,299,17,-14),(418,263,298,18,-13),(431,265,295,15,-10)]),[('hand'+suf,414,25)],side=False)
    for i,n in enumerate(['thumb','index','middle','ring','pinky']):
        x=266+i*6
        bot=452-abs(2-i)*4
        shell(n+suf,mirrored([(419,x-3,x+3.5,14,0),(434,x-4,x+2,15,2),(bot-2,x-5,x,12,4),(bot,x-4,x-2,10,6)]),[(n+suf,440,24)],side=False)
    shell('Trouser'+suf,mirrored([(353,176,251,44,-44),(390,173,257,48,-47),(420,176,257,46,-43),(457,177,256,42,-38),(503,185,261,36,-34),(552,191,266,31,-31),(580,194,268,30,-32),(607,196,268,27,-31),(645,201,268,25,-32),(703,208,268,21,-28),(739,213,271,21,-25),(753,215,267,20,-23)]),[('thigh'+suf,470,83),('calf'+suf,689,80)],side=False)
    shell('Oxford'+suf,mirrored([(735,220,260,15,-19),(749,217,265,24,-25),(765,215,276,43,-26),(778,216,286,56,-26),(786,219,288,58,-24),(791,222,283,55,-21)]),[('foot'+suf,770,30)],side=False)
# Store a seated animation while keeping frame one as the bind-pose preview.
scene=bpy.context.scene;scene.frame_end=50
def rotate(n,axis,angle,frame):
    pb=rig.pose.bones[n]; local=pb.bone.matrix_local.to_3x3().inverted()@Vector(axis)
    pb.rotation_mode='QUATERNION';pb.rotation_quaternion=Quaternion(local.normalized(),angle)
    pb.keyframe_insert(data_path='rotation_quaternion',frame=frame)
for frame,t in [(1,0),(30,1),(50,1)]:
    for suffix in ['.L','.R']:
        for n,angle in [('thigh',-85),('calf',85),('upperarm',-20),('forearm',-62)]:
            rotate(n+suffix,(1,0,0),math.radians(angle)*t,frame)
        for n in ['thumb','index','middle','ring','pinky']: rotate(n+suffix,(1,0,0),-.32*t,frame)
    pb=rig.pose.bones['root'];pb.location=pb.bone.matrix_local.to_3x3().inverted()@Vector((0,0,-.42*t));pb.keyframe_insert(data_path='location',frame=frame)
rig.animation_data.action.name='Stand_to_domino_seat'
scene.frame_set(1)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.fbx(filepath=str(out/'SuitedPlayer.fbx'),use_selection=True,object_types={'ARMATURE','MESH'},add_leaf_bones=False,path_mode='COPY',embed_textures=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False)
def aim(o,p):o.rotation_euler=(Vector(p)-o.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(.63,-4.9,1.35));cam=bpy.context.object;aim(cam,(0,0,.95));cam.data.type='ORTHO';cam.data.ortho_scale=2.09;scene.camera=cam
scene.world=bpy.data.worlds.new('Portrait studio');scene.world.use_nodes=True;scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.28,.30,.34,1)
for loc,e,size in [((-2,-3,3),155,3),((2,-1,3),100,2),((1,2,3),200,2)]:
    bpy.ops.object.light_add(type='AREA',location=loc);o=bpy.context.object;aim(o,(0,0,1));o.data.energy=e;o.data.size=size
scene.render.engine='CYCLES';scene.cycles.samples=12;scene.cycles.use_denoising=True
scene.render.resolution_x=540;scene.render.resolution_y=760;scene.render.resolution_percentage=100
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D':a.spaces.active.region_3d.view_perspective='CAMERA';a.spaces.active.overlay.show_overlays=False
bpy.data.images.remove(im);bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'SuitedPlayer.blend'))
for fr,n in [(1,'Standing'),(30,'Seated')]:
    scene.frame_set(fr);scene.render.filepath=str(out/(n+'.png'));bpy.ops.render.render(write_still=True)
