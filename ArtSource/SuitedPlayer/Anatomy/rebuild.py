from pathlib import Path
import bpy, numpy as np, math
from mathutils import Vector

here=Path(__file__).resolve().parent
out=here.parent
src=[]; groups={}; group=''; uv=[]; bodyuv=[]
for line in (here/'base.obj').read_text().splitlines():
    if line.startswith('v '):src.append(tuple(map(float,line.split()[1:])))
    elif line.startswith('vt '):uv.append(tuple(map(float,line.split()[1:3])))
    elif line.startswith('g '):group=line.split()[1]
    elif line.startswith('f '):
        parts=[i.split('/') for i in line.split()[1:]]
        groups.setdefault(group,[]).append([int(i[0])-1 for i in parts])
        if group=='body':bodyuv.append([int(i[1])-1 for i in parts])
v=np.array(src)
for ln in (here/'male.target').read_text().splitlines():
    a=ln.split()
    if a and a[0].isdigit():v[int(a[0])]+=list(map(float,a[1:]))
def group_coords(g):
    return v[np.unique([i for f in groups[g] for i in f])]
bpy.ops.wm.open_mainfile(filepath=str(out/'TablePlayer.blend'))
s=bpy.context.scene;rig=bpy.data.objects['SK_SuitedPlayer'];s.frame_set(1)
for n in ['Head','Neck']:bpy.data.objects.remove(bpy.data.objects[n],do_unlink=True)
import sys
photo=bpy.data.images.load(sys.argv[-1]);pw,ph=photo.size
pix=np.empty(pw*ph*4,np.float32);photo.pixels.foreach_get(pix);pix=pix.reshape(ph,pw,4)[::-1]
levels=[6.52,6.85,7.04,7.18,7.49,7.80,8.2164,8.54,9.30]
photo_y=[143,128,120,113,99,88,69,55,25]
def height(y):return np.interp(y,levels,photo_y)
def world(pt):
    x,y,z=pt
    neck=np.clip((7.17-y)/.59,0,1)
    return (x*.108*(1-.51*neck),-(z-.69)*.105*(1-.43*neck)-.017*neck,(793-height(y))*1.86/768-.038*neck)
def sample(px,py):
    px=np.clip(px,0,pw-2);py=np.clip(py,0,ph-2)
    ix=px.astype(int);iy=py.astype(int);a=(px-ix)[:,None];b=(py-iy)[:,None]
    return (1-b)*((1-a)*pix[iy,ix]+a*pix[iy,ix+1])+b*((1-a)*pix[iy+1,ix]+a*pix[iy+1,ix+1])
def color(points):
    x,y,z=points.T; py=height(y)
    # Landmarks: eye centres, nasal base and ears on the front and profile plates.
    front=sample(174.3+x*45.8,py)
    profile=sample(680.5+z*42.0,py+1.5)
    rear=sample(1159-x*41,py+2)
    t=np.clip((abs(x)-.34)/.32,0,1)*np.clip((1.58-z)/.52,0,1)
    t=np.maximum(t,np.clip((1.04-z)/.43,0,1))
    u=np.clip((.28-z)/.45,0,1)
    c=front*(1-t[:,None])+profile*t[:,None]
    c=c*(1-u[:,None])+rear*u[:,None]
    # Continue skin beneath the jaw; exclude the photographed shirt from the neck.
    k=np.clip((7.21-y)/.28,0,1)[:,None]
    c=c*(1-k)+sample(175+x*9,114+z*2)*k
    # Short receding crop following the temples, above the ear and down the nape.
    hairline=np.interp(z,[-.5,-.14,.32,.70,1.04,1.29,1.53],[7.52,7.69,8.18,8.41,8.58,8.94,9.12])
    sideburn=.22*np.exp(-((z-.91)/.16)**2)*np.clip((abs(x)-.52)/.16,0,1)
    texture=.5+.5*np.sin(1683*x+321*z)*np.cos(1395*y-124*x)
    density=np.clip((y-hairline+sideburn+(texture-.5)*.038)/.11,0,1)
    patch=sample(682+9*np.sin(x*19+y*8)+4*np.sin(z*25),48+7*np.sin(y*19-z*12))
    patch[:,:3]*=(.8+.46*texture[:,None])
    fade=.54+.25*np.clip((y-8.55)/.64,0,1)
    c=c*(1-(density*fade)[:,None])+patch*(density*fade)[:,None]
    return c
faces=[];tex=[];ids={};verts=[]
for f,uf in zip(groups['body'],bodyuv):
    fv=v[f]
    if fv[:,1].min()<6.53 or abs(fv[:,0]).max()>.97:continue
    for old in f:
        if old not in ids:ids[old]=len(verts);verts.append(world(v[old]))
    faces.append([ids[i] for i in f]);tex.append(uf)
me=bpy.data.meshes.new('Anatomical facial loops');me.from_pydata(verts,[],faces);me.update()
o=bpy.data.objects.new('Sculpted head and neck',me);bpy.context.collection.objects.link(o)
def bind(ob):
    ob.parent=rig;mod=ob.modifiers.new('Character skeleton','ARMATURE');mod.object=rig
    return ob.vertex_groups.new(name='head')
