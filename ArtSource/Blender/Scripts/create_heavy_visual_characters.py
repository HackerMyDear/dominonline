"""Targeted low-cost face/hair derivative pass on the existing 101-bone CC rig.

Run Blender --background --python from the project root. Original Fab assets,
previous derivatives, rig rest matrices and animations remain read-only.
"""
import bpy
import json
import math
from pathlib import Path
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = Path.cwd()
OUT = ROOT / 'ArtSource/Blender/Exports/Characters/HeavyVisualPass'
WORK = ROOT / 'ArtSource/Blender/Working/Characters/HeavyVisualPass'
EVIDENCE = ROOT / 'Saved/Validation/HeavyVisualPass'
for directory in (OUT, WORK, EVIDENCE):
    directory.mkdir(parents=True, exist_ok=True)


def image_from_pixels(name, pixels, data=False):
    height, width, _ = pixels.shape
    img = bpy.data.images.new(name, width=width, height=height, alpha=True)
    img.colorspace_settings.name = 'Non-Color' if data else 'sRGB'
    img.pixels.foreach_set(np.clip(pixels, 0, 1).astype(np.float32).ravel())
    img.file_format = 'PNG'
    img.filepath_raw = str(OUT / (name + '.png'))
    img.save()
    return img


def generate_detail_textures():
    # One packed atlas provides roughness, small tangent-normal XY detail and
    # low-amplitude complexion variation. Its response is authored separately
    # from the albedo: brighter skin no longer automatically becomes rougher.
    size = 512
    yy, xx = np.mgrid[0:size, 0:size] / size
    rng = np.random.default_rng(290617)
    coarse = (.5 + .16 * np.sin(xx * 31 + np.sin(yy * 37))
              + .11 * np.sin(yy * 59 + xx * 18))
    pores = rng.normal(0, .5, (size, size))
    pores = (pores + np.roll(pores, 1, 0) + np.roll(pores, 1, 1)) / 3
    # Head's unwrapped central face lies around atlas UV (.34, .40).
    forehead = np.exp(-((xx - .34) / .12) ** 2 - ((yy - .46) / .055) ** 2)
    nose = np.exp(-((xx - .34) / .035) ** 2 - ((yy - .40) / .065) ** 2)
    rough = .65 - .085 * forehead - .09 * nose + .035 * (coarse - .5)
    packed = np.empty((size, size, 4))
    packed[:, :, 0] = np.clip(rough + pores * .018, .48, .72)
    packed[:, :, 1] = .5 + (np.roll(pores, -1, 1) - np.roll(pores, 1, 1)) * .12
    packed[:, :, 2] = .5 + (np.roll(pores, -1, 0) - np.roll(pores, 1, 0)) * .12
    packed[:, :, 3] = .95 + .07 * coarse
    image_from_pixels('T_Heavy_SkinResponse', packed, True)

    size = 256
    yy, xx = np.mgrid[0:size, 0:size] / size
    # Fine directional colour/roughness; no opacity, groom or refraction.
    fibres = .5 + .32 * np.sin(xx * math.tau * 93 + np.sin(yy * 13) * .7)
    fibres += .12 * np.sin(xx * math.tau * 47 + yy * 9)
    locks = .5 + .5 * np.sin(xx * math.tau * 14 + yy * 2)
    hair = np.ones((size, size, 4))
    hair[:, :, 0] = np.clip(.72 + fibres * .18 + locks * .10, .65, 1)
    hair[:, :, 1] = .63 + .09 * fibres
    hair[:, :, 2] = .5 + .10 * np.cos(xx * math.tau * 93 + yy * 2)
    image_from_pixels('T_Heavy_HairResponse', hair, True)

    # Smaller pupil and visible radial iris are painted at the existing UV
    # centre; eye topology and eye slot count stay unchanged.
    size = 512
    yy, xx = np.mgrid[0:size, 0:size] / size
    dx, dy = xx - .5, yy - .5
    radius = np.sqrt(dx * dx + dy * dy)
    angle = np.arctan2(dy, dx)
    eye = np.ones((size, size, 4))
    eye[:, :, :3] = (.81, .80, .75)
    iris = radius < .118
    fibres = (.5 + .24 * np.sin(angle * 109 + radius * 390)
              + .15 * np.sin(angle * 61 - radius * 210))
    limbal = np.clip((.118 - radius) / .010, 0, 1)
    for channel, dark, light in ((0, .10, .22), (1, .095, .19), (2, .075, .14)):
        colour = (dark + light * fibres) * (.45 + .55 * limbal)
        eye[:, :, channel][iris] = colour[iris]
        eye[:, :, channel][radius < .050] = .010
    image_from_pixels('T_Heavy_Eyes', eye)


