"""Closed sleeve ends and a smooth thin-wall armudu derivative for the heavy pass.

Read-only inputs: the final reference-polish working meshes. New authoring and
exports are isolated in HeavyVisualPass. No skeleton, animation or gameplay edits.
"""
import bpy, bmesh, json, math, sys
from pathlib import Path
from mathutils import Vector

sys.dont_write_bytecode = True
ROOT = Path.cwd()
OUT = ROOT / 'ArtSource/Blender/Exports/HeavyVisualPass'
WORK = ROOT / 'ArtSource/Blender/Working/HeavyVisualPass'
EVIDENCE = ROOT / 'Saved/Validation/HeavyVisualPass'
for folder in (OUT, WORK, EVIDENCE):
    folder.mkdir(parents=True, exist_ok=True)
bpy.context.preferences.filepaths.save_version = 0
report = {'source': 'ReferencePolish derivatives; original libraries untouched',
          'new_bones': 0, 'two_sided_fallback': False, 'parts': []}


def audit(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    row = {'object': obj.name, 'vertices': len(bm.verts), 'faces': len(bm.faces),
           'boundary_edges': sum(e.is_boundary for e in bm.edges),
           'non_manifold_edges': sum(not e.is_manifold for e in bm.edges),
           'zero_area_faces': sum(f.calc_area() < 1e-10 for f in bm.faces),
           'signed_volume_object_units_cubed': bm.calc_volume(signed=True)}
    bm.free()
    return row


def export_fbx(obj, path, arm=None):
    bpy.ops.object.select_all(action='DESELECT')
    if arm:
        arm.select_set(True)
        for item in bpy.context.scene.objects:
            if item.type == 'MESH':
                item.select_set(True)
        bpy.context.view_layer.objects.active = arm
    else:
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True,
        object_types={'ARMATURE', 'MESH'} if arm else {'MESH'}, global_scale=1,
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS',
        axis_forward='-Y', axis_up='Z', use_space_transform=True,
        bake_space_transform=False, add_leaf_bones=False,
        use_armature_deform_only=True, mesh_smooth_type='FACE',
        use_mesh_modifiers=True, use_triangles=True, bake_anim=False,
        embed_textures=False)


# Audit the actual active hero chair, which has a backrest and no armrests.
bpy.ops.wm.open_mainfile(filepath=str(ROOT / 'ArtSource/Blender/Working/Furniture/SM_V2_CafeChair_A.blend'))
report['chair'] = [audit(obj) for obj in bpy.context.scene.objects if obj.type == 'MESH']
if any(row['boundary_edges'] or row['non_manifold_edges'] for row in report['chair']):
    raise RuntimeError('Hero chair topology requires a separate repair')
report['armrest_root_cause'] = ('The active hero chair is closed and has no armrests. '
    'The exposed edges in the local shuffle are upper-sleeve/body cuts created '
    'by arm-weight filtering without a closure step.')

