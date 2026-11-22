"""Fit continuous anatomical arms and articulated hands to the domino player."""
import bpy, json, math
from pathlib import Path
from collections import defaultdict
from mathutils import Vector, Matrix, Quaternion

out=Path(__file__).resolve().parent
anatomy=out.parent/'SuitedPlayer/Anatomy'
verts=[];groups=defaultdict(list);group=''
for ln in (anatomy/'base.obj').read_text().splitlines():
    if ln.startswith('v '):verts.append(Vector(list(map(float,ln.split()[1:]))))
    elif ln.startswith('g '):group=ln.split()[1]
    elif ln.startswith('f '):groups[group].append([int(a.split('/')[0])-1 for a in ln.split()[1:]])
for ln in (anatomy/'male.target').read_text().splitlines():
    f=ln.split()
    if f and f[0].isdigit():verts[int(f[0])]+=Vector(list(map(float,f[1:])))
weights=json.loads((out/'weights.mhw').read_text())['weights']
bpy.ops.wm.open_mainfile(filepath=str(out.parent/'SuitedPlayer/AnatomicalPlayer.blend'))
s=bpy.context.scene;s.frame_set(1);rig=bpy.data.objects['SK_SuitedPlayer']
names=['thumb','index','middle','ring','pinky']
def joint(group):
    ids=set(i for f in groups[group] for i in f)
    return sum((verts[i] for i in ids),Vector())/len(ids)
def frame(distal,across):
    d=distal.normalized();a=(across-d*across.dot(d)).normalized()
    return Matrix([a,d,a.cross(d)]).transposed()
def update():bpy.context.view_layer.update()
def pb(n):return rig.pose.bones[n]
def newmat():
    m=bpy.data.materials.new('Skin • hands and forearms');m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(.52,.295,.208,1)
    p.inputs['Roughness'].default_value=.54;p.inputs['Subsurface Weight'].default_value=.07
    nt=m.node_tree;n=nt.nodes.new('ShaderNodeTexNoise');n.inputs['Scale'].default_value=410
    bump=nt.nodes.new('ShaderNodeBump');bump.inputs['Strength'].default_value=.13;bump.inputs['Distance'].default_value=.00042
    nt.links.new(n.outputs[0],bump.inputs['Height']);nt.links.new(bump.outputs[0],p.inputs['Normal'])
    return m
