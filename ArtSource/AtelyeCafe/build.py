"""Atelye: a daylight café interior, built at metre scale."""
import bpy, math, random
from pathlib import Path
from mathutils import Vector
from functools import lru_cache

out=Path(__file__).resolve().parent
assets=out.parent/'ThirdParty'/'PolyHaven'
bpy.ops.wm.read_factory_settings(use_empty=True)
r=random.Random(82)
pi=math.pi
def mat(name,rgb,rough=.48,metal=0):
    m=bpy.data.materials.new(name); m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*rgb,1)
    p.inputs['Roughness'].default_value=rough
    p.inputs['Metallic'].default_value=metal
    return m
def scanned(m,folder,prefix):
    nt=m.node_tree; p=nt.nodes.get('Principled BSDF')
    for node in list(nt.nodes):
        if node not in [p,nt.nodes.get('Material Output')]: nt.nodes.remove(node)
    for suffix,socket in [('diff','Base Color'),('rough','Roughness'),('nor_dx','Normal')]:
        path=next((assets/folder).rglob(prefix+'_'+suffix+'_1k.*'))
        n=nt.nodes.new('ShaderNodeTexImage'); n.image=bpy.data.images.load(str(path),check_existing=True)
        if suffix!='diff': n.image.colorspace_settings.name='Non-Color'
        output=n.outputs[0]
        if suffix=='nor_dx':
            invert=nt.nodes.new('ShaderNodeVectorMath'); invert.operation='MULTIPLY_ADD'
            invert.inputs[1].default_value=(1,-1,1); invert.inputs[2].default_value=(0,1,0)
            nt.links.new(output,invert.inputs[0])
            normal=nt.nodes.new('ShaderNodeNormalMap'); normal.inputs['Strength'].default_value=.43
            nt.links.new(invert.outputs[0],normal.inputs['Color']); output=normal.outputs[0]
        nt.links.new(output,p.inputs[socket])
def grain(m,scale,strength,distance):
    nt=m.node_tree; n=nt.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=scale
    coord=nt.nodes.new('ShaderNodeTexCoord'); nt.links.new(coord.outputs['Object'],n.inputs[0])
    b=nt.nodes.new('ShaderNodeBump'); b.inputs['Strength'].default_value=strength; b.inputs['Distance'].default_value=distance
    nt.links.new(n.outputs[0],b.inputs['Height']); nt.links.new(b.outputs[0],nt.nodes.get('Principled BSDF').inputs['Normal'])
walnut=mat('Quarter-cut walnut',(.25,.11,.05)); scanned(walnut,'walnut_veneer','walnut_veneer')
floor=mat('Laid parquet',(.3,.18,.09)); scanned(floor,'rectangular_parquet','rectangular_parquet')
wall=mat('Chalk limewash',(.65,.57,.43),.84); grain(wall,145,.27,.008)
green=mat('Bottle green lacquer',(.028,.082,.068),.3)
brass=mat('Brushed champagne brass',(.56,.35,.14),.30,.79)
black=mat('Graphite iron',(.025,.025,.021),.36,.55)
ivory=mat('Bone china',(.87,.83,.71),.2)
coffee=mat('Espresso crema',(.17,.063,.017),.17)
stone=mat('Cream travertine',(.61,.49,.36),.37); grain(stone,85,.25,.006)
tile=mat('Olive glazed tile',(.14,.21,.145),.19)
paper=mat('Uncoated paper',(.82,.72,.52),.88)
ink=mat('Letterpress umber',(.12,.059,.027))
glass=mat('Window glass',(.96,.98,1),.04)
p=glass.node_tree.nodes.get('Principled BSDF'); p.inputs['Transmission Weight'].default_value=1;p.inputs['IOR'].default_value=1.46
@lru_cache(None)
def mesh(kind,dims,m):
    if kind=='box': bpy.ops.mesh.primitive_cube_add(size=1)
    else: bpy.ops.mesh.primitive_cylinder_add(vertices=64,radius=.5,depth=1)
    o=bpy.context.object
    for v in o.data.vertices:
        for i in range(3): v.co[i]*=dims[i]
    if m in (floor,walnut):
        uv=o.data.uv_layers.active.data
        for face in o.data.polygons:
            axis=max(range(3),key=lambda i:abs(face.normal[i]))
            indices=[i for i in range(3) if i!=axis]
            for li in face.loop_indices:
                co=o.data.vertices[o.data.loops[li].vertex_index].co
                uv[li].uv=[co[i]/(2.4 if m==floor else 1.2) for i in indices]
    b=o.modifiers.new('Eased edges','BEVEL'); b.width=min(.024,min(dims)*.18); b.segments=3
    bpy.ops.object.modifier_apply(modifier=b.name)
    data=o.data; data.materials.append(m); bpy.data.objects.remove(o,do_unlink=True)
    return data