bpy.ops.wm.open_mainfile(filepath=str(ROOT / 'ArtSource/Blender/Working/Characters/ReferencePolish/SK_Ref_ShuffleArms.blend'))
bpy.context.preferences.filepaths.save_version = 0
arm = next(obj for obj in bpy.context.scene.objects if obj.type == 'ARMATURE')
arm.animation_data_clear()
rest = {bone.name: [list(row) for row in bone.matrix_local] for bone in arm.data.bones}
for obj in bpy.context.scene.objects:
    if obj.type != 'MESH':
        continue
    before = audit(obj)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.verts.ensure_lookup_table()
    color = bm.loops.layers.float_color.get('IdentityColor')
    uv = bm.loops.layers.uv.active
    vertex_colors = {}
    vertex_uvs = {}
    for vert in bm.verts:
        loops = list(vert.link_loops)
        if color:
            vertex_colors[vert] = sum((loop[color] for loop in loops), Vector((0, 0, 0, 0))) / len(loops)
        if uv:
            vertex_uvs[vert] = loops[0][uv].uv.copy()
    edges = [edge for edge in bm.edges if edge.is_boundary]
    caps = []
    # Several shoulder rings are non-planar. Explicit center fans avoid planar
    # n-gon tessellation connecting adjacent cuts and producing an internal edge.
    new_vertices = 0
    deform = bm.verts.layers.deform.active
    remaining = {edge for edge in bm.edges if edge.is_boundary}
    while remaining:
        first = remaining.pop()
        ordered = [first.verts[0], first.verts[1]]
        last = first
        while ordered[-1] != ordered[0]:
            candidates = [edge for edge in ordered[-1].link_edges if edge in remaining]
            if len(candidates) != 1:
                raise RuntimeError('Branched arm cut boundary on '+obj.name)
            last = candidates[0]
            remaining.remove(last)
            ordered.append(last.other_vert(ordered[-1]))
        ordered.pop()
        center = bm.verts.new(sum((vert.co for vert in ordered), Vector()) / len(ordered))
        new_vertices += 1
        if deform:
            groups = {group for vert in ordered for group in vert[deform].keys()}
            for group in groups:
                center[deform][group] = sum(vert[deform].get(group, 0) for vert in ordered) / len(ordered)
        if color:
            vertex_colors[center] = sum((vertex_colors[vert] for vert in ordered), Vector((0, 0, 0, 0))) / len(ordered)
        if uv:
            vertex_uvs[center] = sum((vertex_uvs[vert] for vert in ordered), Vector((0, 0))) / len(ordered)
        for index, vert in enumerate(ordered):
            nxt = ordered[(index+1) % len(ordered)]
            edge = next(edge for edge in vert.link_edges if nxt in edge.verts)
            adjacent = edge.link_faces[0]
            face = bm.faces.new((vert, nxt, center))
            face.material_index = adjacent.material_index
            caps.append(face)
    for face in caps:
        # Newly created cap faces keep the material and boundary vertex weights;
        # use the same cloth/skin colours instead of uninitialized black loops.
        adjacent = next((linked for edge in face.edges for linked in edge.link_faces if linked not in caps), None)
        if adjacent:
            face.material_index = adjacent.material_index
        face.smooth = False
        for loop in face.loops:
            if color:
                loop[color] = vertex_colors[loop.vert]
            if uv:
                loop[uv].uv = vertex_uvs[loop.vert]
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    cap_count = new_vertices
    # Bake explicit triangles now so Unreal cannot choose a different n-gon fan.
    bmesh.ops.triangulate(bm, faces=caps, quad_method='BEAUTY', ngon_method='BEAUTY')
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    after = audit(obj)
    if after['boundary_edges'] or after['non_manifold_edges']:
        raise RuntimeError('Unclosed owner-arm part: ' + json.dumps(after))
    report['parts'].append({'before': before, 'after': after, 'cap_regions': cap_count,
                            'new_vertices': new_vertices, 'weight_transfer': 'boundary vertices unchanged; cap center averages their bone weights'})
if rest != {bone.name: [list(row) for row in bone.matrix_local] for bone in arm.data.bones}:
    raise RuntimeError('Skeleton rest pose changed')
report['owner_bones'] = len(rest)
export_fbx(None, OUT / 'SK_Ref_ShuffleArms.fbx', arm)
bpy.ops.wm.save_as_mainfile(filepath=str(WORK / 'SK_Ref_ShuffleArms.blend'))

# Continuous armudu contour, physically closed glass wall and small meniscus.
# Glass carries one translucent material. Vertex alpha marks thick lip/base;
# tea alpha marks the polished horizontal surface for restrained wet roughness.
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = 1


def material(name, rgb):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    return mat


brass = material('M_Ref_Brass', (.24, .16, .065))
glass = material('M_Ref_Glass', (.94, .97, 1.0))
tea = material('M_Ref_Tea', (.08, .018, .002))


def smooth_profile(points, subdivisions=4):
    # Cubic Hermite profile with bounded radius. z stays monotone between knots.
    result = []
    slopes = []
    for index in range(len(points)):
        a, b = points[max(0, index-1)], points[min(len(points)-1, index+1)]
        slopes.append((b[0]-a[0]) / (b[1]-a[1]))
    for index, (a, b) in enumerate(zip(points, points[1:])):
        dz = b[1]-a[1]
        for step in range(subdivisions):
            t = step / subdivisions
            r = ((2*t**3-3*t*t+1)*a[0] + (t**3-2*t*t+t)*dz*slopes[index]
                 + (-2*t**3+3*t*t)*b[0] + (t**3-t*t)*dz*slopes[index+1])
            r = max(min(a[0], b[0])-.00015, min(max(a[0], b[0])+.00015, r))
            result.append((r, a[1]+dz*t))
    result.append(points[-1])
    return result