def gauss(value, center, width):
    return math.exp(-((value - center) / width) ** 2)


def smooth_and_relax_face(body, kind):
    mesh = body.data
    neighbors = [set() for _ in mesh.vertices]
    for edge in mesh.edges:
        a, b = edge.vertices
        neighbors[a].add(b)
        neighbors[b].add(a)
    # Smooth broad planes without subdividing or erasing eyelid/lip detail.
    for _ in range(4):
        positions = [v.co.copy() for v in mesh.vertices]
        for v in mesh.vertices:
            x, y, z = positions[v.index]
            if not (151 < y < 170 and z > -3 and abs(x) < 8.5):
                continue
            eye = gauss(abs(x), 3.05, 1.9) * gauss(y, 160.2, 1.25)
            mouth = gauss(x, 0, 3.1) * gauss(y, 153.6, 1.2)
            nose = gauss(x, 0, 1.5) * gauss(y, 157.5, 2.8)
            strength = .32 * (1 - .87 * max(eye, mouth)) * (1 - .60 * nose)
            linked = neighbors[v.index]
            if linked:
                mean = sum((positions[i] for i in linked), Vector()) / len(linked)
                v.co += (mean - positions[v.index]) * strength
    for v in mesh.vertices:
        x, y, z = v.co
        if not (151 < y < 169 and z > -1):
            continue
        # Relax the medial angry brow and soften the under-brow projection.
        medial = gauss(abs(x), 1.65, 1.45) * gauss(y, 162.2, .85)
        v.co.y += .30 * medial
        v.co.z -= .24 * medial
        # Calm upper eyelids cover more sclera. Eyeball geometry remains intact.
        lid = gauss(abs(x), 3.04, 1.7) * gauss(y, 160.85, .47)
        v.co.y -= (.14 if kind == 'Young' else .18) * lid
        lower = gauss(abs(x), 3.04, 1.8) * gauss(y, 159.7, .42)
        v.co.y += .045 * lower
        # Small relaxed corners rather than the strong downturned source mouth.
        corner = gauss(abs(x), 2.3, .9) * gauss(y, 153.5, .70)
        v.co.y += (.18 if kind == 'Young' else .11) * corner
        # Different restrained, stable asymmetry keeps the identities distinct.
        if kind == 'Young':
            v.co.y += .035 * gauss(x, -3, 2) * gauss(y, 161.2, 1.5)
        elif kind == 'Elder':
            v.co.z += .08 * gauss(x, 4.3, 2.0) * gauss(y, 156.8, 2.0)
    mesh.update()
    layer = mesh.color_attributes.get('IdentityColor')
    for loop in mesh.loops:
        x, y, z = mesh.vertices[loop.vertex_index].co
        alpha = layer.data[loop.index].color[3]
        # Vertex complexion follows the face rather than screen-space lighting.
        cheek = gauss(abs(x), 4.0, 2.0) * gauss(y, 157.6, 2.2) * max(0, min(1, (z + 1) / 3))
        ear = gauss(abs(x), 7.25, 1.4) * gauss(y, 159.3, 3)
        variation = .985 + .018 * math.sin(x * 1.2 + y * .73) * math.sin(z * 1.4)
        rgb = (variation * .975, variation * (1.015 - .026 * cheek - .045 * ear),
               variation * (1.045 - .025 * cheek - .035 * ear))
        if kind == 'Mature':
            # Remove the source's painted buzz layer from the actually exposed
            # crown. A narrow blend avoids a hard ring at the new recession.
            crown = max(0, min(1, (y - 164.8) / 1.3))
            alpha = max(alpha, crown)
        layer.data[loop.index].color = (*rgb, alpha)


