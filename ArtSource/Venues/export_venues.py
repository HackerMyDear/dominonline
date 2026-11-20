"""Blender background export of one cafe venue as a single rotated static mesh FBX.
Usage: blender -b X.blend --python export_venues.py -- <Name> <anchorX> <anchorY> <outDir> [keywordsForLogging]
Anchor is given in Blender coordinates (metres, Z up)."""
import bpy, sys, math, re
from mathutils import Vector, Matrix

argv = sys.argv[sys.argv.index("--") + 1:]
name, ax, ay, out_dir = argv[0], float(argv[1]), float(argv[2]), argv[3]
keywords = argv[4].split(",") if len(argv) > 4 else ["bar", "counter", "arch", "window", "sign"]
REMOVE_RADIUS = 2.0
BIG_DIM = 3.0  # structural objects (floor, rug, walls) bigger than this are never removed

scene = bpy.context.scene
cam = scene.camera
fwd = cam.matrix_world.to_quaternion() @ Vector((0, 0, -1))
theta = math.atan2(fwd.y, fwd.x)
print("[VENUE]", name, "camera forward", tuple(round(v, 3) for v in fwd), "theta deg", round(math.degrees(theta), 2))

anchor = Vector((ax, ay, 0))
bpy.ops.object.select_all(action='DESELECT')

def world_bbox(o):
    cs = [o.matrix_world @ Vector(c) for c in o.bound_box]
    mn = Vector((min(c.x for c in cs), min(c.y for c in cs), min(c.z for c in cs)))
    mx = Vector((max(c.x for c in cs), max(c.y for c in cs), max(c.z for c in cs)))
    return mn, mx

# remove cameras / lights / empties / non-mesh
for o in list(bpy.data.objects):
    if o.type in ('CAMERA', 'LIGHT', 'EMPTY', 'ARMATURE'):
        bpy.data.objects.remove(o, do_unlink=True)
# text/curves -> mesh
for o in list(bpy.data.objects):
    if o.type in ('FONT', 'CURVE', 'SURFACE', 'META'):
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.convert(target='MESH')

removed, kept_big_near = [], []
for o in list(bpy.data.objects):
    if o.type != 'MESH':
        continue
    mn, mx = world_bbox(o)
    c = (mn + mx) / 2
    d = math.hypot(c.x - ax, c.y - ay)
    dim = max(mx.x - mn.x, mx.y - mn.y)
    if d <= REMOVE_RADIUS:
        if dim >= BIG_DIM or mx.z <= 0.06:  # keep floors/rugs/inlays (flat, ground level)
            kept_big_near.append(o.name)
        else:
            removed.append(o.name)
            bpy.data.objects.remove(o, do_unlink=True)
print("[VENUE] removed objects:", len(removed))
print("[VENUE] kept large structural objects within radius:", kept_big_near)

meshes = [o for o in bpy.data.objects if o.type == 'MESH' and len(o.data.polygons) > 0]
for o in bpy.data.objects:
    if o.type == 'MESH' and len(o.data.polygons) == 0:
        bpy.data.objects.remove(o, do_unlink=True)
print("[VENUE] remaining mesh objects:", len(meshes))

# floor top: lowest of 'floor'-like objects' top; fallback 0
floor_tops = []
for o in meshes:
    if re.search(r"floor|parquet|paving", o.name, re.I):
        mn, mx = world_bbox(o)
        floor_tops.append((o.name, round(mx.z, 4), round(mn.z, 4), round(mx.x - mn.x, 2), round(mx.y - mn.y, 2)))
print("[VENUE] floor-like objects (name, top, bottom, dx, dy):", floor_tops[:8])

# keep named positions for orientation logging (before joining)
tracked = [(o.name, (world_bbox(o)[0] + world_bbox(o)[1]) / 2) for o in meshes
           if any(k.lower() in o.name.lower() for k in keywords)]

# poly reduction: planar dissolve + collapse decimate on heavy objects (mobile budget)
import bmesh
def tri_count(o):
    return sum(len(pl.vertices) - 2 for pl in o.data.polygons)
before = sum(tri_count(o) for o in meshes)
for o in meshes:
    t = tri_count(o)
    if t <= 300:
        continue
    if o.data.users > 1:
        o.data = o.data.copy()
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(2.0), verts=bm.verts, edges=bm.edges)
    bm.to_mesh(o.data); bm.free()
    t = tri_count(o)
    r = 0.3 if t > 800 else (0.5 if t > 300 else 1.0)
    if r < 1.0:
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
        bpy.context.view_layer.objects.active = o
        md = o.modifiers.new("dec", 'DECIMATE'); md.ratio = r; md.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=md.name)
print("[VENUE] tris before reduction", before, "after", sum(tri_count(o) for o in meshes))

# make single user, merge duplicate materials (X.001 -> X)
for o in meshes:
    if o.data.users > 1:
        o.data = o.data.copy()
for m in bpy.data.materials:
    mm = re.match(r"^(.*)\.\d{3}$", m.name)
    if mm and mm.group(1) in bpy.data.materials:
        m.user_remap(bpy.data.materials[mm.group(1)])

# apply transforms then join
bpy.ops.object.select_all(action='DESELECT')
for o in meshes:
    o.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
bpy.ops.object.join()
ob = bpy.context.view_layer.objects.active
ob.name = "SM_Venue_" + name
ob.data.name = ob.name

# slot cleanup
bpy.ops.object.material_slot_remove_unused()