def part(n,pos,dims,m,k='box',rot=0):
    o=bpy.data.objects.new(n,mesh(k,tuple(dims),m)); bpy.context.collection.objects.link(o)
    o.location=pos; o.rotation_euler.z=rot; return o
def turned(n,pos,profile,m):
    vs=[]; fs=[]; steps=64
    for rad,z in profile:
        for i in range(steps):
            a=i*2*pi/steps; vs.append((rad*math.cos(a),rad*math.sin(a),z))
    for j in range(len(profile)-1):
        for i in range(steps):
            a=j*steps+i; b=j*steps+(i+1)%steps; fs.append((a,b,b+steps,a+steps))
    data=bpy.data.meshes.new(n); data.from_pydata(vs,[],fs); data.materials.append(m)
    for face in data.polygons: face.use_smooth=True
    o=bpy.data.objects.new(n,data); bpy.context.collection.objects.link(o); o.location=pos; return o
def rod(n,a,b,d,m):
    a,b=Vector(a),Vector(b); o=part(n,(a+b)/2,(d,d,(a-b).length),m,'round')
    o.rotation_euler=(b-a).to_track_quat('Z','Y').to_euler()
font=bpy.data.fonts.load('C:/Windows/Fonts/georgia.ttf')
def sign(words,x,y,z,size,m):
    bpy.ops.object.text_add(location=(x,y,z),rotation=(pi/2,0,0))
    o=bpy.context.object; o.data.body=words; o.data.font=font; o.data.align_x='CENTER'
    o.data.size=size; o.data.extrude=.0015; o.data.materials.append(m); bpy.ops.object.convert(target='MESH')
part('Parquet',(0,0,-.07),(8.4,10.1,.14),floor)
part('Ceiling',(0,0,3.55),(8.4,10.1,.13),wall)
for x in [-4.17,4.17]:
    part('Low wall',(x,0,.44),(.18,10,.88),wall)
    part('Stone sill',(x,0,.89),(.31,10,.065),stone)
part('East wall',(4.17,0,2.18),(.18,10,2.6),wall)
part('Café back wall',(0,5,1.75),(8.4,.18,3.5),wall)
for y in [-5,-3,-1,1,3,5]:
    part('Window jamb',(-4.16,y,2.18),(.19,.13,2.6),green)
for y in [-4,-2,0,2,4]:
    pane=part('Plate glass',(-4.2,y,2.2),(.008,1.87,2.6),glass)
    pane.visible_shadow=False
    part('Transom',(-4.1,y,2.94),(.10,1.91,.058),green)
    for h in range(6):
        o=part('Timber blind',(-4.03,y,3.38-h*.081),(.10,1.92,.012),walnut); o.rotation_euler.y=-.40
for x in [-4.10,4.06]:
    part('Dado',(x,0,.45),(.13,10,.88),green)
    for y in range(-5,6): part('Panel stile',(x+(.08 if x<0 else -.08),y,.43),(.05,.075,.74),green)
for i in range(27):
    for j in range(5): part('Glazed backsplash',(-3.94+i*.30,4.89,.97+j*.13),(.295,.028,.126),tile)