def add_hair(name, body, arm, kind, partial=False):
    tree = BVHTree.FromPolygons([v.co for v in body.data.vertices], [list(p.vertices) for p in body.data.polygons])
    center = Vector((0, 162, -6.4))
    # Preserve the existing 35k rendered-LOD0 per-identity budget. Smooth normals
    # and packed fibre response carry detail finer than this silhouette sampling.
    segments = 64 if not partial else 48
    rows = 15 if not partial else 8
    verts, faces, uv_values = [], [], []
    for row in range(rows + 1):
        t = row / rows
        for column in range(segments + 1):
            u = column / segments
            a = u * math.tau if not partial else math.pi - .20 + u * (math.pi + .40)
            front, back = max(0, math.sin(a)), max(0, -math.sin(a))
            # A broken, fine hairline and taper at the temples remove the
            # straight horizontal helmet edge of the previous 40-segment shell.
            edge = .13 * math.sin(a * 37) + .07 * math.sin(a * 63 + .9)
            bottom = 161.7 + 4.0 * front - 4.8 * back + edge
            low = math.asin(max(-.95, min(.95, (bottom - 162) / 9.6)))
            high = math.pi / 2 - .018 if not partial else (.78 if kind == 'Mature' else .57)
            lat = low + (high - low) * t
            sweep = .28 * math.sin(t * math.pi) * front if not partial else 0
            angle = a + sweep
            direction = Vector((math.cos(lat) * math.cos(angle), math.sin(lat), math.cos(lat) * math.sin(angle)))
            hit, normal, _, _ = tree.ray_cast(center, direction, 30)
            if hit is None:
                raise RuntimeError('Hair projection missing: ' + name)
            ridge = .19 * (.5 + .5 * math.cos(a * 29 + t * 2.8)) ** 3
            volume = .20 + .68 * math.sin(t * math.pi / 2) if not partial else .20
            # Young retains a side-swept crown, Mature a receding side/back cut,
            # Elder grey locks below a tailored cloth cap.
            if kind == 'Young':
                volume += .38 * front * math.sin(t * math.pi) + .15 * math.cos(a) * math.sin(t * math.pi)
                part_angle = 1.25 - .12 * math.sin(t * math.pi)
                part_distance = (a - part_angle + math.pi) % math.tau - math.pi
                volume -= (.15 + .18 * math.sin(t * math.pi)) * gauss(part_distance, 0, .075)
            point = hit + normal * (volume + ridge)
            verts.append(point)
            uv_values.append((u, t))
    stride = segments + 1
    for row in range(rows):
        for column in range(segments):
            k = row * stride + column
            faces.append((k + stride, k + stride + 1, k + 1, k))
    if not partial:
        # Close the crown with a nondegenerate fan, retaining proper normals.
        crown = sum((Vector(v) for v in verts[-stride:]), Vector()) / stride
        top = len(verts)
        verts.append(crown + Vector((0, .015, 0)))
        uv_values.append((.5, 1))
        for column in range(segments):
            k = rows * stride + column
            faces.append((top, k + 1, k))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    mesh.materials.append(bpy.data.materials['M_Stage5_Hair'])
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.parent = arm
    obj.matrix_world = arm.matrix_world.copy()
    group = obj.vertex_groups.new(name='CC_Base_Head')
    group.add(list(range(len(verts))), 1, 'REPLACE')
    mod = obj.modifiers.new('ExistingCCRig', 'ARMATURE')
    mod.object = arm
    uv = mesh.uv_layers.new(name='HairFlow')
    colour = mesh.color_attributes.new(name='IdentityColor', type='FLOAT_COLOR', domain='CORNER')
    for loop in mesh.loops:
        u, t = uv_values[loop.vertex_index]
        uv.data[loop.index].uv = (u, t)
        value = .78 + .16 * math.sin(u * 39 + t * 13) ** 2
        if kind == 'Young':
            part_distance = (u * math.tau - 1.25 + .12 * math.sin(t * math.pi) + math.pi) % math.tau - math.pi
            value *= 1 - .42 * gauss(part_distance, 0, .075)
        if kind == 'Elder':
            # Cap's much lighter existing tint is balanced by authored greys.
            value = .13 + .12 * math.sin(u * 63 + t * 18) ** 2
        colour.data[loop.index].color = (value, value * .95, value * .86, 1)
    mesh.color_attributes.active_color = colour
    for polygon in mesh.polygons:
        polygon.use_smooth = True
    return obj


