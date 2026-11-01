"""Final P0 tea service: closed thin glass, fitted amber volume, wet meniscus.

Run with Blender 5.2.1. Only new FinalP0Closure/Tea derivatives are written.
Meters, Z up, -Y forward, FBX import scale 1. No earlier sources are edited.
"""
import bpy
import bmesh
import json
import math
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / 'ArtSource/Blender/Exports/FinalP0Closure/Tea'
WORK = ROOT / 'ArtSource/Blender/Working/FinalP0Closure/Tea'
EVIDENCE = ROOT / 'Saved/Validation/FinalP0Closure/Tea'
for folder in (OUT, WORK, EVIDENCE):
    folder.mkdir(parents=True, exist_ok=True)
bpy.context.preferences.filepaths.save_version = 0

WALL = .0010
GAP = .00025
BOTTOM = .00955
SURFACE = .0534
CREST = .0540
SLOT_ORDER = ['M_Ref_Brass', 'M_Ref_Tea', 'M_Ref_Glass']
report = {'convention': '1 m, Z up, -Y forward, import scale 1', 'lods': [],
          'blender_version': bpy.app.version_string}


def reset():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    for mesh in list(bpy.data.meshes):
        if mesh.users == 0:
            bpy.data.meshes.remove(mesh)
    for mat in list(bpy.data.materials):
        if mat.users == 0:
            bpy.data.materials.remove(mat)
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 1


def material(name, color, roughness, opacity=1):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, opacity)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Base Color'].default_value = (*color, 1)
    bsdf.inputs['Roughness'].default_value = roughness
    bsdf.inputs['Alpha'].default_value = opacity
    return mat


def smooth_profile(points, subdivisions=2):
    slopes = []
    for i in range(len(points)):
        a, b = points[max(i-1, 0)], points[min(i+1, len(points)-1)]
        slopes.append((b[0]-a[0])/(b[1]-a[1]))
    result = []
    for i, (a, b) in enumerate(zip(points, points[1:])):
        dz = b[1]-a[1]
        for j in range(subdivisions):
            t = j/subdivisions
            radius = ((2*t**3-3*t*t+1)*a[0] + (t**3-2*t*t+t)*dz*slopes[i]
                      + (-2*t**3+3*t*t)*b[0] + (t**3-t*t)*dz*slopes[i+1])
            radius = max(min(a[0], b[0])-.0001,
                         min(max(a[0], b[0])+.0001, radius))
            result.append((radius, a[1]+t*dz))
    result.append(points[-1])
    return result


def radius_at(profile, z):
    for (a, za), (b, zb) in zip(profile, profile[1:]):
        if za-1e-10 <= z <= zb+1e-10:
            return a+(b-a)*min(1, max(0, (z-za)/(zb-za)))
    raise RuntimeError('Profile sample outside cavity: '+str(z))


outer = smooth_profile([(.014, .006), (.0216, .014), (.0234, .024),
                        (.0186, .041), (.0202, .056), (.0250, .070)])
inner = [(r-WALL, z) for r, z in outer if z >= .010]
cavity = [(.0130, .009)] + inner
glass_profile = [(0, .006)] + outer + [(.02515, .07055), (.0250, .0711),
    (.02465, .0714), (.02425, .0714), (.02395, .0711), (.02385, .07055)] + \
    list(reversed(inner)) + [(.0130, .009), (0, .009)]

# Liquid follows the real inner wall instead of a loosely fitted brown insert.
# The small authored air gap avoids coincident translucent surfaces. Its raised
# edge is a real concave meniscus, not a second coplanar highlight disk.
side_z = [BOTTOM, .010] + [z for _, z in inner if .010 < z < .0525] + [.0530]
liquid_side = [(radius_at(cavity, z)-GAP, z) for z in side_z]
crest_radius = radius_at(cavity, CREST)-GAP
liquid_profile = [(0, BOTTOM)] + liquid_side + [
    (crest_radius, CREST), (crest_radius-.00032, CREST-.00010),
    (crest_radius-.00082, SURFACE+.00022),
    (crest_radius-.00170, SURFACE+.000035),
    (crest_radius-.0030, SURFACE), (.0120, SURFACE), (0, SURFACE)]
SURFACE_FIRST_BAND = len(liquid_side)+1
saucer_profile = [(0, 0), (.020, 0), (.0375, .0008), (.0396, .002),
    (.040, .0030), (.0396, .0042), (.0375, .0048), (.033, .0038),
    (.025, .003), (0, .003)]


