"""Bake a 1K skin atlas on the existing seated derivative; preserve its rig and pose."""
import bpy, bmesh, json
from pathlib import Path
root=Path.cwd()
source=root/'ArtSource/Blender/Exports/Characters/Stage5/SK_V2_CartoonGameMan_Seated.fbx'
textures=root/'ArtSource/Fab/Characters/CartoonGameMan/free_cartoon_game_man_character_rigged/textures'
output=root/'ArtSource/Blender/Exports/Characters/Final'
output.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
bpy.ops.import_scene.fbx(filepath=str(source),use_anim=False)
body=bpy.data.objects['CC_Base_Body']
# The source's eyelashes are alpha cards. Opaque hair substitution rendered
# solid bands around the eyes. Remove only those cards from this derivative;
# eye mesh, face, skeleton and the original source asset remain intact.
bm=bmesh.new();bm.from_mesh(body.data)
cards=[face for face in bm.faces if face.material_index==1]
removed_lash_faces=len(cards)
bmesh.ops.delete(bm,geom=cards,context='FACES');bm.to_mesh(body.data);bm.free()
original_materials=list(body.data.materials)
original_indices=[p.material_index for p in body.data.polygons]
source_uv=body.data.uv_layers[0].name
atlas_uv=body.data.uv_layers.new(name='SkinAtlas')
body.data.uv_layers.active=atlas_uv
bpy.ops.object.select_all(action='DESELECT'); body.select_set(True); bpy.context.view_layer.objects.active=body
# Give the face two thirds of the atlas width instead of many tiny islands.
# Head and arm source UVs overlap, so put their original charts in disjoint
# atlas regions. This keeps the visible head detail crisp within a 1K budget.
for poly in body.data.polygons:
    height=sum(body.data.vertices[i].co.y for i in poly.vertices)/len(poly.vertices)
    scale=.66 if height>142 else .30
    origin=0.01 if height>142 else .69
    for loop in poly.loop_indices:
        atlas_uv.data[loop].uv=body.data.uv_layers[0].data[loop].uv*scale
        atlas_uv.data[loop].uv.x+=origin;atlas_uv.data[loop].uv.y+=origin
atlas=bpy.data.images.new('T_V2_OpponentSkinAtlas',width=1024,height=1024,alpha=False)
atlas.generated_color=(.46,.27,.19,1)
atlas.filepath_raw=str(output/'T_V2_OpponentSkinAtlas.png'); atlas.file_format='PNG'
def bake_material(name, filename=None, rgb=(.02,.014,.009,1)):
    mat=bpy.data.materials.new(name); mat.use_nodes=True
    nodes=mat.node_tree.nodes; links=mat.node_tree.links; bsdf=nodes.get('Principled BSDF')
    if filename:
        sample=nodes.new('ShaderNodeTexImage'); sample.image=bpy.data.images.load(str(textures/filename))
        uv=nodes.new('ShaderNodeUVMap');uv.uv_map=source_uv
        links.new(uv.outputs['UV'],sample.inputs['Vector']);links.new(sample.outputs['Color'],bsdf.inputs['Base Color'])
    else: bsdf.inputs['Base Color'].default_value=rgb
    target=nodes.new('ShaderNodeTexImage'); target.image=atlas; nodes.active=target
    return mat
head=bake_material('BakeHead','Std_Skin_Head_Diffuse.jpeg')
arm=bake_material('BakeArm','Std_Skin_Arm_Diffuse.jpeg')
hair=bake_material('BakeLashes')
body.data.materials.clear()
for mat in (head,arm,hair): body.data.materials.append(mat)
for poly,old in zip(body.data.polygons,original_indices):
    height=sum(body.data.vertices[i].co.y for i in poly.vertices)/len(poly.vertices)
    poly.material_index=2 if old==1 else 0 if height>142 else 1
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=1
scene.render.threads_mode='FIXED';scene.render.threads=4
bpy.ops.object.bake(type='DIFFUSE',pass_filter={'COLOR'},margin=8,uv_layer='SkinAtlas')
atlas.save()
body.data.materials.clear()
for mat in original_materials:body.data.materials.append(mat)
for poly,old in zip(body.data.polygons,original_indices):poly.material_index=old
body.data.uv_layers.active=body.data.uv_layers[0]
armature=next(obj for obj in scene.objects if obj.type=='ARMATURE')
bpy.ops.object.select_all(action='DESELECT'); armature.select_set(True)
for obj in scene.objects:
    if obj.type=='MESH':obj.select_set(True)
bpy.context.view_layer.objects.active=armature
bpy.ops.export_scene.fbx(filepath=str(output/'SK_V2_Seated_Detailed.fbx'),use_selection=True,object_types={'ARMATURE','MESH'},
    global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',
    use_space_transform=True,bake_space_transform=False,add_leaf_bones=False,use_armature_deform_only=True,
    mesh_smooth_type='FACE',use_mesh_modifiers=True,use_triangles=True,bake_anim=False,embed_textures=False)
report={'source':str(source.relative_to(root)),'mesh':'SK_V2_Seated_Detailed','bones':len(armature.data.bones),
    'skin_atlas':[1024,1024],'skin_uv_channel':1,'removed_opaque_lash_faces':removed_lash_faces,
    'triangles':sum(sum(len(p.vertices)-2 for p in obj.data.polygons) for obj in scene.objects if obj.type=='MESH')}
(output/'detail_manifest.json').write_text(json.dumps(report,indent=2))
print('FINAL_CHARACTER_DETAIL_PASS',json.dumps(report))