sign('A T E L Y E',0,4.87,2.27,.52,ink)
sign('K O F E     /     D O M İ N O',0,4.86,2.04,.112,ink)
part('Bar carcass',(0,3.15,.52),(5.9,.91,1.04),green)
for i in range(111): part('Reeded walnut',(-2.87+i*.052,2.686,.53),(.035,.036,.90),walnut)
part('Bullnose stone counter',(0,3.13,1.065),(6.03,1.04,.089),stone)
foliage=[mat('Olive leaf '+str(k),c,.53) for k,c in enumerate([(.11,.17,.064),(.19,.24,.13),(.24,.27,.16)])]
def sprig(x,y,z,factor):
    turned('Stoneware bud vase',(x,y,z),[(.001,0),(.10*factor,0),(.12*factor,.11*factor),(.094*factor,.19*factor),(.048*factor,.24*factor),(.048*factor,.28*factor),(.038*factor,.28*factor)],green)
    for j in range(9):
        a=j*2.4+r.uniform(-.19,.19)
        start=Vector((x,y,z+.23*factor))
        d=Vector((math.cos(a)*r.uniform(.17,.35),math.sin(a)*.24,r.uniform(.35,.68)))*factor
        rod('Olive twig',start,start+d,.006*factor,walnut)
        for i in range(3,13):
            p=start+d*(i/13); angle=a+(-1)**i*1.02
            v=Vector((math.cos(angle),math.sin(angle),r.uniform(.13,.9)))*.088*factor
            w=Vector((-math.sin(angle),math.cos(angle),.18))*.013*factor
            mid=p+v*.48
            me=bpy.data.meshes.new('Lanceolate leaf')
            me.from_pydata([p,mid+w,mid+Vector((0,0,.007*factor)),mid-w,p+v],[],[(0,2,1),(0,3,2),(1,2,4),(2,3,4)])
            me.materials.append(r.choice(foliage));o=bpy.data.objects.new('Olive leaf',me);bpy.context.collection.objects.link(o)
sprig(-2.54,3.22,1.11,1.23)
for mx,title,items in [(-2.28,'QƏHVƏ',['Espresso     3','Cappuccino     5','Filtr     4']),(2.26,'ÇAY',['Qara çay     3','Nanə     4','Kəklikotu     4'])]:
    part('Walnut menu frame',(mx,4.83,2.32),(.77,.06,.92),walnut)
    part('Printed menu stock',(mx,4.795,2.32),(.71,.01,.86),paper)
    sign(title,mx,4.785,2.53,.084,ink)
    for i,txt in enumerate(items): sign(txt,mx,4.785,2.34-i*.095,.057,ink)
rod('Bar foot rail',(-2.85,2.40,.18),(2.85,2.40,.18),.042,brass)
for x in [-2.55,0,2.55]: rod('Foot rail bracket',(x,2.40,.18),(x,2.70,.18),.029,brass)
def cup(x,y,z):
    turned('Porcelain saucer',(x,y,z),[(.005,.007),(.055,.006),(.081,.016),(.084,.021),(.079,.023),(.045,.012),(.001,.012)],ivory)
    turned('Rolled porcelain rim',(x,y,z+.013),[(.001,0),(.027,0),(.033,.008),(.042,.043),(.045,.071),(.043,.074),(.040,.071),(.037,.045),(.022,.01)],ivory)
    part('Fresh espresso',(x,y,z+.073),(.08,.08,.002),coffee,'round')
    bpy.ops.mesh.primitive_torus_add(location=(x+.045,y,z+.055),rotation=(pi/2,0,0),major_radius=.017,minor_radius=.004,major_segments=32,minor_segments=8)
    bpy.context.object.data.materials.append(ivory)
part('Espresso machine body',(-1.55,3.22,1.44),(.89,.43,.42),black)
part('Brushed front panel',(-1.55,2.995,1.48),(.84,.035,.20),brass)
part('Drip tray',(-1.55,2.946,1.197),(.86,.30,.035),black)
for x in [-1.81,-1.52,-1.29]:
    part('Group head',(x,2.945,1.366),(.12,.12,.079),brass,'round')
    rod('Portafilter',(x,2.94,1.36),(x+.085,2.78,1.35),.026,black)
    cup(x,3.20,1.654)
for i in range(4):
    for j in range(3): cup(.38+i*.21,3.26+j*.18,1.11)
for x in [1.71,2.12,2.53]:
    turned('Bean canister',(x,3.32,1.11),[(.001,0),(.11,0),(.115,.02),(.115,.26),(.105,.27),(.105,.29),(.001,.29)],walnut)
    part('Tin lid',(x,3.32,1.41),(.236,.236,.021),brass,'round')
