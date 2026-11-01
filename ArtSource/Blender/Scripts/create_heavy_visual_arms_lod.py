"""Author a watertight lower arm LOD; generic Unreal reduction opened a cut."""
import bpy, bmesh, json, sys
from pathlib import Path
sys.dont_write_bytecode=True
root=Path.cwd()
source=root/'ArtSource/Blender/Working/HeavyVisualPass/SK_Ref_ShuffleArms.blend'
bpy.ops.wm.open_mainfile(filepath=str(source))
bpy.context.preferences.filepaths.save_version=0
rows=[]
arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
for obj in bpy.context.scene.objects:
    if obj.type!='MESH':continue
    bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);bpy.context.view_layer.objects.active=obj
    mod=obj.modifiers.new('TopologyPreservingLOD','DECIMATE')
    mod.decimate_type='COLLAPSE';mod.ratio=.52;mod.use_collapse_triangulate=True
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bm=bmesh.new();bm.from_mesh(obj.data)
    row={'object':obj.name,'triangles':sum(len(f.verts)-2 for f in bm.faces),
         'boundary_edges':sum(e.is_boundary for e in bm.edges),
         'non_manifold_edges':sum(not e.is_manifold for e in bm.edges)}
    if row['boundary_edges'] or row['non_manifold_edges']:raise RuntimeError(str(row))
    bm.free();rows.append(row)
bpy.ops.object.select_all(action='DESELECT')
arm.select_set(True)
for obj in bpy.context.scene.objects:
    if obj.type=='MESH':obj.select_set(True)
bpy.context.view_layer.objects.active=arm
out=root/'ArtSource/Blender/Exports/HeavyVisualPass/SK_Ref_ShuffleArms_LOD1.fbx'
bpy.ops.export_scene.fbx(filepath=str(out),use_selection=True,object_types={'ARMATURE','MESH'},
    global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
    axis_forward='-Y',axis_up='Z',use_space_transform=True,bake_space_transform=False,
    add_leaf_bones=False,use_armature_deform_only=True,mesh_smooth_type='FACE',
    use_mesh_modifiers=True,use_triangles=True,bake_anim=False,embed_textures=False)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'ArtSource/Blender/Working/HeavyVisualPass/SK_Ref_ShuffleArms_LOD1.blend'))
(root/'ArtSource/Blender/Exports/HeavyVisualPass/arms_lod1_topology.json').write_text(json.dumps(rows,indent=2))
print('HEAVY_ARMS_AUTHORED_LOD_PASS',json.dumps(rows))
