"""Four-seat domino furniture set. Dimensions in metres."""
from pathlib import Path
import bpy, math
from mathutils import Vector

out=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
def material(name,c,rough=.48,metal=0):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*c,1); m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*c,1)
    p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal
    return m,p
wood,p=material('Oiled walnut',(.31,.15,.073))
for pattern,socket in [('diff','Base Color'),('rough','Roughness')]:
    path=next((out.parent/'ThirdParty/PolyHaven/walnut_veneer').glob('*_'+pattern+'_1k.*'))
    node=wood.node_tree.nodes.new('ShaderNodeTexImage')
    node.image=bpy.data.images.load(str(path))
    if pattern=='rough':node.image.colorspace_settings.name='Non-Color'
    wood.node_tree.links.new(node.outputs[0],p.inputs[socket])
felt,p=material('Forest billiard cloth',(.024,.097,.070),.90)
p.inputs['Sheen Weight'].default_value=.29
leather,p=material('Cognac seat leather',(.255,.094,.046),.44)
def texture_bump(m,scale,distance,strength):
    t=m.node_tree;n=t.nodes.new('ShaderNodeTexNoise');n.inputs['Scale'].default_value=scale
    uv=t.nodes.new('ShaderNodeTexCoord');t.links.new(uv.outputs['Object'],n.inputs[0])
    b=t.nodes.new('ShaderNodeBump');b.inputs['Distance'].default_value=distance;b.inputs['Strength'].default_value=strength
    t.links.new(n.outputs[0],b.inputs['Height']);t.links.new(b.outputs[0],t.nodes.get('Principled BSDF').inputs['Normal'])
texture_bump(felt,1500,.00048,.48);texture_bump(leather,850,.00065,.40)
brass,_=material('Satin brass',(.52,.31,.11),.32,.78)
dark,_=material('Espresso plinth',(.043,.027,.020),.42)
welt,_=material('Saddle piping',(.163,.051,.023),.49)
stage,_=material('Studio limestone',(.24,.219,.187),.8)
parts=[]
def block(name,location,dims,mat,radius=.012,tilt=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=location)
    ob=bpy.context.object;ob.name=name;ob.dimensions=dims
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    mesh=ob.data
    if mat==wood:
        uv=mesh.uv_layers.active.data
        for face in mesh.polygons:
            order=sorted(range(3),key=lambda i:abs(face.normal[i]))[:2]
            order.sort(key=lambda i:-dims[i])
            for idx in face.loop_indices:
                pt=mesh.vertices[mesh.loops[idx].vertex_index].co
                uv[idx].uv=(pt[order[0]]/.85+.5,pt[order[1]]/.55+.5)
    b=ob.modifiers.new('Machined radius','BEVEL');b.width=radius;b.segments=5
    bpy.ops.object.modifier_apply(modifier=b.name)
    for face in mesh.polygons:face.use_smooth=True
    norm=ob.modifiers.new('Face normals','WEIGHTED_NORMAL');bpy.ops.object.modifier_apply(modifier=norm.name)
    ob.rotation_euler.x=tilt;mesh.materials.append(mat);parts.append(ob);return ob
def finish(name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:o.select_set(True)
    bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join()
    obj=bpy.context.object;obj.name=name
    bpy.ops.object.origin_set(type='ORIGIN_GEOMETRY',center='BOUNDS')
    parts.clear();return obj
block('Walnut rail',(0,0,.724),(1.96,.99,.077),wood,.026)
block('Brass reveal',(0,0,.761),(1.865,.895,.005),brass,.002)
block('Replaceable baize',(0,0,.764),(1.854,.884,.007),felt,.003)
for y in [-.405,.405]:block('Apron',(0,y,.670),(1.76,.043,.066),wood)
for x in [-.775,.775]:
    block('Trestle standard',(x,0,.365),(.095,.47,.62),wood,.026)
    block('Stepped foot',(x,0,.054),(.145,.73,.095),wood,.021)
    block('Brass shoe',(x,0,.019),(.15,.737,.021),brass,.008)
block('Longitudinal stretcher',(0,0,.222),(1.51,.065,.096),wood)
table=finish('SM_DominoTable')
benches=[];markers=[]
for side in [-1,1]:
    y=side*.737
    block('Seat frame',(0,y,.404),(1.88,.427,.072),wood,.025)
    block('Leather welt',(0,y,.451),(1.846,.415,.022),welt,.010)
    block('Continuous upholstered seat',(0,y,.474),(1.85,.419,.068),leather,.033)
    for x in [-.76,.76]:
        for dy in [-.145,.145]:
            block('Bench leg',(x,y+dy,.199),(.060,.059,.394),wood,.009)
            block('Ferrule',(x,y+dy,.028),(.061,.060,.053),brass,.007)
        block('Back standard',(x,y+side*.209,.599),(.054,.052,.49),wood,.010,-side*.10)
    for dy in [-.145,.145]:block('Bench apron',(0,y+dy,.361),(1.54,.036,.070),wood)
    for z in [.665,.799]:
        block('Bent-back rail',(0,y+side*(.235+(z-.665)*.10),z),(1.88,.052,.107),wood,.020,-side*.10)
    benches.append(finish('SM_Bench_'+('North' if side==1 else 'South')))
    for idx,x in enumerate([-.46,.46],1):
        ob=bpy.data.objects.new('Seat_'+('North' if side==1 else 'South')+'_'+str(idx),None)
        bpy.context.collection.objects.link(ob);ob.location=(x,y,.508)
        ob.rotation_euler.z=math.pi if side==1 else 0
        ob.empty_display_type='ARROWS';ob.empty_display_size=.065;markers.append(ob)
furniture=[table,*benches,*markers]
bpy.ops.object.select_all(action='DESELECT')
for o in furniture:o.select_set(True)
bpy.context.view_layer.objects.active=table
bpy.ops.file.pack_all()
bpy.ops.export_scene.gltf(filepath=str(out/'PairTable.glb'),export_format='GLB',use_selection=True)
block('Studio floor',(0,0,-.055),(200,200,.1),stage)
def area(loc,power,size,color):
    bpy.ops.object.light_add(type='AREA',location=loc);o=bpy.context.object
    o.rotation_euler=(Vector((0,0,.45))-o.location).to_track_quat('-Z','Y').to_euler()
    o.data.energy=power;o.data.size=size;o.data.color=color
area((-2.3,-1.5,3.3),310,3.1,(1,.87,.75))
area((2.8,1.6,2.4),235,2.4,(1,.94,.83))
area((0,-3,2.1),90,2.4,(.79,.87,1))
s=bpy.context.scene;s.world=bpy.data.worlds.new('Soft studio');s.world.use_nodes=True
s.world.node_tree.nodes['Background'].inputs['Color'].default_value=(.32,.34,.36,1)
bpy.ops.object.camera_add(location=(2.9,-3.6,2.78))
cam=bpy.context.object;s.camera=cam
cam.rotation_euler=(Vector((0,0,.47))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.type='ORTHO';cam.data.ortho_scale=3.27
s.render.engine='CYCLES';s.cycles.samples=32;s.cycles.use_denoising=True
s.render.resolution_x=1200;s.render.resolution_y=880;s.render.resolution_percentage=100
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D':a.spaces.active.region_3d.view_perspective='CAMERA';a.spaces.active.overlay.show_overlays=False
s.render.filepath='//PairTable.png'
bpy.ops.wm.save_as_mainfile(filepath=str(out/'PairTable.blend'))
bpy.ops.render.render(write_still=True)
