"""Original centimetre-accurate cafe sugar prop. Writes new MASTER10 assets only."""
import bpy, math, json, random, struct
from pathlib import Path
root=Path.cwd(); out=root/'ArtSource/Blender/Exports/Master10'; work=root/'ArtSource/Blender/Working/Master10'
out.mkdir(parents=True,exist_ok=True);work.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system='METRIC';bpy.context.scene.unit_settings.scale_length=1
brass=bpy.data.materials.new('M100_Brass');brass.diffuse_color=(.52,.30,.10,1)
sugar=bpy.data.materials.new('M100_Sugar');sugar.diffuse_color=(.96,.95,.92,1)
profile=[(0,0),(.038,0),(.047,.003),(.057,.008),(.064,.014),(.067,.020),(.067,.024),(.065,.027),(.061,.027),(.057,.024),(.050,.021),(0,.019)]
segments=96
verts=[(r*math.cos(i*math.tau/segments),r*math.sin(i*math.tau/segments),z) for r,z in profile for i in range(segments)]
faces=[(j*segments+i,j*segments+(i+1)%segments,(j+1)*segments+(i+1)%segments,(j+1)*segments+i) for j in range(len(profile)-1) for i in range(segments)]
mesh=bpy.data.meshes.new('SpunBrassDish');mesh.from_pydata(verts,[],faces);mesh.materials.append(brass);mesh.update()
dish=bpy.data.objects.new('SpunBrassDish',mesh);bpy.context.collection.objects.link(dish)
for p in mesh.polygons:p.use_smooth=True
parts=[dish]
for i in range(7):
    angle=i*2.4;r=.031*math.sqrt(i/7)
    bpy.ops.mesh.primitive_cube_add(size=1,location=(r*math.cos(angle),r*math.sin(angle),.027+(i%2)*.003))
    c=bpy.context.object;c.name='BevelledSugar';c.dimensions=(.012,.012,.012);c.rotation_euler[2]=i*.45
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);c.data.materials.append(sugar)
    bevel=c.modifiers.new('Soft crystalline edges','BEVEL');bevel.width=.00065;bevel.segments=3
    bpy.ops.object.modifier_apply(modifier=bevel.name)
    normal=c.modifiers.new('Face weighted normals','WEIGHTED_NORMAL');normal.keep_sharp=True
    bpy.ops.object.modifier_apply(modifier=normal.name);parts.append(c)
bpy.ops.object.select_all(action='DESELECT')
for p in parts:p.select_set(True)
bpy.context.view_layer.objects.active=dish;bpy.ops.object.join();prop=bpy.context.object;prop.name='SM_M100_SugarDish'
bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(island_margin=.015);bpy.ops.object.mode_set(mode='OBJECT')
prop.data.calc_loop_triangles()
bpy.ops.wm.save_as_mainfile(filepath=str(work/'SM_M100_SugarDish.blend'))
bpy.ops.export_scene.fbx(filepath=str(out/'SM_M100_SugarDish.fbx'),use_selection=True,object_types={'MESH'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',use_triangles=True,mesh_smooth_type='FACE',bake_anim=False)
# Small authored grain, deterministic and mipmapped on import; no runtime noise shader cost.
rng=random.Random(100);size=256;pixels=bytearray()
for y in range(size):
    for x in range(size):
        n=rng.choice((220,235,243,248,252,255,255,255));pixels.extend((n,n,n))
header=struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,size,size,24,0x20)
(out/'T_M100_SugarGrain.tga').write_bytes(header+pixels)
(out/'sugar_geometry.json').write_text(json.dumps({'triangles':len(prop.data.loop_triangles),'dish_segments':segments,'cube_bevel_cm':.065,'dimensions_m':list(prop.dimensions),'material_slots':[m.name for m in prop.data.materials]},indent=2))
print('MASTER100_SUGAR_EXPORTED')