bpy.ops.import_scene.fbx(filepath=str(next((assets/'modern_arm_chair_01').glob('*.fbx'))))
chair=next(o for o in bpy.context.selected_objects if o.type=='MESH')
for m in chair.data.materials: scanned(m,'modern_arm_chair_01',m.name)
# Preserve FBX axis conversion when turning chairs toward each table.
from mathutils import Matrix
chair_matrix=chair.matrix_world.copy()
pts=[chair_matrix@Vector(p) for p in chair.bound_box]
offset=Vector(((min(v.x for v in pts)+max(v.x for v in pts))/2,(min(v.y for v in pts)+max(v.y for v in pts))/2,min(v.z for v in pts)))
back=sum((chair_matrix@v.co).y for v in chair.data.vertices if (chair_matrix@v.co).z>offset.z+.81)/max(1,sum((chair_matrix@v.co).z>offset.z+.81 for v in chair.data.vertices))
for x,y in [(-2.56,-2.25),(-2.54,.55),(.28,-.30),(2.92,.70),(2.51,-2.55)]:
    for side in [-1,1]:
        o=chair.copy(); bpy.context.collection.objects.link(o)
        yaw=(-pi/2 if back>offset.y else pi/2)*side+r.uniform(-.09,.09)
        o.matrix_world=Matrix.Translation((x+side*.89,y,0))@Matrix.Rotation(yaw,4,'Z')@Matrix.Translation(-offset)@chair_matrix
    turned('Cast bistro pedestal',(x,y,0),[(.01,.01),(.32,.018),(.32,.034),(.25,.062),(.10,.09),(.065,.14),(.057,.60),(.11,.68),(.22,.70)],black)
    part('Table edge',(x,y,.729),(1.14,1.14,.059),walnut,'round')
    part('Brass edge band',(x,y,.720),(1.144,1.144,.008),brass,'round')
    cup(x+.28,y+.20,.76); cup(x-.31,y-.13,.76)
    sprig(x+.035,y+.38,.76,.38)
    for i in range(4):
        xx=x-.15+i*.076
        part('Domino',(xx,y,.771),(.067,.133,.022),ivory)
        part('Divider',(xx,y,.783),(.059,.003,.001),black)
        for dx,dy in [(0,-.031),(-.017,.019),(.017,.049)][:2+(i%2)]:
            part('Pip',(xx+dx,y+dy,.783),(.009,.009,.002),black,'round')
for x in [-2.15,2.15]:
    rod('Pendant cable',(x,2.99,2.62),(x,2.99,3.52),.009,black)
    turned('Enamel shade',(x,2.99,2.4),[(.30,0),(.305,.012),(.235,.079),(.145,.134),(.071,.18),(.058,.235),(.04,.24)],green)
    part('Diffuser',(x,2.99,2.403),(.57,.57,.01),ivory,'round')
for i in [-1,0,1]:
    x=-12; y=i*4.3
    part('Street elevation',(x,y,2.6),(1,4.25,5.2),wall)
    for a in [-1,1]:
        for z in [1.3,3.8]: part('Street sash',(x+.508,y+a,z),(.05,.84,1.30),green)
def aim(o,pt): o.rotation_euler=(Vector(pt)-o.location).to_track_quat('-Z','Y').to_euler()
def area(pos,target,power,col,size):
    bpy.ops.object.light_add(type='AREA',location=pos); o=bpy.context.object; aim(o,target)
    o.data.energy=power;o.data.color=col;o.data.size=size
area((-3.95,-2,2.63),(0,.6,.6),570,(.94,.95,1),4)
area((1,-4.2,3.15),(0,1,1),170,(1,.85,.68),4)
for x in [-2.15,2.15]: area((x,2.99,2.39),(x,3,1),32,(1,.72,.41),.45)
bpy.ops.object.light_add(type='SUN',location=(-7,-3,5)); sun=bpy.context.object; aim(sun,(0,1,.2))
sun.data.energy=3.1; sun.data.angle=.035;sun.data.color=(1,.83,.62)
s=bpy.context.scene;s.world=bpy.data.worlds.new('Winter daylight');s.world.use_nodes=True
s.world.node_tree.nodes['Background'].inputs[0].default_value=(.70,.83,1,1)
bpy.ops.object.camera_add(location=(-.95,-4.76,1.51));cam=bpy.context.object;aim(cam,(-.28,1.55,1.34));cam.data.lens=24
cam.data.dof.use_dof=True;cam.data.dof.focus_distance=5.1;cam.data.dof.aperture_fstop=6.3;s.camera=cam
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D': a.spaces.active.region_3d.view_perspective='CAMERA'
bpy.data.objects.remove(chair,do_unlink=True)
for im in list(bpy.data.images):
    if im.users==0: bpy.data.images.remove(im)
bpy.ops.file.pack_all()
s.render.engine='CYCLES';s.cycles.samples=28;s.cycles.use_denoising=True
s.render.resolution_x=1280;s.render.resolution_y=800;s.render.resolution_percentage=100
s.render.filepath='//Atelye.png';bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Atelye.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'Atelye.glb'),export_format='GLB')
bpy.ops.render.render(write_still=True)
