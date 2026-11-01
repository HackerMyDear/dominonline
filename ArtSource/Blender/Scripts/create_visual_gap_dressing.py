"""Original cafe props, measured in metres; no downloaded geometry or textures."""
import bpy, math, json, sys
from pathlib import Path
from mathutils import Vector
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from export_static_mesh import reset_scene, material, box
root=Path(__file__).resolve().parents[3]

def lathe(name,profile,mat,at=(0,0,0),segments=24):
    verts=[(at[0]+r*math.cos(i*2*math.pi/segments),at[1]+r*math.sin(i*2*math.pi/segments),at[2]+z) for r,z in profile for i in range(segments)]
    faces=[(j*segments+i,j*segments+(i+1)%segments,(j+1)*segments+(i+1)%segments,(j+1)*segments+i) for j in range(len(profile)-1) for i in range(segments)]
    mesh=bpy.data.meshes.new(name);mesh.from_pydata(verts,[],faces);mesh.materials.append(mat);mesh.update()
    obj=bpy.data.objects.new(name,mesh);bpy.context.collection.objects.link(obj)
    for p in mesh.polygons:p.use_smooth=True
    return obj

def tube(name,points,radius,mat):
    curve=bpy.data.curves.new(name,'CURVE');curve.dimensions='3D';curve.resolution_u=3
    curve.bevel_depth=radius;curve.bevel_resolution=1
    spline=curve.splines.new('BEZIER');spline.bezier_points.add(len(points)-1)
    for p,co in zip(spline.bezier_points,points):p.co=co;p.handle_left_type='AUTO';p.handle_right_type='AUTO'
    obj=bpy.data.objects.new(name,curve);bpy.context.collection.objects.link(obj);curve.materials.append(mat)
    bpy.context.view_layer.objects.active=obj;obj.select_set(True);bpy.ops.object.convert(target='MESH');obj.select_set(False)
    return obj

