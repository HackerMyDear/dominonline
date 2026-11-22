"""Polish the seated costume and stage a keyed, portable tabletop performance."""
import bpy, math
from mathutils import Vector, Quaternion
from pathlib import Path

out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out/'SuitedPlayer.blend'))
s=bpy.context.scene
rig=bpy.data.objects['SK_SuitedPlayer']
s.frame_set(30)
def update(): bpy.context.view_layer.update()
def bone(name): return rig.pose.bones[name]
def aim_bone(name,direction):
    p=bone(name)
    basis=p.parent.matrix @ p.parent.bone.matrix_local.inverted() @ p.bone.matrix_local
    local=basis.to_3x3().inverted() @ direction
    p.rotation_mode='QUATERNION'
    q=Vector((0,1,0)).rotation_difference(local.normalized())
    q.make_compatible(p.rotation_quaternion)
    p.rotation_quaternion=q
    update()
def key(p,f): p.keyframe_insert(data_path='rotation_quaternion',frame=f)
def grip():
    return (bone('thumb.R').tail+bone('index.R').tail)*.5+Vector((0,0,-.002))

# Keep the waistband at the hips and distribute bending below the crotch.
for side in ['.L','.R']:
    trouser=bpy.data.objects['Trouser'+side]
    pelvis=trouser.vertex_groups.new(name='pelvis')
    thigh=trouser.vertex_groups['thigh'+side]
    for v in trouser.data.vertices:
        blend=max(0,min(1,(v.co.z-.836)/.164))
        if blend:
            thigh.add([v.index],1-blend,'REPLACE');pelvis.add([v.index],blend,'REPLACE')
jacket=bpy.data.objects['Tailored jacket']
jacket.shape_key_add(name='Basis')
hem=jacket.shape_key_add(name='Ease seated jacket hem')
for v in hem.data:
    t=max(0,min(1,(1.08-v.co.z)/.20))
    front=max(0,min(1,(.035-v.co.y)/.10))
    v.co.y-=.072*t*front
    v.co.z+=.115*t*front
    v.co.x*=1+.075*t
for f,value in [(1,0),(30,1)]:
    hem.value=value; hem.keyframe_insert(data_path='value',frame=f)

def material(name,c,rough=.45):
    m=bpy.data.materials.new(name);m.use_nodes=True
    shader=m.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value=(*c,1)
    shader.inputs['Roughness'].default_value=rough
    return m
felt=material('Bottle green baize',(.043,.125,.087),.90)
wood=material('Smoked oak',(.20,.099,.046))
ivory=material('Domino resin',(.86,.80,.62))
black=material('Inlaid graphite',(.018,.017,.013))
def box(name,pos,dims,m,bevel):
    bpy.ops.mesh.primitive_cube_add(size=1,location=pos)
    o=bpy.context.object;o.name=name;o.dimensions=dims
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    mod=o.modifiers.new('Radius','BEVEL');mod.width=bevel;mod.segments=3
    bpy.ops.object.modifier_apply(modifier=mod.name);o.data.materials.append(m);return o
tile=box('Domino 2-3',(0,0,0),(.026,.052,.012),ivory,.002)
details=[box('Centre line',(0,0,.00605),(.023,.0009,.0005),black,.0002)]
for x,y in [(-.006,-.018),(.006,-.007),(-.006,.007),(0,.013),(.006,.019)]:
    bpy.ops.mesh.primitive_cylinder_add(vertices=20,radius=.002,depth=.0004,location=(x,y,.0061))
    o=bpy.context.object;o.data.materials.append(black);details.append(o)
bpy.ops.object.select_all(action='DESELECT')
for o in [tile,*details]:o.select_set(True)
bpy.context.view_layer.objects.active=tile;bpy.ops.object.join()
# Solve shoulder and elbow together; the palm is oriented independently.
def reach(target,f,closed):
    p=bone('upperarm.R');a=p.head.copy();u=target-a
    L=p.length;M=bone('forearm.R').length
    d=min(u.length,L+M-.0002);u.normalize()
    pole=Vector((-.5,.5,-1));pole=(pole-u*pole.dot(u)).normalized()
    along=(L*L-M*M+d*d)/(2*d)
    elbow=a+u*along+pole*math.sqrt(max(0,L*L-along*along))
    aim_bone(p.name,elbow-a);aim_bone('forearm.R',target-bone('forearm.R').head)
    aim_bone('hand.R',Vector((.09,-.8,-.65)))
    for name in ['thumb','index','middle','ring','pinky']:
        p=bone(name+'.R')
        direction=Vector((-.1 if name=='thumb' else .10,-.25,-1 if closed else -.49))
        aim_bone(p.name,direction);key(p,f)
    for name in ['upperarm.R','forearm.R','hand.R']:key(bone(name),f)
s.frame_end=118
s.frame_set(50)
aim_bone('hand.L',Vector((-.15,-.92,-.44)));key(bone('hand.L'),50)
for name in ['thumb','index','middle','ring','pinky']:
    aim_bone(name+'.L',Vector((-.15,-.8,-.54)));key(bone(name+'.L'),50)
s.frame_set(50)
for name in ['upperarm','forearm','hand','thumb','index','middle','ring','pinky']:
    key(bone(name+'.R'),50)
surface=.747
for f,x,y,z,closed in [(62,-.265,-.345,.755,True),(76,-.215,-.40,.852,True),(89,-.12,-.46,.82,True),(97,-.12,-.46,.755,True),(105,-.12,-.42,.80,False),(118,-.215,-.33,.82,False)]:
    s.frame_set(f);target=Vector((x,y,z))+Vector((0,.06,.094))
    for _ in range(5):
        reach(target,f,closed);target+=Vector((x,y,z))-grip()
for f in range(62,98):
    s.frame_set(f);tile.location=grip();tile.keyframe_insert(data_path='location',frame=f)
rig.animation_data.action.name='Sit_PickUp_PlayDomino'
bpy.ops.object.select_all(action='DESELECT')
for o in [rig,*rig.children,tile]:o.select_set(True)
s.frame_set(1)
bpy.ops.export_scene.fbx(filepath=str(out/'TablePlayer.fbx'),use_selection=True,add_leaf_bones=False,path_mode='COPY',embed_textures=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False)
box('Walnut table lip',(0,-.734,surface-.037),(1.06,.88,.068),wood,.021)
box('Playing surface',(0,-.734,surface-.0025),(1.04,.864,.005),felt,.002)
for x in [-.42,.42]:
    for y in [-.40,-1.05]:box('Table leg',(x,y,.35),(.045,.045,.70),wood,.006)
box('Chair seat',(0,.035,.421),(.49,.41,.055),wood,.015)
box('Chair back',(0,.225,.64),(.48,.045,.43),wood,.022)
for x in [-.202,.202]:
    for y in [-.14,.21]:box('Chair leg',(x,y,.202),(.036,.036,.405),wood,.006)
cam=s.camera;cam.location=(-1.65,-2.85,1.67)
cam.rotation_euler=(Vector((-.04,-.17,.92))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.ortho_scale=1.37;s.render.resolution_x=760;s.render.resolution_y=690
for f,label in [(30,'Seated'),(62,'Grip'),(76,'Lift'),(97,'Place'),(105,'Release')]:s.timeline_markers.new(label,frame=f)
s.frame_set(76)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'TablePlayer.blend'))
s.render.filepath=str(out/'TablePlayer.png');bpy.ops.render.render(write_still=True)
for f in [62,76,97,118]:
    s.frame_set(f);print('TAKE',f,tuple(round(v,3) for v in tile.location))