hg=bind(o);ng=o.vertex_groups.new(name='neck')
for i,idx in ids.items():
    weight=float(np.clip((v[i,1]-6.72)/.57,0,1))
    hg.add([idx],weight,'REPLACE');ng.add([idx],1-weight,'REPLACE')
coords=np.array(uv);uvlayer=me.uv_layers.new(name='Portrait UV')
N=1536;atlas=np.zeros((N,N,4),np.float32);valid=np.zeros((N,N),bool)
for poly,uf,original in zip(me.polygons,tex,[[None]]*len(tex)):
    poly.use_smooth=True
    for li,ti in zip(poly.loop_indices,uf):uvlayer.data[li].uv=uv[ti]
inverse=np.array(list(ids))
for f,uf in zip(faces,tex):
    for k in range(1,len(f)-1):
        idx=[0,k,k+1];tri=coords[np.array(uf)[idx]]*N-.5
        a,b,c=tri
        lo=np.maximum(0,np.floor(tri.min(0)).astype(int));hi=np.minimum(N-1,np.ceil(tri.max(0)).astype(int))
        yy,xx=np.mgrid[lo[1]:hi[1]+1,lo[0]:hi[0]+1];M=np.column_stack((b-a,c-a))
        if abs(np.linalg.det(M))<1e-10:continue
        st=(np.stack([xx-a[0],yy-a[1]],-1)@np.linalg.inv(M).T)
        mask=(st[:,:,0]>=0)&(st[:,:,1]>=0)&(st.sum(2)<=1)
        if not mask.any():continue
        weight=st[mask];vs=v[inverse[np.array(f)[idx]]]
        points=vs[0]+weight@(vs[1:]-vs[0])
        atlas[yy[mask],xx[mask]]=color(points)
        valid[yy[mask],xx[mask]]=True
for _ in range(6):
    old=valid.copy()
    for axis,step in [(0,1),(1,-1),(0,-1),(1,1)]:
        m=(~valid)&np.roll(old,step,axis)
        atlas[m]=np.roll(atlas,step,axis)[m];valid[m]=True
atlas[~valid]=[.45,.26,.18,1]
im=bpy.data.images.new('Fitted portrait atlas',N,N,alpha=False)
im.pixels.foreach_set(atlas.ravel());im.pack()
def material(name,rgb,rough):
    m=bpy.data.materials.new(name);m.use_nodes=True;p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*rgb,1);p.inputs['Roughness'].default_value=rough
    return m,p
m,p=material('Skin and cropped hair',(.52,.3,.21),.61);node=m.node_tree.nodes.new('ShaderNodeTexImage');node.image=im
m.node_tree.links.new(node.outputs[0],p.inputs['Base Color']);p.inputs['Subsurface Weight'].default_value=.045
me.materials.append(m)
p.inputs['Specular IOR Level'].default_value=.22
sub=o.modifiers.new('Facial smoothing','SUBSURF');sub.levels=1
for sign in [-1,1]:
    center=np.array([sign*.293,8.2164,1.304])
    # Concentric iris and pupil surfaces sit on the spherical cornea.
    for n,dy,dim,rgb in [('Sclera',0,(.030,.031,.027),(.57,.49,.42)),('Iris',.0141,(.0128,.0034,.0128),(.048,.023,.010)),('Pupil',.0157,(.0054,.0015,.0054),(.004,.003,.002))]:
        loc=Vector(world(center));loc.y-=dy
        bpy.ops.mesh.primitive_uv_sphere_add(segments=32,ring_count=20,location=loc)
        e=bpy.context.object;e.name=n;e.dimensions=dim
        bpy.ops.object.transform_apply(location=True,rotation=False,scale=True)
        bind(e).add(list(range(len(e.data.vertices))),1,'REPLACE')
        e.data.materials.append(material(n,rgb,.28)[0])
        for po in e.data.polygons:po.use_smooth=True
bpy.data.images.remove(photo)
s.frame_set(76);bpy.context.view_layer.update()
def camera(pos,at,span):
    cam=s.camera;cam.location=pos;cam.rotation_euler=(Vector(at)-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.ortho_scale=span
def render(name,w,h):
    s.render.resolution_x=w;s.render.resolution_y=h;s.render.filepath=str(out/(name+'.png'));bpy.ops.render.render(write_still=True)
s.cycles.samples=20;s.frame_set(1);bpy.context.view_layer.update()
for pos,n in [((.03,-2.2,1.76),'PortraitFront'),((1.7,-.76,1.75),'PortraitProfile')]:
    camera(pos,(0,-.015,1.73),.35);render(n,510,530)
s.frame_set(76)
camera((-.97,-2.8,1.47),(0,-.12,1.02),1.13)
render('AnatomicalPlayer',800,690)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'AnatomicalPlayer.blend'))
s.frame_set(1);bpy.ops.object.select_all(action='DESELECT')
for ob in [rig,*rig.children,bpy.data.objects['Domino 2-3']]:ob.select_set(True)
bpy.ops.export_scene.fbx(filepath=str(out/'AnatomicalPlayer.fbx'),use_selection=True,add_leaf_bones=False,path_mode='COPY',embed_textures=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False)