# transform: move anchor to origin, floor to z=0, rotate so camera forward -> +X
floor_z = 0.0
if floor_tops:
    floor_z = min(t[1] for t in floor_tops)  # lowest top surface among floor-like
mat = Matrix.Rotation(-theta, 4, 'Z') @ Matrix.Translation(Vector((-ax, -ay, -floor_z)))
ob.data.transform(mat)
ob.matrix_world = Matrix.Identity(4)
ob.data.update()
ob.data.calc_loop_triangles()
tris = len(ob.data.loop_triangles)

# report
cs = [v.co.copy() for v in ob.data.vertices]
mn = Vector((min(c.x for c in cs), min(c.y for c in cs), min(c.z for c in cs)))
mx = Vector((max(c.x for c in cs), max(c.y for c in cs), max(c.z for c in cs)))
print("[VENUE] floor_z used:", floor_z)
print("[VENUE] triangles:", tris)
print("[VENUE] material slots:", len(ob.data.materials), [m.name for m in ob.data.materials])
print("[VENUE] bounds metres (Blender, after rotate) min", tuple(round(v, 2) for v in mn), "max", tuple(round(v, 2) for v in mx))
for n, c in tracked[:25]:
    p = mat @ c
    print("[VENUE] tracked", n, "->", tuple(round(v, 2) for v in p))

# material dump for the UE import script
import os, json, shutil
def sock(n, key):
    return n.inputs.get(key)
mats = {}
for m in ob.data.materials:
    d = {"base": list(m.diffuse_color)[:3], "rough": 0.6, "metal": 0.0, "alpha": 1.0, "emis": None, "tex": {}}
    if m.use_nodes:
        bsdf = next((n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
        if bsdf:
            def val(k):
                s_ = bsdf.inputs.get(k)
                return s_.default_value if s_ is not None else None
            bc = val("Base Color"); d["base"] = [bc[0], bc[1], bc[2]]
            d["rough"] = float(val("Roughness")); d["metal"] = float(val("Metallic"))
            d["alpha"] = float(val("Alpha"))
            tr = val("Transmission Weight")
            if tr: d["transmission"] = float(tr)
            es = val("Emission Strength"); ec = val("Emission Color")
            if es and ec and (ec[0] + ec[1] + ec[2]) > 0.01:
                d["emis"] = [ec[0] * es, ec[1] * es, ec[2] * es]
            def find_tex(sk):
                if sk is None or not sk.is_linked: return None
                stack = [sk.links[0].from_node]
                while stack:
                    n = stack.pop()
                    if n.type == 'TEX_IMAGE' and n.image: return n.image
                    for i in n.inputs:
                        if i.is_linked: stack.append(i.links[0].from_node)
                return None
            for key, sname in (("base", "Base Color"), ("rough", "Roughness"), ("normal", "Normal")):
                img = find_tex(bsdf.inputs.get(sname))
                if img:
                    src = bpy.path.abspath(img.filepath)
                    tdir = os.path.join(os.path.abspath(out_dir), "textures"); os.makedirs(tdir, exist_ok=True)
                    shutil.copy(src, tdir)
                    d["tex"][key] = os.path.basename(src)
    mats[m.name] = d
json.dump(mats, open(os.path.join(os.path.abspath(out_dir), "materials_%s.json" % name), "w"), indent=1)
print("[VENUE] materials json written, textured:", [k for k, v in mats.items() if v["tex"]])

# export
os.makedirs(out_dir, exist_ok=True)
out_dir = os.path.abspath(out_dir); fbx = os.path.join(out_dir, "SM_Venue_%s.fbx" % name)
bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True)
bpy.ops.export_scene.fbx(filepath=fbx, use_selection=True, object_types={'MESH'},
    apply_unit_scale=True, global_scale=1.0, apply_scale_options='FBX_SCALE_NONE',
    axis_forward='-Y', axis_up='Z', use_mesh_modifiers=True, mesh_smooth_type='FACE',
    use_tspace=False, path_mode='COPY', embed_textures=False, bake_space_transform=False,
    add_leaf_bones=False)
print("[VENUE] exported", fbx)

# top-down preview (workbench, material viewport colour), with +X marker via tall red cube not needed
try:
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'; scene.display.shading.color_type = 'MATERIAL'
    # hide ceiling-like objects by clipping camera below ceiling: use ortho cam looking down
    cd = bpy.data.cameras.new("pv"); cd.type = 'ORTHO'
    span = max(mx.x - mn.x, mx.y - mn.y) * 1.1
    cd.ortho_scale = 14.0; cd.clip_start = 0.01; cd.clip_end = 100
    co = bpy.data.objects.new("pv", cd); scene.collection.objects.link(co)
    # camera sits just under the ceiling so the ceiling is clipped away
    cut = 2.6  # hide everything above this height (ceiling, upper walls)
    cd.clip_start = 10.0 - cut; cd.clip_end = 30.0
    co.location = (2.0, 0.0, 10.0)
    co.rotation_euler = (0, 0, 0)
    scene.camera = co
    # X to the right in image (top-down view with default rotation: +X right, +Y up)
    scene.render.resolution_x = 1400; scene.render.resolution_y = 1400
    scene.render.filepath = os.path.abspath(os.path.join(out_dir, "preview_%s.png" % name))
    bpy.ops.render.render(write_still=True)
    print("[VENUE] preview", scene.render.filepath)
except Exception as e:
    print("[VENUE] preview failed", e)
