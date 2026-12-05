# Blender: turn a character FBX into a coloured preview GLB for the asset gallery.
# Usage: blender -b --factory-startup --python fbx_to_preview_glb.py -- in.fbx out.glb [skin.png] [render.png]
import bpy, sys
a = sys.argv[sys.argv.index('--') + 1:]
src, dst = a[0], a[1]
skin = a[2] if len(a) > 2 and a[2] else None
render = a[3] if len(a) > 3 else None
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=src)
img = bpy.data.images.load(skin) if skin else None
if img:
    # The atlas only paints the head; empty (black) texels mean plain skin, as the Unreal material does.
    import numpy as np
    px = np.empty(len(img.pixels), dtype=np.float32); img.pixels.foreach_get(px); px = px.reshape(-1, 4)
    painted = px[:, :3].sum(1) >= 0.09
    tone = np.median(px[painted][:, :3], axis=0) if painted.any() else np.array([0.80, 0.52, 0.42])
    px[~painted, :3] = tone; px[:, 3] = 1
    baked = bpy.data.images.new('SkinPreview', img.size[0], img.size[1], alpha=False)
    baked.pixels.foreach_set(px.ravel()); baked.pack(); img = baked
FABRIC = {'lower': (0.10, 0.10, 0.12, 1), 'upper': (0.75, 0.72, 0.66, 1), 'hair': (0.12, 0.11, 0.10, 1), 'eye': (0.95, 0.95, 0.95, 1)}
def is_white(o):
    ca = o.data.color_attributes.get('IdentityColor') if o.type == 'MESH' else None
    if not ca: return True
    return all(min(d.color[:3]) > 0.97 for d in list(ca.data)[:: max(1, len(ca.data) // 50)])
done = {}
for o in [o for o in bpy.data.objects if o.type == 'MESH']:
    white = is_white(o)
    for slot in o.material_slots:
        m = slot.material
        if not m: continue
        key = (m.name, white, o.name if 'skin' in m.name.lower() else '')
        if key in done: slot.material = done[key]; continue
        n = m.copy()
        if not n.node_tree: n.use_nodes = True
        nt = n.node_tree; nt.nodes.clear()
        out = nt.nodes.new('ShaderNodeOutputMaterial'); bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
        bsdf.inputs['Roughness'].default_value = 0.75
        nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
        low = m.name.lower()
        if 'skin' in low and img:
            tex = nt.nodes.new('ShaderNodeTexImage'); tex.image = img
            uvn = nt.nodes.new('ShaderNodeUVMap')
            uvn.uv_map = 'SkinAtlas' if 'SkinAtlas' in o.data.uv_layers else o.data.uv_layers[0].name
            nt.links.new(uvn.outputs['UV'], tex.inputs['Vector']); nt.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
        elif not white:
            vc = nt.nodes.new('ShaderNodeVertexColor'); vc.layer_name = 'IdentityColor'
            nt.links.new(vc.outputs['Color'], bsdf.inputs['Base Color'])
        else:
            col = next((v for k, v in FABRIC.items() if k in low), (0.6, 0.55, 0.5, 1))
            bsdf.inputs['Base Color'].default_value = col
        done[key] = n; slot.material = n
bpy.ops.export_scene.gltf(filepath=dst, export_format='GLB', export_animations=False, export_apply=False)
if render:
    import mathutils
    sc = bpy.context.scene; sc.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE'
    sc.render.resolution_x = sc.render.resolution_y = 512
    head = None
    for o in bpy.data.objects:
        if o.type == 'ARMATURE':
            b = o.pose.bones.get('CC_Base_Head')
            if b: head = o.matrix_world @ b.head
    cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
    # look at the head from the front; the character faces -Y in Blender after FBX import
    for fwd in (mathutils.Vector((0, -1, 0)),):
        cam.location = head + fwd * 0.6 + mathutils.Vector((0, 0, 0.02))
        cam.rotation_euler = (head - cam.location).to_track_quat('-Z', 'Y').to_euler()
    light = bpy.data.objects.new('l', bpy.data.lights.new('l', 'SUN')); light.data.energy = 4; sc.collection.objects.link(light)
    light.rotation_euler = cam.rotation_euler
    w = bpy.data.worlds.new('w'); sc.world = w; w.color = (0.3, 0.3, 0.3)
    sc.render.filepath = render; bpy.ops.render.render(write_still=True)
print('PREVIEW_OK', dst)
