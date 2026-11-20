"""Build the Nar Həyəti courtyard tea house in Blender."""
import bpy
import math
import random
from mathutils import Vector
from pathlib import Path
from functools import lru_cache

out = Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
r = random.Random(73)
pi = math.pi
def mat(name, color, metal=0, glow=0):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*color, 1)
    m.use_nodes = True
    p = m.node_tree.nodes.get('Principled BSDF')
    for key,value in [('Base Color',(*color,1)),('Metallic',metal),('Roughness',.45),('Emission Color',(*color,1)),('Emission Strength',glow)]:
        p.inputs[key].default_value=value
    return m

sand=mat('Absheron limestone',(.66,.44,.25))
trim=mat('Carved ivory',(.88,.69,.45))
ink=mat('Midnight enamel',(.018,.081,.096))
tile=mat('Petrol glaze',(.028,.29,.29),.25)
ochre=mat('Saffron ochre',(.79,.37,.075))
red=mat('Madder velvet',(.39,.042,.046))
wood=mat('Oiled walnut',(.22,.09,.04))
brass=mat('Hammered brass',(.59,.33,.09),.72)
bulb=mat('Amber glass', (1,.48,.13),.15,3)
light=mat('Lantern wick',(1,.72,.36),0,5)
skyline=mat('Twilight stucco',(.20,.25,.31))
leaves=[mat('Citrus foliage '+str(i),c) for i,c in enumerate([(.04,.18,.09),(.095,.26,.105),(.14,.32,.13)])]
pool=mat('Turquoise water',(.025,.34,.34),.5)
amber=mat('Black tea',(.31,.069,.012),.18)
stone=[mat('Tumbled stone '+str(i),c) for i,c in enumerate([(.53,.37,.25),(.61,.45,.30),(.57,.40,.28)])]
def group(name):
    global collection
    collection=bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(collection)
@lru_cache(None)
def primitive(kind,dims,m):
    if kind=='box': bpy.ops.mesh.primitive_cube_add(size=1)
    elif kind=='ball': bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=10,radius=.5)
    else: bpy.ops.mesh.primitive_cylinder_add(vertices=int(kind),radius=.5,depth=1)
    o=bpy.context.object
    for v in o.data.vertices:
        for i in range(3): v.co[i]*=dims[i]
    if kind!='ball':
        b=o.modifiers.new('Polished edge','BEVEL')
        b.width=min(.024,min(dims)*.15)
        b.segments=2
        bpy.ops.object.modifier_apply(modifier=b.name)
    if kind=='ball':
        for f in o.data.polygons: f.use_smooth=True
    mesh=o.data
    mesh.materials.append(m)
    bpy.data.objects.remove(o,do_unlink=True)
    return mesh
def put(name,pos,dims,m,kind='box',rot=0):
    o=bpy.data.objects.new(name,primitive(kind,tuple(dims),m))
    collection.objects.link(o)
    o.location=pos
    o.rotation_euler.z=rot
    return o
def rod(name,a,b,w,m):
    a,b=Vector(a),Vector(b)
    o=put(name,(a+b)/2,(w,w,(b-a).length),m,'12')
    o.rotation_euler=(b-a).to_track_quat('Z','Y').to_euler()
def lamp(name,pos,power,color,size):
    data=bpy.data.lights.new(name,'POINT')
    data.energy=power
    data.color=color
    data.shadow_soft_size=size
    ob=bpy.data.objects.new(name,data)
    collection.objects.link(ob)
    ob.location=pos
def segment(name,outline,y,depth,m):
    n=len(outline)
    vs=[(x,v,z) for v in (y,y+depth) for x,z in outline]
    faces=[tuple(range(n)),tuple(reversed(range(n,2*n)))]
    faces += [(i,i+n,(i+1)%n+n,(i+1)%n) for i in range(n)]
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(vs,[],faces)
    mesh.materials.append(m)
    collection.objects.link(bpy.data.objects.new(name,mesh))
def arch(cx,y,base,radius,top):
    def at(a,rad): return (cx+rad*math.cos(a),base+rad*math.sin(a))
    for i in range(24):
        a,b=pi*i/24,pi*(i+1)/24
        p,q=at(a,radius),at(b,radius)
        segment('Arcade spandrel',[p,(p[0],top),(q[0],top),q],y,.38,sand)
        segment('Radial arch stone',[at(a+.002,radius-.025),at(a+.002,radius+.14),at(b-.002,radius+.14),at(b-.002,radius-.025)],y-.055,.49,trim if i%3 else sand)