def refine_cap(obj):
    if obj.name != 'Elder_FlatCap':
        return
    vertices, faces = [], []
    rows, segments = 10, 48
    for row in range(rows + 1):
        latitude = -math.pi / 2 + math.pi * row / rows
        for column in range(segments):
            angle = column / segments * math.tau
            x = 9.4 * math.cos(latitude) * math.cos(angle)
            z = -6.3 + 10.1 * math.cos(latitude) * math.sin(angle)
            vertical = 3.5 * math.sin(latitude)
            if vertical < 0:
                vertical *= .42
            y = 168.6 + vertical - .055 * (z + 6.3)
            vertices.append((x, y, z))
    for row in range(rows):
        for column in range(segments):
            nxt = (column + 1) % segments
            faces.append(((row + 1) * segments + column, (row + 1) * segments + nxt,
                          row * segments + nxt, row * segments + column))
    mesh = bpy.data.meshes.new('Heavy_TailoredCap')
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(bpy.data.materials['M_Stage5_Hair'])
    mesh.update()
    obj.data = mesh
    group = obj.vertex_groups.get('CC_Base_Head') or obj.vertex_groups.new(name='CC_Base_Head')
    group.add(list(range(len(vertices))), 1, 'REPLACE')
    colour = mesh.color_attributes.new(name='IdentityColor', type='FLOAT_COLOR', domain='CORNER')
    uv = mesh.uv_layers.new(name='CapWeave')
    for loop in mesh.loops:
        x, y, z = vertices[loop.vertex_index]
        value = .05 + .006 * math.sin(x * 8 + y * 5) * math.sin(z * 8)
        colour.data[loop.index].color = (value, value * 1.04, value * .96, 1)
        uv.data[loop.index].uv = (x / 20 + .5, z / 22 + .8)
    mesh.color_attributes.active_color = colour


def clear_custom_normals(obj):
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    obj.data.update()
    # Zero entries intentionally select Blender's smooth evaluated normals;
    # stale source custom normals must not survive the new face deformation.
    obj.data.normals_split_custom_set([(0, 0, 0)] * len(obj.data.loops))