def export(name,parts):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts:obj.select_set(True)
    bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();obj=bpy.context.object
    obj.name=name;obj.data.name=name+'_Mesh'
    bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(island_margin=.015);bpy.ops.object.mode_set(mode='OBJECT')
    obj.data.uv_layers.active.name='UV0';obj.data.calc_loop_triangles()
    folder=root/'ArtSource/Blender/Exports/VisualGap';folder.mkdir(parents=True,exist_ok=True)
    work=root/'ArtSource/Blender/Working/VisualGap';work.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(work/(name+'.blend')))
    bpy.ops.export_scene.fbx(filepath=str(folder/(name+'.fbx')),use_selection=True,object_types={'MESH'},global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',use_triangles=True,mesh_smooth_type='FACE',add_leaf_bones=False,bake_anim=False)
    report={'name':name,'triangles':len(obj.data.loop_triangles),'slots':[m.name for m in obj.data.materials],'dimensions_m':list(obj.dimensions),'pivot':'ground/world origin','source':'original procedural geometry'}
    (folder/(name+'.json')).write_text(json.dumps(report,indent=2));print('DRESSING_OK',json.dumps(report))

reset_scene()
wood=material('Gap_Walnut',(.09,.042,.019));metal=material('Gap_Brass',(.24,.15,.055));cream=material('Gap_Ceramic',(.57,.51,.40));ink=material('Gap_Ink',(.018,.055,.045))
parts=[box('Cabinet',(0.48,1.3,.84),(0,0,.42),wood,.008),box('Worktop',(.56,1.40,.045),(0,0,.863),wood,.008)]
for y in (-.33,.33):
    parts.append(box('Door',(.015,.61,.65),(-.251,y,.42),wood,.005))
    parts.append(box('Handle',(.035,.10,.015),(-.268,y-.19,.55),metal,.004))
for y in (-.67,.67):parts.append(box('Upright',(.08,.055,1.46),(.19,y,1.60),wood,.004))
for level,z in enumerate((1.19,1.63,2.07)):
    parts.append(box('Shelf',(.42,1.40,.035),(0,0,z),wood,.005))
    for j,y in enumerate((-.48,-.20,.19,.47)):
        radius=.060 if j%2 else .044;height=.16 if j%2 else .23
        parts.append(lathe('TeaCaddy',[(0,0),(radius,0),(radius,height),(radius*.88,height+.012),(0,height+.012)],ink if (j+level)%2 else cream,(0,y,z+.019)))
        parts.append(lathe('TinBand',[(radius+.0008,.055),(radius+.0008,.069)],metal,(0,y,z+.019)))
export('SM_V2_TeaCabinet',parts)

reset_scene();metal=material('Gap_Brass',(.24,.15,.055));cream=material('Gap_Ceramic',(.57,.51,.40));ink=material('Gap_Ink',(.018,.055,.045))
parts=[lathe('Tray',[(0,0),(.24,0),(.255,.008),(.25,.022),(.23,.014),(0,.014)],metal)]
parts.append(lathe('TeaPot',[(0,0),(.055,0),(.078,.025),(.086,.075),(.070,.12),(.04,.14),(0,.14)],ink,(0,-.07,.015)))
parts.append(lathe('Lid',[(0,0),(.053,0),(.044,.008),(0,.013)],metal,(0,-.07,.155)))
parts.append(lathe('Knob',[(0,0),(.012,0),(.015,.015),(.009,.025),(0,.026)],ink,(0,-.07,.168)))
parts.append(tube('Handle',[(.05,-.125,.045),(.09,-.19,.08),(.085,-.185,.14),(.045,-.115,.145)],.009,metal))
parts.append(tube('Spout',[(-.025,0,.06),(-.045,.065,.09),(-.025,.10,.13)],.011,metal))
for x,y in ((-.10,.095),(.12,.09)):
    parts.append(lathe('Plate',[(0,0),(.055,0),(.06,.005),(.055,.012),(0,.008)],cream,(x,y,.016)))
    parts.append(lathe('Glass',[(0,0),(.017,0),(.025,.02),(.018,.043),(.026,.075),(.024,.079),(.022,.074)],metal,(x,y,.025)))
export('SM_V2_TeaTray',parts)

reset_scene();cream=material('Gap_Ceramic',(.57,.51,.40));metal=material('Gap_Brass',(.24,.15,.055))
parts=[lathe('SugarDish',[(0,0),(.041,0),(.065,.01),(.068,.021),(.064,.03),(.054,.023),(0,.018)],metal)]
for i in range(7):
    angle=i*2.4;r=.031*math.sqrt(i/7)
    cube=box('SugarCube',(.012,.012,.012),(r*math.cos(angle),r*math.sin(angle),.026+(i%2)*.004),cream,.001)
    cube.rotation_euler[2]=i*.45;parts.append(cube)
export('SM_V2_SugarDish',parts)

reset_scene();pot=material('Gap_Ceramic',(.31,.19,.105));green=material('Gap_Leaf',(.045,.10,.055));ink=material('Gap_Ink',(.018,.055,.045))
parts=[lathe('PlantPot',[(0,0),(.11,0),(.13,.21),(.145,.23),(.139,.245),(.12,.23),(0,.225)],pot)]
for branch in range(9):
    angle=branch*2.399;r=.035;height=.60+(branch%4)*.13
    stem=[(r*math.cos(angle),r*math.sin(angle),.23),(.06*math.cos(angle),.06*math.sin(angle),height),(.18*math.cos(angle),.18*math.sin(angle),height+.16)]
    parts.append(tube('Stem',stem,.004,ink))
    for side in (-1,1):
        for step in range(3):
            z=.39+step*.13+(branch%2)*.05
            a=angle+side*.8
            base=Vector((.03*math.cos(angle),.03*math.sin(angle),z));tip=base+Vector((.20*math.cos(a),.20*math.sin(a),.07))
            mid=(base+tip)*.5;offset=Vector((-.034*math.sin(a),.034*math.cos(a),0))
            verts=[base,mid+offset,tip,mid-offset,mid+Vector((0,0,.015))]
            mesh=bpy.data.meshes.new('Leaf');mesh.from_pydata(verts,[],[(0,1,4),(1,2,4),(2,3,4),(3,0,4)]);mesh.materials.append(green)
            leaf=bpy.data.objects.new('Leaf',mesh);bpy.context.collection.objects.link(leaf);parts.append(leaf)
export('SM_V2_CafePlant',parts)

reset_scene();metal=material('Gap_Brass',(.24,.15,.055));cream=material('Gap_Ceramic',(.57,.51,.40));ink=material('Gap_Ink',(.018,.055,.045))
parts=[lathe('Shade',[(.07,.12),(.09,.115),(.16,.07),(.24,0),(.235,-.008),(.225,-.007),(.145,.065),(.065,.108)],ink),lathe('BrassRim',[(.24,-.008),(.245,-.002),(.24,.009),(.233,.009)],metal),lathe('Diffuser',[(0,.013),(.20,.013)],cream),lathe('Stem',[(.006,.12),(.006,.72)],ink,segments=12)]
export('SM_V2_PendantShade',parts)