def audit(obj, require_closed=True):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    result = {'vertices': len(bm.verts), 'faces': len(bm.faces),
              'boundary_edges': sum(e.is_boundary for e in bm.edges),
              'non_manifold_edges': sum(not e.is_manifold for e in bm.edges),
              'zero_area_faces': sum(f.calc_area() < 1e-12 for f in bm.faces),
              'volume_m3': bm.calc_volume(signed=True)}
    bm.free()
    obj.data.calc_loop_triangles()
    result['triangles'] = len(obj.data.loop_triangles)
    if require_closed and (result['boundary_edges'] or result['non_manifold_edges']
                           or result['zero_area_faces'] or result['volume_m3'] <= 0):
        raise RuntimeError('Invalid closed mesh: '+json.dumps(result))
    return result


def profile_normals(profile):
    """Angle-bisected lathe normals, including the true meniscus curvature."""
    tangents = []
    for a, b in zip(profile, profile[1:]):
        tangent = Vector((b[0]-a[0], b[1]-a[1])).normalized()
        tangents.append(tangent)
    normals = []
    for i, (radius, _) in enumerate(profile):
        if i == 0:
            tangent = tangents[0]
        elif i == len(profile)-1:
            tangent = tangents[-1]
        else:
            tangent = (tangents[i-1]+tangents[i]).normalized()
        normal = Vector((tangent.y, -tangent.x)).normalized()
        normals.append(normal)
    return normals


def lathe(name, profile, mat, kind, count):
    vertices, faces, rings, ring_for_vertex, face_bands = [], [], [], [], []
    for ring_index, (radius, z) in enumerate(profile):
        if radius == 0:
            rings.append([len(vertices)])
            vertices.append((0, 0, z))
            ring_for_vertex.append(ring_index)
        else:
            ring = []
            for i in range(count):
                ring.append(len(vertices))
                angle = i*math.tau/count
                vertices.append((radius*math.cos(angle), radius*math.sin(angle), z))
                ring_for_vertex.append(ring_index)
            rings.append(ring)
    for band, (a, b) in enumerate(zip(rings, rings[1:])):
        for i in range(count):
            j = (i+1)%count
            faces.append((a[0], b[j], b[i]) if len(a) == 1 else
                         (a[i], a[j], b[0]) if len(b) == 1 else
                         (a[i], a[j], b[j], b[i]))
            face_bands.append(band)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(mat)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    colors = mesh.color_attributes.new(name='IdentityColor', type='FLOAT_COLOR', domain='CORNER')
    normals = profile_normals(profile)
    corner_normals = []
    mask_ranges = [[], [], [], []]
    for face, band in zip(mesh.polygons, face_bands):
        face.use_smooth = True
        surface = kind == 'tea' and band >= SURFACE_FIRST_BAND
        for loop_index in face.loop_indices:
            vertex_index = mesh.loops[loop_index].vertex_index
            vertex = mesh.vertices[vertex_index].co
            ring_index = ring_for_vertex[vertex_index]
            radius, z = profile[ring_index]
            radial, vertical = normals[ring_index]
            if radius == 0:
                normal = (0, 0, -1 if ring_index == 0 else 1)
            else:
                normal = (radial*vertex.x/radius, radial*vertex.y/radius, vertical)
            # The large center stays level. The old z-threshold accidentally
            # tagged that center as a rough wall; all surface bands now carry A=1.
            if surface and radius <= crest_radius-.0030:
                normal = (0, 0, 1)
            corner_normals.append(normal)
            if kind == 'glass':
                rim = min(1, max(0, (z-.0694)/.0018))
                base = min(1, max(0, (.011-z)/.004))
                color = (1, 1, 1, max(rim, base*.72))
            elif kind == 'tea':
                depth = (.32+.55*(1-(radius/crest_radius)**2)) if surface else \
                    .22+.78*min(1, max(0, (SURFACE-z)/(SURFACE-BOTTOM)))
                meniscus = min(1, max(0, (radius-(crest_radius-.0018))/.0018)) if surface else 0
                color = (depth, meniscus, 0, 1 if surface else 0)
            else:
                color = (1, 1, 1, 1)
            colors.data[loop_index].color = color
            for channel, value in enumerate(color):
                mask_ranges[channel].append(value)
    mesh.color_attributes.active_color = colors
    mesh.normals_split_custom_set(corner_normals)
    mesh.update()
    obj['vertex_color_contract'] = 'Tea R=perceived depth, G=meniscus, A=wet top; Glass A=rim/base thickness'
    obj['mask_ranges'] = json.dumps([[min(v), max(v)] for v in mask_ranges])
    return obj


