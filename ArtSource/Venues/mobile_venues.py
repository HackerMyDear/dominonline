"""Build phone meshes from the aligned FBXs produced by export_venues.py.
Run Blender in background mode with --python mobile_venues.py. Source FBXs stay reusable.
"""
import json
import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parent
OUTPUT = ROOT / "mobile"
OUTPUT.mkdir(exist_ok=True)

# Linear RGB stops, from below the horizon to directly overhead.
SKIES = {
    "Atelye": [(0.47, .53, .58), (.91, .80, .67), (.64, .79, .91), (.24, .51, .81), (.17, .34, .59)],
    "GolSahili": [(.16, .36, .39), (.86, .86, .73), (.56, .77, .85), (.24, .53, .82), (.12, .33, .65)],
    "NarHeyeti": [(.21, .20, .25), (.72, .43, .37), (.44, .41, .54), (.18, .26, .47), (.065, .12, .28)],
}


def sky_shell(venue, material):
    verts, faces, colors = [], [], []
    sides = 48
    for elevation, color in zip((-89.95, -1, 4, 20, 89.95), SKIES[venue]):
        angle = math.radians(elevation)
        for i in range(sides):
            azimuth = 2 * math.pi * i / sides
            radius = 220 * math.cos(angle)
            verts.append((radius * math.cos(azimuth), radius * math.sin(azimuth), 220 * math.sin(angle)))
            glow = max(0, math.cos(azimuth + .5)) ** 4 * math.exp(-abs(elevation) / 14)
            colors.append((min(1, color[0] + .08 * glow), color[1], color[2] * (1 - .06 * glow), 1))
    for j in range(4):
        for i in range(sides):
            a = j * sides + i
            b = j * sides + (i + 1) % sides
            faces.append((a, a + sides, b + sides, b))
    faces.extend([tuple(range(sides)), tuple(reversed(range(4 * sides, 5 * sides)))])
    mesh = bpy.data.meshes.new("Horizon")
    mesh.from_pydata(verts, [], faces)
    mesh.materials.append(material)
    attr = mesh.color_attributes.new(name="Finish", type='FLOAT_COLOR', domain='CORNER')
    for loop in mesh.loops:
        attr.data[loop.index].color = colors[loop.vertex_index]
    obj = bpy.data.objects.new("Horizon", mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def winter_street(material):
    # Facade coordinates match the original Atelye bar/window alignment in the export.
    verts, faces, colors = [], [], []
    theta = math.radians(83.94)
    def box(x, y, z, dx, dy, dz, color):
        first = len(verts)
        for a, b, c in ((-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),
                        (-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)):
            X, Y = x+a*dx/2, y+b*dy/2-3.15
            verts.append((3.4+X*math.cos(theta)+Y*math.sin(theta),
                          .64-X*math.sin(theta)+Y*math.cos(theta), z+c*dz/2))
        for corners, shade in [((3,2,1,0),.50),((0,1,5,4),.64),((1,2,6,5),.89),
                               ((2,3,7,6),.73),((3,0,4,7),.68),((4,5,6,7),1)]:
            faces.append(tuple(first+i for i in corners))
            colors.append(tuple(v*shade for v in color)+(1,))
    snow, trim, iron = (.83,.89,.92), (.76,.61,.44), (.08,.14,.15)
    box(-8,0,-.13,10,78,.16,(.25,.28,.29))
    box(-10.95,0,-.012,1.35,77,.13,snow)
    for i in range(-8,9):
        y = i*4.3
        roof = 5.35 + (i%3)*.31
        wall = [(.69,.43,.30),(.78,.67,.51),(.49,.62,.59)][i%3]
        box(-12.01,y,roof/2,1.13,4.28,roof,wall)
        box(-11.99,y,roof+.04,1.35,4.30,.13,snow)
        box(-11.39,y,2.58,.18,4.26,.14,trim)
        box(-12.21,y+1.37,roof+.32,.42,.42,.65,wall)
        box(-12.21,y+1.37,roof+.67,.52,.52,.08,snow)
        box(-11.38,y,1.00,.18,.78,2.0,iron)
        box(-11.21,y,2.11,.68,1.18,.12,snow)
        for offset in (-1.05,1.05):
            for level in (1.38,3.84):
                glass = (.72,.48,.23) if (i+int(level)+int(offset))%3 else (.27,.45,.49)
                box(-11.37,y+offset,level,.15,.88,1.22,trim)
                box(-11.28,y+offset,level,.06,.73,1.06,glass)
                box(-11.23,y+offset,level,.05,.044,1.06,iron)
                box(-11.23,y+offset,level+.12,.05,.73,.045,iron)
                box(-11.25,y+offset,level-.62,.30,.99,.09,snow)
        if i%2 == 0:
            box(-9.98,y+1.85,1.27,.075,.075,2.48,iron)
            box(-9.98,y+1.85,2.62,.25,.25,.36,(.94,.73,.39))
            box(-9.98,y+1.85,2.83,.35,.35,.08,iron)
    mesh = bpy.data.meshes.new("Winter street")
    mesh.from_pydata(verts, [], faces)
    mesh.materials.append(material)
    attr = mesh.color_attributes.new(name="Finish", type='FLOAT_COLOR', domain='CORNER')
    for face, color in zip(mesh.polygons, colors):
        for index in face.loop_indices:
            attr.data[index].color = color
    obj = bpy.data.objects.new("Winter street", mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def build(venue):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(ROOT / f"SM_Venue_{venue}.fbx"))
    obj, = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    recipes = json.loads((ROOT / f"materials_{venue}.json").read_text())
    names = [m.name for m in obj.data.materials]
    # Open clear window apertures, preserving all surrounding frames and mullions.
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if names[f.material_index] in ('Clear glazing', 'Window glass')], context='FACES')
    bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=.00001)
    bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(1.2), verts=list(bm.verts), edges=list(bm.edges), delimit={'MATERIAL', 'NORMAL'})
    bm.to_mesh(obj.data)
    bm.free()
    mesh = obj.data
    mesh.calc_loop_triangles()
    mod = obj.modifiers.new("Mobile silhouette", 'DECIMATE')
    mod.ratio = min(1, 53500 / len(mesh.loop_triangles))
    mod.use_collapse_triangulate = True
    bpy.ops.object.modifier_apply(modifier=mod.name)

    finishes = {k: bpy.data.materials.new(k) for k in ("Paint", "Metal", "Glow", "Parquet", "Sky")}
    mesh = obj.data
    tree = BVHTree.FromObject(obj, bpy.context.evaluated_depsgraph_get())
    sun = Vector((.66, .62, .64) if venue == 'Atelye' else (.72,-.40,.66)).normalized()
    assignments = []
    attr = mesh.color_attributes.new(name="Finish", type='FLOAT_COLOR', domain='CORNER')
    uv = mesh.uv_layers.active or mesh.uv_layers.new()
    for face in mesh.polygons:
        name = names[face.material_index]
        recipe = recipes[name]
        key = 'Glow' if recipe['emis'] else 'Metal' if recipe['metal'] > .45 else 'Paint'
        color = recipe['base']
        if name == 'Laid parquet':
            key, color = 'Parquet', (1, 1, 1)
        elif name == 'modern_arm_chair_01_legs':
            color = (.22, .10, .045)
        elif name == 'modern_arm_chair_01_pillow':
            color = (.24, .31, .23)
        # Bake grazing daylight and short-range contact shading into the painted corners.
        n = face.normal
        direct = max(0, n.dot(sun))
        for index in face.loop_indices:
            pos = mesh.vertices[mesh.loops[index].vertex_index].co
            origin = pos.lerp(face.center, .03) + n*.018
            shadow = tree.ray_cast(origin, sun, 16)[0] is not None
            nearby = tree.ray_cast(origin, n, .58)[0] is not None
            shade = (.64 + .20*max(0,n.z) + direct*(.18 if shadow else .54)) * (.71 if nearby else 1)
            rgb = [v*shade for v in color]
            if name in ('Pine ridge', 'Distant ridge', 'Lake'):
                mist = {'Pine ridge': .21, 'Distant ridge': .48, 'Lake': .18}[name]
                rgb = [a*(1-mist)+b*mist for a,b in zip(rgb,(.68,.80,.83))]
            if venue == 'NarHeyeti':
                # Pool warm lamplight under the festoons; let upper stone cool towards dusk.
                warmth = max(0, 1-abs(pos.z-2.1)/4.1)
                rgb = [rgb[0]*(1+.21*warmth),rgb[1],rgb[2]*(1-.16*warmth)]
            attr.data[index].color = tuple(min(1,v) for v in rgb)+(1,)
            if key == 'Parquet':
                pos = mesh.vertices[mesh.loops[index].vertex_index].co
                uv.data[index].uv = (pos.x / 1.65, pos.y / 1.65)
        assignments.append(key)
    mesh.materials.clear()
    keys = sorted(set(assignments))
    for key in keys:
        mesh.materials.append(finishes[key])
    for face, key in zip(mesh.polygons, assignments):
        face.material_index = keys.index(key)
    if venue == "Atelye":
        winter_street(finishes["Paint"]).select_set(True)
    sky = sky_shell(venue, finishes["Sky"])
    sky.select_set(True)
    bpy.ops.object.join()
    obj.name = f"SM_Venue_{venue}"
    obj.data.calc_loop_triangles()
    print("MOBILE", venue, len(obj.data.loop_triangles), [m.name for m in obj.data.materials], flush=True)
    bpy.ops.export_scene.fbx(filepath=str(OUTPUT / (obj.name + ".fbx")), use_selection=True,
        object_types={'MESH'}, axis_forward='-Y', axis_up='Z', mesh_smooth_type='FACE', colors_type='SRGB',
        prioritize_active_color=True, add_leaf_bones=False)


for venue in SKIES:
    build(venue)
