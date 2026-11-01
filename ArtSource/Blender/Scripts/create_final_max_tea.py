"""Author a closed, thin-wall armudu service and an authored mobile LOD.

Run in Blender 5.2 from the project root. Existing Fab and earlier Blender
sources stay read-only. Geometry, UVs and vertex thickness/depth masks are the
source of truth; no material is used to disguise an open or single-wall mesh.
"""
import bpy, bmesh, json, math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / 'ArtSource/Blender/Exports/FinalMaxVisual/Tea'
WORK = ROOT / 'ArtSource/Blender/Working/FinalMaxVisual/Tea'
for folder in (OUT, WORK):
    folder.mkdir(parents=True, exist_ok=True)
bpy.context.preferences.filepaths.save_version = 0
report = {'convention': '1 m, Z up, -Y forward, import scale 1', 'lods': []}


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


def material(name, color):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    return mat


def smooth_profile(points, subdivisions=2):
    """Bounded Hermite interpolation preserves the armudu waist and bowl."""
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
            radius = max(min(a[0], b[0])-.0001, min(max(a[0], b[0])+.0001, radius))
            result.append((radius, a[1]+t*dz))
    result.append(points[-1])
    return result


def audit(obj):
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
    if result['boundary_edges'] or result['non_manifold_edges'] or result['zero_area_faces'] or result['volume_m3'] <= 0:
        raise RuntimeError('Invalid closed mesh: ' + json.dumps(result))
    return result


def lathe(name, profile, mat, kind, count):
    vertices, faces, rings = [], [], []
    for radius, z in profile:
        if radius == 0:
            rings.append([len(vertices)])
            vertices.append((0, 0, z))
        else:
            ring = []
            for i in range(count):
                ring.append(len(vertices))
                angle = i*math.tau/count
                vertices.append((radius*math.cos(angle), radius*math.sin(angle), z))
            rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for i in range(count):
            j = (i+1)%count
            faces.append((a[0], b[j], b[i]) if len(a) == 1 else
                         (a[i], a[j], b[0]) if len(b) == 1 else
                         (a[i], a[j], b[j], b[i]))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(mat)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    colors = mesh.color_attributes.new(name='IdentityColor', type='FLOAT_COLOR', domain='CORNER')
    for face in mesh.polygons:
        # Liquid's horizontal face has a level normal; glass keeps smooth walls
        # and a rounded rolled lip, with no cap covering the open aperture.
        face.use_smooth = not (kind == 'tea' and face.center.z > .0535)
        for loop in face.loop_indices:
            z = mesh.vertices[mesh.loops[loop].vertex_index].co.z
            if kind == 'glass':
                rim = min(1, max(0, (z-.0694)/.0018))
                base = min(1, max(0, (.011-z)/.004))
                color = (1, 1, 1, max(rim, base*.75))
            elif kind == 'tea':
                depth = .42+.58*min(1, max(0, (z-.010)/.0435))
                color = (depth, depth, depth, 1 if face.center.z > .0535 else 0)
            else:
                color = (1, 1, 1, 1)
            colors.data[loop].color = color
    mesh.color_attributes.active_color = colors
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


# Outer wall is continuous. The inner wall starts above the thick 3 mm base,
# follows the same waist, and closes through the rounded 1 mm rolled rim.
outer = smooth_profile([(.014, .006), (.0216, .014), (.0234, .024),
                        (.0186, .041), (.0202, .056), (.0250, .070)])
inner = [(radius-.0010, z) for radius, z in outer if z >= .010]
glass_profile = [(0, .006)] + outer + [(.02515, .07055), (.0250, .0711),
    (.02465, .0714), (.02425, .0714), (.02395, .0711), (.02385, .07055)] + list(reversed(inner)) + [(.0130, .009), (0, .009)]
liquid_outer = smooth_profile([(.0125, .010), (.0198, .014), (.0219, .024),
                               (.0171, .041), (.0180, .053)])
liquid_profile = [(0, .010)] + liquid_outer + [(.0180, .0537), (.0177, .0536),
    (.0171, .05345), (.015, .0534), (0, .0534)]
saucer_profile = [(0, 0), (.020, 0), (.0375, .0008), (.0396, .002),
    (.040, .0030), (.0396, .0042), (.0375, .0048), (.033, .0038),
    (.025, .003), (0, .003)]

# Confirm that each liquid wall ring has an actual air gap to the inner glass.
def radius_at(profile, z):
    for (a, za), (b, zb) in zip(profile, profile[1:]):
        if za <= z <= zb:
            return a+(b-a)*(z-za)/(zb-za)
    raise RuntimeError('Profile sample outside wall')

gaps = [radius_at(outer, z)-.0010-radius for radius, z in liquid_outer]
if min(gaps) < .00012:
    raise RuntimeError('Liquid intersects glass wall: ' + str(gaps))

for lod, count in ((0, 40), (1, 24)):
    reset()
    mats = [material('M_Ref_Brass', (.24, .16, .065)),
            material('M_Ref_Glass', (.74, .79, .82)),
            material('M_Ref_Tea', (.052, .023, .005))]
    parts = [lathe('Saucer', saucer_profile, mats[0], 'brass', count),
             lathe('GlassShell', glass_profile, mats[1], 'glass', count),
             lathe('AmberTea', liquid_profile, mats[2], 'tea', count)]
    rows = [{ 'part': obj.name, **audit(obj)} for obj in parts]
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = 'SM_Ref_ArmuduTea' + ('_LOD1' if lod else '')
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(island_margin=.015)
    bpy.ops.object.mode_set(mode='OBJECT')
    obj.data.uv_layers.active.name = 'UV0'
    bpy.context.view_layer.update()
    if any(abs(a-b) > .00001 for a, b in zip(obj.dimensions, (.080, .080, .0714))):
        raise RuntimeError('Tea scale/orientation mismatch: '+str(obj.dimensions))
    result = {'lod': lod, 'segments': count, 'parts': rows, **audit(obj),
              'dimensions_m': list(obj.dimensions),
              'material_slots': [mat.name for mat in obj.data.materials]}
    report['lods'].append(result)
    export(obj, OUT / (obj.name+'.fbx'))
    bpy.ops.wm.save_as_mainfile(filepath=str(WORK / (obj.name+'.blend')))

report.update({'wall_thickness_m': .001, 'base_thickness_m': .003,
    'glass_aperture': 'open mouth; closed inner/outer wall joined at rolled rim',
    'liquid_fill_m': .0537, 'minimum_liquid_glass_gap_m': min(gaps),
    'translucent_sections': 1, 'opaque_sections': 2,
    'original_sources': 'untouched'})
(OUT/'manifest.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
print('FINAL_MAX_TEA_GENERATE_PASS '+json.dumps(report))