skin=newmat()
for sign,side in [(1,'L'),(-1,'R')]:
    suf='.'+side
    for name in ['Palm']+names:bpy.data.objects.remove(bpy.data.objects[name+suf],do_unlink=True)
    def src(n):return joint('joint-'+side.lower()+'-'+n)
    source=[src(n) for n in ['shoulder','elbow','hand']]
    target=[rig.data.bones[n+suf].head_local.copy() for n in ['upperarm','forearm','hand']]
    def align(a,b):return a.rotation_difference(b).to_matrix()*(b.length/a.length)
    upper=align(source[1]-source[0],target[1]-target[0])
    lower=align(source[2]-source[1],target[2]-target[1])
    forward=src('finger-3-1')-source[2]
    lateral=src('finger-2-1')-src('finger-5-1')
    handframe=frame(Vector((sign*.01,-.05,-1)),Vector((0,-1,0))) @frame(forward,lateral).transposed()
    def handmap(v):return target[2]+handframe@(v-source[2])*.096
    # Original weighted joint landmarks register each phalanx to its knuckle.
    bpy.context.view_layer.objects.active=rig;rig.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
    eb=rig.data.edit_bones
    for i,name in enumerate(names,1):
        for j in range(1,4):
            key=name+(str(j) if j>1 else '')+suf
            b=eb.get(key) or eb.new(key)
            b.head=handmap(src(f'finger-{i}-{j}'));b.tail=handmap(src(f'finger-{i}-{j+1}'))
            b.parent=eb['hand'+suf if j==1 else name+('2' if j==3 else '')+suf]
            b.use_connect=j>1
    bpy.ops.object.mode_set(mode='OBJECT')
    vertex_weights=defaultdict(lambda:defaultdict(float))
    for name,entries in weights.items():
        if not name.endswith(suf):continue
        if name.startswith('finger'):
            i,j=map(int,name.split('.')[0][6:].split('-'))
            dest=names[i-1]+(str(j) if j>1 else '')+suf
        elif name.startswith(('wrist','metacarpal','hand')):dest='hand'+suf
        elif name.startswith('lowerarm'):dest='forearm'+suf
        elif name.startswith('upperarm'):dest='upperarm'+suf
        else:continue
        for idx,value in entries:vertex_weights[idx][dest]+=value
    faces=[f for f in groups['body'] if all(sum(vertex_weights[i].values())>.25 for i in f)]
    ids=sorted({i for f in faces for i in f});remap={i:j for j,i in enumerate(ids)}
    pos=[]
    for i in ids:
        vw=vertex_weights[i];total=sum(vw.values());v=verts[i]
        uw=vw['upperarm'+suf]/total;lw=vw['forearm'+suf]/total
        pos.append((target[0]+upper@(v-source[0]))*uw+(target[1]+lower@(v-source[1]))*lw+handmap(v)*(1-uw-lw))
    mesh=bpy.data.meshes.new('Continuous arm topology'+suf);mesh.from_pydata(pos,[],[[remap[i] for i in f] for f in faces]);mesh.update()
    o=bpy.data.objects.new('Anatomical arm'+suf,mesh);bpy.context.collection.objects.link(o);o.parent=rig
    mesh.materials.append(skin)
    for poly in mesh.polygons:poly.use_smooth=True
    for i in ids:
        vw=vertex_weights[i];top=sorted(vw.items(),key=lambda t:-t[1])[:4];total=sum(w for n,w in top)
        for n,w in top:
            if w>0:(o.vertex_groups.get(n) or o.vertex_groups.new(name=n)).add([remap[i]],w/total,'REPLACE')
    arm=o.modifiers.new('Skinning','ARMATURE');arm.object=rig;arm.use_deform_preserve_volume=True
    # Keep the covered anatomical upper arm inside the fitted jacket sleeve.
    for i,p in enumerate(mesh.vertices):
        z=p.co.z; shoulder,elbow,wrist=target
        a,b=(shoulder,elbow) if z>elbow.z else (elbow,wrist)
        frac=max(0,min(1,(z-a.z)/(b.z-a.z)));axis=a.lerp(b,frac)
        shrink=min(1,max(0,(z-wrist.z-.003)/.037))*.50
        p.co.x+=(axis.x-p.co.x)*shrink;p.co.y+=(axis.y-p.co.y)*shrink
        if z>shoulder.z-.085:
            t=min(1,(z-shoulder.z+.085)/.085)
            p.co.x+=(shoulder.x-p.co.x)*t
            p.co.y+=(shoulder.y-p.co.y)*t
            p.co.z=min(p.co.z,shoulder.z-.023)
    smooth=o.modifiers.new('Knuckle contours','SUBSURF');smooth.levels=1;smooth.render_levels=1;smooth.show_viewport=False
    sleeve=bpy.data.objects['Sleeve'+suf]
    for vtx in sleeve.data.vertices:
        t=max(0,min(1,(wrist.z+.069-vtx.co.z)/.069))
        vtx.co.x+=(wrist.x-vtx.co.x)*.27*t
        vtx.co.y+=(wrist.y-vtx.co.y)*.30*t
    print('ARM',side,len(ids),'vertices',len(faces),'faces')

def aim(p,d):
    basis=p.parent.matrix@p.parent.bone.matrix_local.inverted()@p.bone.matrix_local
    local=basis.to_3x3().inverted()@d
    q=Vector((0,1,0)).rotation_difference(local.normalized());q.make_compatible(p.rotation_quaternion)
    p.rotation_mode='QUATERNION';p.rotation_quaternion=q;update()