def export(obj, path):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True,
        object_types={'MESH'}, global_scale=1, apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', axis_forward='-Y', axis_up='Z',
        use_space_transform=True, bake_space_transform=False,
        mesh_smooth_type='FACE', use_mesh_modifiers=True, use_triangles=True,
        add_leaf_bones=False, bake_anim=False, embed_textures=False)


# Audit continuous wall clearance, including the meniscus and the thin bottom.
gaps = []
for z_index in range(601):
    z = BOTTOM+(CREST-BOTTOM)*z_index/600
    liquid_radius = radius_at([(r, h) for r, h in liquid_profile if r > 0][:len(liquid_side)+1], z)
    gaps.append(radius_at(cavity, z)-liquid_radius)
if min(gaps) < .000249:
    raise RuntimeError('Tea clips inner glass: '+str(min(gaps)))

for lod, count in ((0, 40), (1, 24)):
    reset()
    mats = [material(SLOT_ORDER[0], (.24, .16, .065), .25),
            material(SLOT_ORDER[1], (.16, .058, .006), .09, .82),
            material(SLOT_ORDER[2], (.82, .90, .96), .055, .035)]
    # This order is deliberate: opaque saucer, translucent tea, translucent glass.
    # UE 5.8 sorts translucent static sections by SectionIndex within a primitive.
    parts = [lathe('Saucer', saucer_profile, mats[0], 'brass', count),
             lathe('AmberTea', liquid_profile, mats[1], 'tea', count),
             lathe('GlassShell', glass_profile, mats[2], 'glass', count)]
    rows = [{'part': obj.name, 'mask_ranges': json.loads(obj['mask_ranges']), **audit(obj)} for obj in parts]
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = 'SM_Ref_ArmuduTea' + ('_LOD1' if lod else '')
    # Explicit slot order avoids relying on selected-object iteration order.
    original_mats = list(obj.data.materials)
    assignments = [original_mats[p.material_index].name for p in obj.data.polygons]
    obj.data.materials.clear()
    for mat in mats:
        obj.data.materials.append(mat)
    for face, name in zip(obj.data.polygons, assignments):
        face.material_index = next(i for i, mat in enumerate(mats) if mat.name == name)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(island_margin=.015)
    bpy.ops.object.mode_set(mode='OBJECT')
    obj.data.uv_layers.active.name = 'UV0'
    bpy.context.view_layer.update()
    if any(abs(a-b) > .00001 for a, b in zip(obj.dimensions, (.080, .080, .0714))):
        raise RuntimeError('Tea scale/orientation mismatch: '+str(obj.dimensions))
    # Material suffixes from prior data blocks are stripped for FBX slot identity.
    for mat, expected in zip(obj.data.materials, SLOT_ORDER):
        mat.name = expected
    if [mat.name for mat in obj.data.materials] != SLOT_ORDER:
        raise RuntimeError('Tea FBX material names/order changed')
    result = {'lod': lod, 'segments': count, 'parts': rows, **audit(obj),
              'dimensions_m': list(obj.dimensions),
              'material_slots': [mat.name for mat in obj.data.materials]}
    report['lods'].append(result)
    export(obj, OUT/(obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(WORK/(obj.name+'.blend')))

report.update({'wall_thickness_m': WALL, 'base_thickness_m': .003,
    'glass_aperture': 'open mouth; closed inner/outer wall joined at rolled rim',
    'liquid_surface_m': SURFACE, 'liquid_meniscus_crest_m': CREST,
    'meniscus_rise_m': CREST-SURFACE, 'liquid_bottom_clearance_m': BOTTOM-.009,
    'minimum_liquid_glass_gap_m': min(gaps), 'maximum_liquid_glass_gap_m': max(gaps),
    'translucent_sections': 2, 'opaque_sections': 1,
    'triangle_delta_from_final_max': [report['lods'][0]['triangles']-3920,
                                     report['lods'][1]['triangles']-2352],
    'slot_order': SLOT_ORDER,
    'translucency_sort_guard': 'tea section 1 precedes glass section 2; no scene/actor sort overrides',
    'original_sources': 'untouched'})
payload = json.dumps(report, indent=2)+'\n'
(OUT/'manifest.json').write_text(payload, encoding='utf-8')
(EVIDENCE/'dcc_geometry_audit.json').write_text(payload, encoding='utf-8')
print('FINAL_P0_TEA_GENERATE_PASS '+json.dumps(report))