group('01  |  Courtyard arcade')
for i in range(13):
    for j in range(17):
        put('Paving',(-6+i, -5+j,-.058),(.986,.986,.115),r.choice(stone))
for x in [-6,-2,2,6]:
    for z,w,h,m in [(.12,.6,.24,trim),(1.18,.39,1.96,sand),(2.18,.52,.15,trim),(2.29,.66,.12,trim),(3.60,.4,2.62,sand)]:
        put('Arcade pier',(x,2,z),(w,.52,h),m)
for x in [-4,0,4]: arch(x,1.82,2.35,1.8,4.91)
put('Arcade fascia',(0,1.94,4.88),(12.6,.63,.22),trim)
put('Loggia roof',(0,-1.65,4.99),(12.6,7.6,.17),sand)
for x in range(-6,7): put('Exposed rafter',(x,-1.6,4.83),(.11,7.2,.20),wood)
put('West wall',(-6.22,-1.65,2.45),(.24,7.2,4.9),sand)
put('East wall',(6.22,-1.65,2.45),(.24,7.2,4.9),sand)
group('02  |  Tea salon')
for x in [-4,0,4]:
    y=-.42
    put('Woven rug',(x,y,.012),(3.20,2.84,.022),ink)
    for dx in [-1.47,1.47]: put('Kilım border',(x+dx,y,.027),(.10,2.68,.012),ochre)
    for dy in [-1.28,1.28]:
        put('Kilım border',(x,y+dy,.027),(2.92,.10,.012),ochre)
    for i in range(11):
        for dy in [-1.07,1.07]:
            put('Woven lozenge',(x-1.28+i*.255,y+dy,.031),(.135,.135,.01),trim,'box',pi/4)
    for sign in [-1,1]:
        sx=x+sign*1.02
        put('Divan plinth',(sx,y,.23),(.66,1.68,.37),wood)
        put('Velvet seat',(sx,y,.45),(.69,1.66,.17),red)
        put('Divan back',(sx+sign*.29,y,.70),(.14,1.72,.66),wood)
        for k in [-1,0,1]:
            o=put('Silk cushion',(sx+sign*.23,y+.50*k,.72),(.22,.49,.46),tile if k==0 else red)
            o.rotation_euler.y=.14*sign
    put('Pedestal base',(x,y,.12),(.62,.62,.15),wood,'8')
    put('Turned pedestal',(x,y,.42),(.30,.30,.55),wood,'8')
    put('Brass table rim',(x,y,.732),(1.35,1.35,.085),brass,'8',pi/8)
    put('Walnut playing surface',(x,y,.776),(1.32,1.32,.048),wood,'8',pi/8)
    for k in range(4):
        xx=x-.26+k*.12
        put('Bone domino',(xx,y,.822),(.112,.21,.044),trim)
        put('Domino divider',(xx,y,.846),(.10,.006,.004),brass)
        for t in range(k+1):
            put('Domino pip',(xx+(.025 if t%2 else -.025),y+.047+(.032 if t>1 else 0),.846),(.016,.016,.004),ink,'12')
        put('Domino pip',(xx,y-.055,.846),(.016,.016,.004),ink,'12')
    for dx,dy in [(-.39,.22),(.33,-.23)]:
        for dz,w,h,m,k in [(.014,.18,.025,trim,'32'),(.09,.099,.14,amber,'ball'),(.16,.114,.064,amber,'ball'),(.191,.112,.009,brass,'32')]:
            put('Armudu tea service',(x+dx,y+dy,.80+dz),(w,w,h),m,k)
def lantern(x,y,top,drop):
    z=top-drop
    rod('Pendant chain',(x,y,z+.32),(x,y,top),.018,brass)
    for dz,w,h,m,k in [(0,.30,.43,bulb,'8'),(.25,.34,.09,brass,'8'),(-.25,.31,.09,brass,'8'),(-.34,.08,.14,brass,'ball')]:
        put('Pierced lantern',(x,y,z+dz),(w,w,h),m,k)
    for i in range(8):
        a=i*pi/4
        rod('Lantern frame',(x+.15*math.cos(a),y+.15*math.sin(a),z-.22),(x+.15*math.cos(a),y+.15*math.sin(a),z+.22),.012,brass)
    lamp('Lantern glow',(x,y,z-.38),115,(1,.60,.31),.35)