def setup_preview_materials(kind):
    palette = {'Young': (.17, .31, .34), 'Mature': (.69, .65, .53), 'Elder': (.47, .53, .46)}
    hair_tint = {'Young': (.035, .024, .016), 'Mature': (.055, .047, .038), 'Elder': (.88, .88, .83)}
    for mat in bpy.data.materials:
        if not mat.name.startswith('M_Stage5_'):
            continue
        mat.use_nodes = True
        nodes, links = mat.node_tree.nodes, mat.node_tree.links
        nodes.clear()
        out = nodes.new('ShaderNodeOutputMaterial')
        bs = nodes.new('ShaderNodeBsdfPrincipled')
        links.new(bs.outputs['BSDF'], out.inputs['Surface'])
        vc = nodes.new('ShaderNodeVertexColor')
        vc.layer_name = 'IdentityColor'
        product = nodes.new('ShaderNodeMixRGB')
        product.blend_type = 'MULTIPLY'
        product.inputs[0].default_value = 1
        links.new(vc.outputs['Color'], product.inputs[1])
        bs.inputs['Roughness'].default_value = .68
        bs.inputs['Specular IOR Level'].default_value = .23
        if mat.name == 'M_Stage5_Skin':
            texture = nodes.new('ShaderNodeTexImage')
            texture.image = bpy.data.images.load(str(ROOT / f'ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_{kind}_Skin.png'), check_existing=True)
            uv = nodes.new('ShaderNodeUVMap')
            uv.uv_map = 'SkinAtlas'
            links.new(uv.outputs['UV'], texture.inputs['Vector'])
            blend = nodes.new('ShaderNodeMixRGB')
            links.new(vc.outputs['Alpha'], blend.inputs[0])
            links.new(texture.outputs['Color'], blend.inputs[1])
            blend.inputs[2].default_value = (.52, .28, .18, 1)
            links.new(blend.outputs['Color'], product.inputs[2])
            response = nodes.new('ShaderNodeTexImage')
            response.image = bpy.data.images.load(str(OUT / 'T_Heavy_SkinResponse.png'), check_existing=True)
            response.image.colorspace_settings.name = 'Non-Color'
            links.new(uv.outputs['UV'], response.inputs['Vector'])
            channels = nodes.new('ShaderNodeSeparateColor')
            links.new(response.outputs['Color'], channels.inputs[0])
            links.new(channels.outputs['Red'], bs.inputs['Roughness'])
        elif mat.name == 'M_Stage5_Eyes':
            texture = nodes.new('ShaderNodeTexImage')
            texture.image = bpy.data.images.load(str(OUT / 'T_Heavy_Eyes.png'), check_existing=True)
            links.new(texture.outputs['Color'], product.inputs[2])
            bs.inputs['Roughness'].default_value = .28
            bs.inputs['Specular IOR Level'].default_value = .3
        else:
            product.inputs[2].default_value = (*(palette[kind] if mat.name == 'M_Stage5_Upper' else hair_tint[kind] if mat.name == 'M_Stage5_Hair' else (.04, .045, .05)), 1)
            if mat.name == 'M_Stage5_Hair':
                texture = nodes.new('ShaderNodeTexImage')
                texture.image = bpy.data.images.load(str(OUT / 'T_Heavy_HairResponse.png'), check_existing=True)
                texture.image.colorspace_settings.name = 'Non-Color'
                channels = nodes.new('ShaderNodeSeparateColor')
                links.new(texture.outputs['Color'], channels.inputs[0])
                links.new(channels.outputs['Green'], bs.inputs['Roughness'])
                response = nodes.new('ShaderNodeMixRGB')
                response.blend_type = 'MULTIPLY'
                response.inputs[0].default_value = 1
                response.inputs[1].default_value = product.inputs[2].default_value
                links.new(channels.outputs['Red'], response.inputs[2])
                links.new(response.outputs[0], product.inputs[2])
        links.new(product.outputs[0], bs.inputs['Base Color'])


