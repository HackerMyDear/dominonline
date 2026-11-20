import bpy, math, random
from pathlib import Path
from mathutils import Vector
from functools import lru_cache

out = Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
r = random.Random(52)
def material(name, rgb, metal=0):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*rgb,1)
    m.use_nodes = True
    p = m.node_tree.nodes.get("Principled BSDF")
    p.inputs['Base Color'].default_value = (*rgb,1)
    p.inputs['Metallic'].default_value = metal
    p.inputs['Roughness'].default_value = .46
    return m
oak,walnut,green,cream,iron,gold,clay,water,far,near,leaf,coffee = [
    material(n,c,m) for n,c,m in [
    ('Honey oak',(.43,.22,.093),0),('Smoked walnut',(.19,.081,.038),0),
    ('Juniper velvet',(.055,.19,.135),0),('Warm porcelain',(.89,.79,.62),0),
    ('Blackened steel',(.034,.043,.041),.5),('Brushed brass',(.67,.40,.12),.65),
    ('Terracotta',(.55,.17,.078),0),('Lake',(.13,.46,.49),.25),
    ('Distant ridge',(.29,.44,.50),0),('Pine ridge',(.12,.30,.29),0),
    ('Sage',(.23,.39,.18),0),('Espresso',(.052,.024,.013),0)]]
glass=material('Clear glazing',(.79,.92,.97))
glass.node_tree.nodes.get('Principled BSDF').inputs['Alpha'].default_value=.045
@lru_cache(None)
def mesh(shape,size,mat):
    if shape=='box': bpy.ops.mesh.primitive_cube_add(size=1)
    elif shape=='cone': bpy.ops.mesh.primitive_cone_add(vertices=12,radius1=.5,radius2=0,depth=1)
    elif shape=='orb': bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=10,radius=.5)
    else: bpy.ops.mesh.primitive_cylinder_add(vertices=40,radius=.5,depth=1)
    o=bpy.context.object
    for v in o.data.vertices:
        for i in range(3): v.co[i]*=size[i]
    if shape in ('box','disc'):
        b=o.modifiers.new('Soft edges','BEVEL')
        b.width=min(.035,min(size)*.19)
        b.segments=3
        bpy.ops.object.modifier_apply(modifier=b.name)
    data=o.data
    data.materials.append(mat)
    bpy.data.objects.remove(o,do_unlink=True)
    return data
def piece(name,pos,size,mat,shape='box',angle=0):
    o=bpy.data.objects.new(name,mesh(shape,tuple(size),mat))
    bpy.context.collection.objects.link(o)
    o.location=pos
    o.rotation_euler.z=angle
    return o
def label(words,x,y,z,size):
    bpy.ops.object.text_add(location=(x,y,z),rotation=(math.pi/2,0,0))
    o=bpy.context.object
    o.data.body=words
    o.data.align_x='CENTER'
    o.data.size=size
    o.data.extrude=.002
    o.data.materials.append(cream)
    bpy.ops.object.convert(target='MESH')
for i in range(40):
    for j in range(4):
        piece('Parquet plank',(-5.85+i*.3,-3.75+j*2.5,-.055),(.297,2.492,.11),r.choice([oak,oak,walnut]))
