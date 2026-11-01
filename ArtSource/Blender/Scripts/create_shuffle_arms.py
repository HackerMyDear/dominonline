"""Small owner-only shuffle arm derivative; source libraries remain read-only."""
import bpy,bmesh,json
from pathlib import Path
root=Path.cwd();bpy.ops.wm.open_mainfile(filepath=str(root/'ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_Young.blend'))
bpy.context.preferences.filepaths.save_version=0
arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE');arm.animation_data_clear();rows=[]
for o in list(bpy.context.scene.objects):
 if o.type!='MESH':continue
 groups={g.index for g in o.vertex_groups if 'Toe' not in g.name and any(s in g.name for s in ('Upperarm','Forearm','Hand','Finger','Thumb','Index','Mid','Ring','Pinky'))}
 keep={v.index for v in o.data.vertices if sum(g.weight for g in v.groups if g.group in groups)>.62}
 bm=bmesh.new();bm.from_mesh(o.data);bm.verts.ensure_lookup_table()
 remove=[f for f in bm.faces if not all(v.index in keep for v in f.verts)]
 bmesh.ops.delete(bm,geom=remove,context='FACES');bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS');bm.to_mesh(o.data);bm.free();o.data.update()
 if not o.data.polygons:bpy.data.objects.remove(o,do_unlink=True)
 else:rows.append({'object':o.name,'vertices':len(o.data.vertices),'polygons':len(o.data.polygons)})
# Preserve the compatible skeleton and reused material slot names.
bpy.ops.object.select_all(action='DESELECT');arm.select_set(True)
for o in bpy.context.scene.objects:
 if o.type=='MESH':o.select_set(True)
bpy.context.view_layer.objects.active=arm
out=root/'ArtSource/Blender/Exports/Characters/ReferencePolish/SK_Ref_ShuffleArms.fbx'
bpy.ops.export_scene.fbx(filepath=str(out),use_selection=True,object_types={'ARMATURE','MESH'},global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',use_space_transform=True,add_leaf_bones=False,use_armature_deform_only=True,mesh_smooth_type='FACE',use_mesh_modifiers=True,use_triangles=True,bake_anim=False)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'ArtSource/Blender/Working/Characters/ReferencePolish/SK_Ref_ShuffleArms.blend'))
(out.with_suffix('.json')).write_text(json.dumps({'parts':rows,'bone_count':len(arm.data.bones),'purpose':'Owner-only arms for shuffle; no head, neck or chest geometry'},indent=2));print('OWNER_ARMS_PASS',rows)