def lathe(name, profile, mat, kind):
    verts, faces, rings = [], [], []
    count = 32
    for radius, height in profile:
        if radius <= 1e-9:
            rings.append([len(verts)])
            verts.append((0, 0, height))
        else:
            ring = []
            for index in range(count):
                angle = index*math.tau/count
                ring.append(len(verts))
                verts.append((radius*math.cos(angle), radius*math.sin(angle), height))
            rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for index in range(count):
            nxt = (index+1) % count
            if len(a) == 1:
                faces.append((a[0], b[nxt], b[index]))
            elif len(b) == 1:
                faces.append((a[index], a[nxt], b[0]))
            else:
                faces.append((a[index], a[nxt], b[nxt], b[index]))
    data = bpy.data.meshes.new(name)
    data.from_pydata(verts, [], faces)
    data.materials.append(mat)
    data.update()
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    bm = bmesh.new()
    bm.from_mesh(data)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(data)
    bm.free()
    data.update()
    vc = data.color_attributes.new(name='IdentityColor', type='FLOAT_COLOR', domain='CORNER')
    for polygon in data.polygons:
        # Top liquid faces use a flatter normal, curved walls remain smooth.
        polygon.use_smooth = not (kind == 'tea' and polygon.center.z > .0540)
        for loop_index in polygon.loop_indices:
            height = data.vertices[data.loops[loop_index].vertex_index].co.z
            if kind == 'glass':
                alpha = max(.45 if height < .009 else 0, max(0, min(1, (height-.0692)/.0028))*.70)
                rgba = (1, 1, 1, alpha)
            elif kind == 'tea':
                depth = .30+.70*max(0, min(1, (height-.009)/.045))
                rgba = (depth, depth*.92, depth*.80, 1 if polygon.center.z > .0540 else 0)
            else:
                rgba = (1, 1, 1, 1)
            vc.data[loop_index].color = rgba
    data.color_attributes.active_color = vc
    row = audit(obj)
    if row['boundary_edges'] or row['non_manifold_edges'] or row['zero_area_faces']:
        raise RuntimeError('Invalid lathe: '+json.dumps(row))
    report.setdefault('tea_parts', []).append(row)
    return obj


saucer_profile = [(0, 0), (.019, 0), (.0375, .001), (.0398, .0025),
                  (.040, .0035), (.0398, .0045), (.038, .0052),
                  (.032, .004), (.025, .003), (0, .003)]
outer = smooth_profile([(.013, .0045), (.0215, .012), (.0234, .0225),
                        (.0184, .040), (.0197, .054), (.0250, .0698)], 3)
inner = [(r-.00075, z) for r, z in outer]
glass_profile = [(0, .0045)] + outer + [(.0251, .0704), (.0250, .0712),
                (.0246, .07165), (.02425, .072), (.0239, .07165), (.02375, .0712),
                (.0237, .0704)] + list(reversed(inner)) + [(0, .007)]
liquid_outer = smooth_profile([(.0117, .009), (.0200, .014), (.02205, .0225),
                              (.0170, .040), (.0181, .0520)], 3)
liquid_profile = [(0, .009)] + liquid_outer + [(.01828, .0546), (.0180, .0548),
                  (.0175, .05435), (.0155, .05415), (0, .05415)]
parts = [lathe('Saucer', saucer_profile, brass, 'brass'),
         lathe('GlassShell', glass_profile, glass, 'glass'),
         lathe('AmberTea', liquid_profile, tea, 'tea')]
bpy.ops.object.select_all(action='DESELECT')
for obj in parts:
    obj.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
obj = bpy.context.object
obj.name = 'SM_Ref_ArmuduTea'
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(island_margin=.015)
bpy.ops.object.mode_set(mode='OBJECT')
obj.data.uv_layers.active.name = 'UV0'
obj.data.calc_loop_triangles()
report['tea_combined'] = {**audit(obj), 'triangles': len(obj.data.loop_triangles),
    'dimensions_m': list(obj.dimensions), 'material_slots': [mat.name for mat in obj.data.materials],
    'radial_segments': 32, 'glass_wall_m': .00075, 'liquid_height_m': .0548,
    'refraction': False, 'translucent_slots': 1}
export_fbx(obj, OUT / 'SM_Ref_ArmuduTea.fbx')
bpy.ops.wm.save_as_mainfile(filepath=str(WORK / 'SM_Ref_ArmuduTea.blend'))
for folder in (OUT, EVIDENCE):
    (folder / 'heavy_visual_props_manifest.json').write_text(json.dumps(report, indent=2))
print('HEAVY_VISUAL_PROPS_PASS', json.dumps(report))