piece('Ceiling',(0,0,4.2),(12,10,.2),cream)
for x in range(-6,7,2): piece('Roof beam',(x,0,4),(.16,10,.24),walnut)
piece('West plaster',(-6,0,2),(.18,10,4),clay)
piece('South plaster',(-2,-5,2),(8,.18,4),cream)
piece('Entry jamb',(4.8,-5,2),(2.4,.18,4),cream)
piece('Entry header',(2.8,-5,3.3),(1.6,.18,1.4),cream)
for side in [0,1]:
    length=12 if not side else 10
    def frame(name,u,z,w,d,h,m):
        piece(name,(u,5,z) if not side else (6,u,z),(w,d,h) if not side else (d,w,h),m)
    for z,h,m in [(.25,.5,green),(.53,.08,oak),(3.43,.055,iron),(3.98,.09,iron)]:
        frame('Window rail',0,z,length,.14,h,m)
    for i in range(length//2):
        u=-length/2+1+i*2
        frame('Picture glass',u,2.24,1.94,.015,3.36,glass)
    for i in range(0,length+1,2): frame('Window mullion',i-length/2,2.23,.065,.1,3.45,iron)
piece('Lake surface',(0,51,-.95),(300,108,.12),water)
for j,(y,m) in enumerate([(54,far),(33,near)]):
    for i in range(17):
        x=-95+12*i
        o=piece('Mountain shoulder',(x,y+r.uniform(-3,3),-2),(r.uniform(21,33),16,r.uniform(9,24)),m,'orb')
        o.rotation_euler.y=r.uniform(-.35,.35)
for i in range(85):
    x=r.uniform(-58,58)
    y=r.uniform(20,25)
    h=r.uniform(1.5,4)
    piece('Shore pine',(x,y,h/2-.98),(h*.42,h*.42,h),near,'cone')
for i in range(50):
    piece('Lake ripple',(r.uniform(-34,34),r.uniform(7,20),-.88),(r.uniform(.4,2),.055,.016),far,'orb')
def cup(x,y,z):
    piece('Saucer',(x,y,z+.012),(.17,.17,.024),cream,'disc')
    piece('Demitasse',(x,y,z+.064),(.108,.108,.10),cream,'disc')
    piece('Crema',(x,y,z+.115),(.088,.088,.004),coffee,'disc')
    piece('Cup ear',(x+.061,y,z+.072),(.044,.023,.038),cream,'orb')
def plant(x,y,z,s):
    piece('Earthenware vase',(x,y,z+.16*s),(.38*s,.38*s,.32*s),clay,'disc')
    for i in range(13):
        a=i*2.4
        o=piece('Lance leaf',(x+.14*s*math.cos(a),y+.14*s*math.sin(a),z+s*(.42+.05*(i%3))),(.105*s,.038*s,.48*s),leaf if i%2 else green,'orb',a)
        o.rotation_euler.y=.6
for x,y in [(-.8,3.25),(3.5,3.25),(3.55,-.4),(-.8,-.45)]:
    piece('Cafe tabletop',(x,y,.81),(1.45,1.05,.075),oak)
    for dx in [-.53,.53]:
        piece('Trestle',(x+dx,y,.4),(.09,.66,.79),walnut)
    cup(x-.43,y+.23,.85)
    plant(x+.48,y+.26,.85,.37)
    for k in range(5):
        tx=x-.26+k*.105
        piece('Domino ivory',(tx,y-.12,.865),(.099,.19,.03),cream)
        piece('Score line',(tx,y-.12,.882),(.085,.006,.003),gold)
        for q in range(1+k%3):
            piece('Inlaid pip',(tx+(q-1)*.023,y-.17+q*.019,.883),(.014,.014,.003),iron,'disc')
    for sign in [-1,1]:
        cy=y+sign*.84
        piece('Chair cushion',(x,cy,.47),(.56,.55,.12),green)
        piece('Upholstered back',(x,cy+sign*.23,.76),(.56,.085,.52),green)
        for dx in [-.21,.21]:
            for dy in [-.19,.19]: piece('Chair foot',(x+dx,cy+dy,.21),(.045,.045,.42),walnut)
piece('Bar body',(-4,1,.55),(2.6,3.55,1.1),green)
piece('Travertine counter',(-4,1,1.13),(2.73,3.7,.10),cream)
for i in range(34): piece('Reeded bar front',(-2.685,-.68+i*.102,.55),(.04,.045,.99),oak)
piece('Coffee machine',(-4.4,1.7,1.47),(.87,.54,.59),iron)
piece('Machine brass fascia',(-4.4,1.412,1.56),(.79,.04,.17),gold)
for i in range(4): cup(-4.72+i*.21,1.7,1.77)
piece('Menu panel',(-4,3.25,2.65),(2.85,.12,1.35),green)
label('G O L   S A H I L I',-4,3.17,2.91,.23)
label('K O F E   /   D O M I N O',-4,3.17,2.62,.105)
label('Espresso     3     /     Latte     5',-4,3.17,2.34,.124)
for x in [-5.2,-2.8]: piece('Sign standard',(x,3.25,1.2),(.055,.055,2.4),gold)
for x,y in [(5.3,4.2),(-5.4,-3.8),(5.3,-3.9)]: plant(x,y,0,1.8)
for x in [-4,-.8,3.5]:
    for y in [2.7,-.7]:
        piece('Pendant flex',(x,y,3.65),(.019,.019,.82),iron,'disc')
        piece('Opal pendant',(x,y,3.12),(.44,.44,.38),cream,'orb')
        piece('Pendant cap',(x,y,3.31),(.14,.14,.10),gold,'disc')
s=bpy.context.scene
s.world=bpy.data.worlds.new('Daylight')
s.world.use_nodes=True
s.world.node_tree.nodes['Background'].inputs[0].default_value=(.70,.83,.98,1)
for pos,power,color in [((0,0,3.91),650,(1,.83,.64)),((-3,2,3.85),360,(1,.77,.55))]:
    bpy.ops.object.light_add(type='AREA',location=pos)
    bpy.context.object.data.energy=power
    bpy.context.object.data.size=5
    bpy.context.object.data.color=color
bpy.ops.object.camera_add(location=(1.5,-4.75,1.74))
cam=bpy.context.object
cam.rotation_euler=(Vector((-.45,2.7,1.48))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.lens=19
s.camera=cam
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D': a.spaces.active.region_3d.view_perspective='CAMERA'
s.render.engine='CYCLES'
s.cycles.samples=5
s.cycles.use_denoising=True
s.render.resolution_x=960
s.render.resolution_y=600
s.render.resolution_percentage=100
s.render.filepath='//Cafe.png'
bpy.ops.wm.save_as_mainfile(filepath=str(out/'GolSahili.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'GolSahili.glb'),export_format='GLB')
bpy.ops.render.render(write_still=True)
