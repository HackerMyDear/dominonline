"""Two seated static derivatives for background variety, original source preserved."""
import bpy,json
from pathlib import Path
from mathutils import Vector
root=Path.cwd();out=root/'ArtSource/Blender/Exports/VisualGap';reports=[]
for kind in ('Mature','Young'):
    bpy.ops.wm.open_mainfile(filepath=str(root/'ArtSource/Blender/Working/Characters/VisualGapClosure'/f'SK_V2_Seated_{kind}.blend'))
    # Bake to explicit world coordinates rather than converting while a mesh is
    # parented to the centimetre-scale armature (which would apply scale twice).
    deps=bpy.context.evaluated_depsgraph_get();meshes=[o for o in bpy.context.scene.objects if o.type=='MESH'];parts=[]
    for source in meshes:
        evaluated=source.evaluated_get(deps);data=bpy.data.meshes.new_from_object(evaluated,preserve_all_data_layers=True,depsgraph=deps)
        data.transform(source.matrix_world);o=bpy.data.objects.new(source.name+'_StaticBake',data);bpy.context.collection.objects.link(o);parts.append(o)
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:o.select_set(True)
    bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();obj=bpy.context.object
    # Converted mesh is in metres, source standing hip98 cm at seated floor45 cm.
    for v in obj.data.vertices:v.co.z-=.53
    mod=obj.modifiers.new('BackgroundBudget','DECIMATE');mod.ratio=.38;mod.use_collapse_triangulate=True;bpy.ops.object.modifier_apply(modifier=mod.name)
    # Consolidate duplicate material slots while retaining stable named identities.
    mapping={};slots=[]
    for index,m in enumerate(obj.data.materials):
        if m.name not in mapping:mapping[m.name]=len(slots);slots.append(m)
    indices=[mapping[obj.data.materials[p.material_index].name] for p in obj.data.polygons]
    obj.data.materials.clear()
    for m in slots:obj.data.materials.append(m)
    for p,i in zip(obj.data.polygons,indices):p.material_index=i
    name='SM_V2_Background_'+kind;obj.name=name;obj.data.calc_loop_triangles()
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'MESH'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',use_triangles=True,bake_anim=False,add_leaf_bones=False)
    report={'name':name,'triangles':len(obj.data.loop_triangles),'slots':[m.name for m in slots],'source_derivative':kind,'sole_z_m':min(v.co.z for v in obj.data.vertices),'front_axis':'+Y'}
    (out/(name+'.json')).write_text(json.dumps(report,indent=2));reports.append(report)
print('BACKGROUND_DERIVATIVES',json.dumps(reports))