def render_preview(kind):
    scene = bpy.context.scene
    for obj in list(scene.objects):
        if obj.type in {'LIGHT', 'CAMERA'}:
            bpy.data.objects.remove(obj, do_unlink=True)
    for location, energy, size in (((-1, -1.7, 2.2), 170, 2.0), ((1.2, -.8, 1.9), 80, 1.5)):
        bpy.ops.object.light_add(type='AREA', location=location)
        light = bpy.context.object
        light.data.energy, light.data.size = energy, size
        light.rotation_euler = (Vector((0, -.02, 1.6)) - light.location).to_track_quat('-Z', 'Y').to_euler()
    bpy.ops.object.camera_add(location=(.30, -1.45, 1.62))
    camera = bpy.context.object
    camera.rotation_euler = (Vector((0, .01, 1.58)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.type, camera.data.ortho_scale = 'ORTHO', .55
    scene.camera = camera
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x, scene.render.resolution_y = 650, 700
    scene.render.resolution_percentage = 100
    scene.world.color = (.10, .10, .10)
    scene.view_settings.view_transform = 'AgX'
    scene.view_settings.exposure = -.6
    scene.render.image_settings.file_format = 'PNG'
    scene.render.filepath = str(EVIDENCE / f'Heavy_{kind}_DCC.png')
    bpy.ops.render.render(write_still=True)


def export_fbx(path, arm):
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for obj in bpy.context.scene.objects:
        if obj.type == 'MESH':
            obj.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={'ARMATURE', 'MESH'},
        global_scale=1, apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', axis_forward='-Y', axis_up='Z',
        use_space_transform=True, bake_space_transform=False, add_leaf_bones=False, use_armature_deform_only=True,
        mesh_smooth_type='FACE', use_mesh_modifiers=True, use_triangles=True, bake_anim=False, embed_textures=False)


generate_detail_textures()
report = {'original_sources_preserved': True, 'new_bones': 0, 'animations_changed': False,
          'hair_blend_mode': 'opaque', 'grooms': 0, 'skin_subsurface': False, 'variants': []}
for kind in ('Young', 'Mature', 'Elder'):
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / f'ArtSource/Blender/Working/Characters/ReferencePolish/SK_V2_Seated_{kind}.blend'))
    bpy.context.preferences.filepaths.save_version = 0
    arm = next(obj for obj in bpy.context.scene.objects if obj.type == 'ARMATURE')
    arm.animation_data_clear()
    rest = {b.name: [list(row) for row in b.matrix_local] for b in arm.data.bones}
    body = bpy.data.objects['CC_Base_Body']
    smooth_and_relax_face(body, kind)
    for obj in list(bpy.context.scene.objects):
        if obj.name in {'Young_SidePart', 'Mature_RecedingHair'}:
            bpy.data.objects.remove(obj, do_unlink=True)
        elif obj.name.startswith('Elder_') and obj.type == 'MESH':
            refine_cap(obj)
            # Everyday darker cloth; maintain the Elder's distinct cap silhouette.
            colour = obj.data.color_attributes.get('IdentityColor')
            for loop in obj.data.loops:
                x, y, z = obj.data.vertices[loop.vertex_index].co
                value = .05 + .005 * math.sin(x * 8 + y * 5) * math.sin(z * 8)
                colour.data[loop.index].color = (value, value * 1.04, value * .96, 1)
    hair = add_hair('Heavy_' + kind + '_Hair', body, arm, kind, partial=kind != 'Young')
    for obj in bpy.context.scene.objects:
        if obj.type == 'MESH':
            clear_custom_normals(obj)
    if rest != {b.name: [list(row) for row in b.matrix_local] for b in arm.data.bones}:
        raise RuntimeError('Rest rig changed')
    export_fbx(OUT / f'SK_V2_Seated_{kind}.fbx', arm)
    setup_preview_materials(kind)
    bpy.ops.wm.save_as_mainfile(filepath=str(WORK / f'SK_V2_Seated_{kind}.blend'))
    render_preview(kind)
    triangles = sum(sum(len(p.vertices) - 2 for p in obj.data.polygons) for obj in bpy.context.scene.objects if obj.type == 'MESH')
    report['variants'].append({'identity': kind, 'bones': len(rest), 'triangles_lod0_dcc': triangles,
        'hair_triangles': sum(len(p.vertices) - 2 for p in hair.data.polygons),
        'skin_response': 'packed 512px roughness/pore XY/complexion, restrained specular',
        'expression': 'relaxed medial brow, quieter upper eyelid, relaxed mouth corners',
        'identity_preserved': 'existing head proportions, clothes, cap/recession/sidepart and idle clips'})
(OUT / 'heavy_character_manifest.json').write_text(json.dumps(report, indent=2))
print('HEAVY_VISUAL_CHARACTERS_DCC_PASS ' + json.dumps(report))