def key(p,f):p.keyframe_insert(data_path='rotation_quaternion',frame=f)
def fingers(side,f,closed):
    suf='.'+side;sign=1 if side=='L' else -1
    for name in names:
        for j in range(1,4):
            p=pb(name+(str(j) if j>1 else '')+suf)
            ang=0 if f==1 else ((.12 if name in ['thumb','index'] else .32)*closed+.10)
            axis=p.bone.matrix_local.to_3x3().inverted()@Vector((0,sign,0))
            p.rotation_mode='QUATERNION';p.rotation_quaternion=Quaternion(axis.normalized(),ang);key(p,f)
    update()
def solve_tip(name,target,f):
    chain=[pb(name+suffix+'.R') for suffix in ['','2','3']]
    for _ in range(7):
        for p in reversed(chain):
            tip=chain[-1].tail;v1=tip-p.head;v2=target-p.head
            if min(v1.length,v2.length)<1e-6:continue
            q=v1.rotation_difference(v2);aim(p,q@(p.tail-p.head))
    for p in chain:key(p,f)
def grip():return (pb('thumb3.R').tail+pb('index3.R').tail)*.5
def arm_to(wrist):
    p=pb('upperarm.R');a=p.head.copy();u=wrist-a;d=min(u.length,p.length+pb('forearm.R').length-.0001);u.normalize()
    pole=Vector((-.55,.55,-1));pole=(pole-u*pole.dot(u)).normalized()
    along=(p.length**2-pb('forearm.R').length**2+d*d)/(2*d)
    elbow=a+u*along+pole*math.sqrt(max(0,p.length**2-along**2))
    aim(p,elbow-a);aim(pb('forearm.R'),wrist-pb('forearm.R').head)
    aim(pb('hand.R'),Vector((.12,-.85,-.72)))
tile=bpy.data.objects['Domino 2-3']
for f in [1,30,50,62,76,89,97,105,118]:
    s.frame_set(f)
    for side in ['L','R']:fingers(side,f,float(f>=62 and f<=97))
    if f<62:continue
    touch=tile.location.copy()+Vector((0,0,.004))
    if f>97:touch+=Vector((-.048,.04,.055))
    wrist=touch+Vector((-.018,.115,.102))
    for _ in range(4):
        arm_to(wrist);wrist+=touch-grip()
    if f<=97:
        span=Vector((.013,0,0))
        for n,pt in [('thumb',touch+span),('index',touch-span)]:solve_tip(n,pt,f)
    for n in ['upperarm.R','forearm.R','hand.R']:key(pb(n),f)
    print('grip midpoint error mm',f,round((grip()-touch).length*1000,1))
rig.animation_data.action.name='DominoPlayer_SitPickPlace'
for side in ['L','R']:bpy.data.objects['Anatomical arm.'+side].modifiers['Knuckle contours'].show_viewport=True
s.frame_set(1);bpy.ops.object.select_all(action='DESELECT')
for ob in [rig,*rig.children,tile]:ob.select_set(True)
bpy.context.view_layer.objects.active=rig
bpy.ops.export_scene.fbx(filepath=str(out/'DominoPlayer.fbx'),use_selection=True,add_leaf_bones=False,path_mode='COPY',embed_textures=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False)
s.frame_set(76);cam=s.camera
def view(loc,at,width):
    cam.location=loc;cam.rotation_euler=(Vector(at)-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.ortho_scale=width
def render(name):
    s.render.filepath=str(out/(name+'.png'));bpy.ops.render.render(write_still=True)
view((-.82,-2.5,1.56),(0,-.16,1.04),1.26)
s.render.resolution_x=900;s.render.resolution_y=720;s.cycles.samples=20
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'DominoPlayer.blend'));render('DominoPlayer')
g=grip();view(g+Vector((-.32,-.53,.25)),g,.285);render('HandGrip')