for x in [-4,0,4]: lantern(x,-.42,4.82,1.45)
group('03  |  Fountain and pomegranate grove')
for side in [-1,1]:
    x=side*6.23
    put('Courtyard side enclosure',(x,6.05,1.59),(.32,8.4,3.18),sand)
    put('Side parapet coping',(x,6.05,3.20),(.46,8.4,.13),trim)
    for y in [3.5,6,8.5]:
        put('Garden pilaster',(x-side*.18,y,1.6),(.22,.36,3.2),trim)
for z,w,h,m in [(.09,2.95,.18,trim),(.21,2.68,.18,tile),(.32,2.76,.12,trim),(.387,2.48,.022,pool),(.60,.34,.42,brass),(.85,1.04,.13,trim),(.93,.88,.035,pool),(1.1,.17,.32,brass)]:
    put('Octagonal fountain',(0,5.7,z),(w,w,h),m,'8',pi/8)
for i in range(8):
    a=i*pi/4
    for j in range(6):
        def jet(t): return (.48*math.cos(a)*(1+t),5.7+.48*math.sin(a)*(1+t),.93+.12*t-.66*t*t)
        rod('Water stream',jet(j/6),jet((j+1)/6),.019,pool)
for x,y in [(-3.5,5.8),(3.75,6.7),(-5,9)]:
    put('Tree planter',(x,y,.27),(1.26,1.26,.53),tile,'8')
    rod('Trunk',(x,y,.49),(x+.07,y,2.1),.19,wood)
    for i in range(19):
        a=i*2.4
        rad=r.uniform(.32,1.05)
        end=(x+rad*math.cos(a),y+rad*math.sin(a),r.uniform(2.05,3.25))
        rod('Fruit branch',(x+.07,y,1.58),end,.061,wood)
        put('Leaf cluster',end,(.88,.73,.64),r.choice(leaves),'ball',a)
        put('Pomegranate',(end[0]+.18,end[1]-.22,end[2]-.19),(.145,.145,.15),red,'ball')
for x in [-5,-2.5,0,2.5,5]:
    put('Garden wall',(x,10,1.6),(2.5,.34,3.2),sand)
    put('Garden cornice',(x,10,3.22),(2.5,.46,.16),trim)
    put('Enamel panel',(x,9.8,1.72),(1.46,.07,1.66),ink)
    for i in range(5):
        for j in range(5): put('Zellige star',(x+(i-2)*.25,9.75,1.72+(j-2)*.28),(.16,.05,.16),tile if (i+j)%2 else ochre).rotation_euler.y=pi/4
for i in range(19):
    x=-14+i*1.65
    h=r.uniform(3.7,7)
    put('Old town roofline',(x,14,h/2),(1.62,2,h),skyline)
    for dx in [-.43,.33]:
        put('Distant lit window',(x+dx,12.98,h-.67),(.25,.04,.50),bulb)
for line_y in [4.8,8]:
    for i in range(24):
        def point(t): return (-6+12*t,line_y,4.15-.94*math.sin(t*pi))
        p=point(i/24)
        rod('Festoon wire',p,point((i+1)/24),.016,ink)
        if i%2==1: put('Festoon bulb',(p[0],p[1],p[2]-.05),(.09,.09,.13),light,'ball')
for x in [-3,0,3]: lamp('Garden light',(x,5,2.85),175,(1,.67,.38),.6)
group('04  |  Dusk lighting')
s=bpy.context.scene
s.world=bpy.data.worlds.new('Blue hour')
s.world.use_nodes=True
s.world.node_tree.nodes['Background'].inputs[0].default_value=(.17,.26,.46,1)
s.world.node_tree.nodes['Background'].inputs[1].default_value=.72
def area(pos,target,power,color,size):
    bpy.ops.object.light_add(type='AREA',location=pos)
    o=bpy.context.object
    o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
    o.data.energy=power
    o.data.color=color
    o.data.size=size
area((0,-4.9,3.9),(0,1,1),950,(1,.74,.52),7)
area((0,7,6),(0,2,0),1050,(.51,.69,1),8)
bpy.ops.object.camera_add(location=(-1.70,-5.35,1.68))
cam=bpy.context.object
cam.rotation_euler=(Vector((.13,3.5,1.81))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.lens=20
s.camera=cam
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D': a.spaces.active.region_3d.view_perspective='CAMERA'
s.render.engine='CYCLES'
s.cycles.samples=14
s.cycles.use_denoising=True
s.render.resolution_x=1160
s.render.resolution_y=700
s.render.resolution_percentage=100
s.render.filepath='//NarHeyeti.png'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'NarHeyeti.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'NarHeyeti.glb'),export_format='GLB')
bpy.ops.render.render(write_still=True)
