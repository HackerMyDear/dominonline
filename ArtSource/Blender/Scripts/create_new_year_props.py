"""Yeni il 2027 season props for Blender 5.2 (cosmetics only).

Run:  blender -b --factory-startup --python ArtSource/Blender/Scripts/create_new_year_props.py
Out:  ArtSource/Blender/Exports/NewYear/*.fbx, *.png, manifest.json

Rodin inputs (ArtSource/NewYear/Rodin):
  snow_globe.glb  -> SM_NY_SnowGlobe  (12 cm, slot 0 body texture, slot 1 glass)
  shekerbura.glb  -> SM_NY_Shekerbura (three ~7.5 cm pastries on a 15.5 cm porcelain plate)
Procedural (made here, no third-party source):
  SM_NY_Yolka, SM_NY_Gifts  vertex colour (RGB linear, A: 0 metal / 1 matte) for M_TP_VertexColor
  SM_NY_Bulb, SM_NY_Wire, SM_NY_Card  plain helpers for the garland and the window cards
  T_NY_SnowFlakes, T_NY_Frost  generated textures
"""
import json
import math
import random
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[3]
RODIN = ROOT / "ArtSource" / "NewYear" / "Rodin"
OUT = ROOT / "ArtSource" / "Blender" / "Exports" / "NewYear"
MANIFEST = {}


# ------------------------------------------------------------------ helpers
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = 1.0


def tri_count(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def export(obj, name, extra=None):
    OUT.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    obj.name = name
    bpy.ops.export_scene.fbx(
        filepath=str(OUT / (name + ".fbx")), use_selection=True, object_types={"MESH"},
        global_scale=1.0, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
        axis_forward="-Y", axis_up="Z", use_space_transform=True, bake_space_transform=False,
        use_mesh_modifiers=True, use_triangles=True, mesh_smooth_type="FACE", colors_type="LINEAR",
        add_leaf_bones=False, bake_anim=False, path_mode="AUTO", embed_textures=False)
    info = {"dimensions_cm": [round(v * 100, 2) for v in obj.dimensions], "tris": tri_count(obj),
            "slots": [m.name for m in obj.data.materials]}
    info.update(extra or {})
    MANIFEST[name] = info
    print("NY_ASSET", name, json.dumps(info))


def save_png(pixels, name):
    """pixels: HxWx4 float array, row 0 = bottom (Blender convention)."""
    h, w = pixels.shape[:2]
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.pixels.foreach_set(np.ascontiguousarray(pixels, dtype=np.float32).ravel())
    img.filepath_raw = str(OUT / (name + ".png"))
    img.file_format = "PNG"
    img.save()
    MANIFEST.setdefault("textures", {})[name] = [w, h]


def image_array(img):
    w, h = img.size
    return np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)


def resized(img, size):
    copy = img.copy()
    copy.scale(size, size)
    return image_array(copy)


def save_rodin_textures(prefix, size):
    """Base colour, DirectX normal (green flipped from glTF OpenGL), roughness in G of _MR."""
    base = resized(bpy.data.images["texture_diffuse"], size)
    base[:, :, 3] = 1.0
    save_png(base, prefix + "_D")
    normal = resized(bpy.data.images["texture_normal"], size)
    normal[:, :, 1] = 1.0 - normal[:, :, 1]
    normal[:, :, 3] = 1.0
    save_png(normal, prefix + "_N")
    mr = resized(bpy.data.images["texture_metallic-texture_roughness"], size)
    mr[:, :, 3] = 1.0
    save_png(mr, prefix + "_MR")


def import_rodin(file):
    reset()
    bpy.ops.import_scene.gltf(filepath=str(RODIN / file))
    obj = [o for o in bpy.data.objects if o.type == "MESH"][0]
    obj.data.transform(obj.matrix_world)
    obj.matrix_world.identity()
    obj.parent = None
    for o in list(bpy.data.objects):
        if o is not obj:
            bpy.data.objects.remove(o)
    return obj


def plain_material(name, color):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1.0)
    return mat


def to_floor_center(obj, scale):
    me = obj.data
    me.transform(Matrix.Scale(scale, 4))
    xs = [v.co.x for v in me.vertices]
    ys = [v.co.y for v in me.vertices]
    zs = [v.co.z for v in me.vertices]
    offset = Vector(((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, min(zs)))
    for v in me.vertices:
        v.co -= offset
    me.update()


# ------------------------------------------------------------------ snow globe
def snow_globe():
    obj = import_rodin("snow_globe.glb")
    me = obj.data
    img = image_array(bpy.data.images["texture_diffuse"])
    th, tw = img.shape[:2]
    uv = me.uv_layers.active.data
    # Glass: the outer shell above the walnut collar (radius from the dome centre), plus the white
    # inner glass layer Rodin baked just inside it. Upward faces low in the dome are the snow ground.
    centre = Vector((0.0, 0.0, 0.15))
    glass = []
    white_uv = None
    for p in me.polygons:
        u = np.mean([uv[i].uv[0] for i in p.loop_indices])
        v = np.mean([uv[i].uv[1] for i in p.loop_indices])
        col = img[int(np.clip(v * th, 0, th - 1)), int(np.clip(u * tw, 0, tw - 1)), :3]
        white = col.mean() > 0.4 and col.max() - col.min() < 0.14
        r = (p.center - centre).length
        ground = p.normal.z > 0.6 and p.center.z < -0.15
        is_glass = p.center.z > -0.40 and not ground and (r > 0.70 or (white and r > 0.58))
        glass.append(is_glass)
        if white and ground and white_uv is None and col.mean() > 0.6:
            white_uv = (u, v)
    body = me.materials[0]
    body.name = "M_NY_SnowGlobe"
    me.materials.append(plain_material("M_NY_Glass", (0.75, 0.88, 1.0)))
    for p, g in zip(me.polygons, glass):
        p.material_index = 1 if g else 0

    # Snow floor inside the dome: Rodin left the collar top dark. A shallow white dome sampled
    # from a snowy texel keeps one texture for the body.
    ring = [v.co for v in me.vertices if -0.46 < v.co.z < -0.36]
    cx = sum(c.x for c in ring) / len(ring)
    cy = sum(c.y for c in ring) / len(ring)
    radius = 0.62
    bm = bmesh.new()
    bm.from_mesh(me)
    uv_layer = bm.loops.layers.uv.active
    segments = 32
    hub = bm.verts.new((cx, cy, -0.36))
    rim = [bm.verts.new((cx + radius * math.cos(a), cy + radius * math.sin(a), -0.42))
           for a in (2 * math.pi * i / segments for i in range(segments))]
    if white_uv is None:
        white_uv = (0.5, 0.5)
    for i in range(segments):
        f = bm.faces.new((hub, rim[i], rim[(i + 1) % segments]))
        f.material_index = 0
        for loop in f.loops:
            loop[uv_layer].uv = white_uv
    bm.to_mesh(me)
    bm.free()
    me.update()

    to_floor_center(obj, 0.12 / (max(v.co.z for v in me.vertices) - min(v.co.z for v in me.vertices)))
    save_rodin_textures("T_NY_SnowGlobe", 1024)
    export(obj, "SM_NY_SnowGlobe", {"glass_faces": int(sum(glass)), "source": "Hyper3D Rodin v2 (owner account)",
                                    "front": "-Y (house door)"})


# ------------------------------------------------------------------ shekerbura
def shekerbura():
    obj = import_rodin("shekerbura.glb")
    me = obj.data
    me.materials[0].name = "M_NY_Shekerbura"
    # Rodin extent 1.9 wide holds three pastries ~1.05 long each: 0.072 gives ~7.5 cm pastries.
    to_floor_center(obj, 0.072)
    plate_top = 0.011
    for v in me.vertices:
        v.co.z += plate_top
    # Porcelain plate (second slot), 15.6 cm, with a raised lip.
    me.materials.append(plain_material("M_NY_Plate", (0.93, 0.90, 0.84)))
    bm = bmesh.new()
    bm.from_mesh(me)
    segs = 28
    rings = [(0.0, plate_top - 0.001), (0.060, plate_top - 0.001), (0.072, plate_top + 0.004),
             (0.078, plate_top + 0.006), (0.078, plate_top + 0.002), (0.050, 0.0), (0.0, 0.0)]
    grid = []
    for r, z in rings:
        grid.append([bm.verts.new((r * math.cos(2 * math.pi * i / segs), r * math.sin(2 * math.pi * i / segs), z))
                     for i in range(segs)])
    for a, b in zip(grid, grid[1:]):
        for i in range(segs):
            j = (i + 1) % segs
            f = bm.faces.new((a[i], a[j], b[j], b[i]))
            f.material_index = 1
    bmesh.ops.remove_doubles(bm, verts=grid[0] + grid[-1], dist=1e-5)
    bm.to_mesh(me)
    bm.free()
    me.update()
    save_rodin_textures("T_NY_Shekerbura", 512)
    export(obj, "SM_NY_Shekerbura", {"source": "Hyper3D Rodin v2 (owner account)"})


# ------------------------------------------------------------------ vertex-colour procedural props
class Builder:
    """Collects faces with a flat vertex colour (linear RGB, A 0 metal / 1 matte)."""

    def __init__(self):
        self.bm = bmesh.new()
        self.col = self.bm.loops.layers.float_color.new("Col")

    def paint(self, faces, rgba):
        for f in faces:
            for loop in f.loops:
                loop[self.col] = rgba

    def cone(self, r0, r1, z0, z1, segs, rgba, jag=0.0, twist=0.0):
        bot = [self.bm.verts.new(((r0 * (1 + (jag if i % 2 else -jag))) * math.cos(2 * math.pi * i / segs + twist),
                                  (r0 * (1 + (jag if i % 2 else -jag))) * math.sin(2 * math.pi * i / segs + twist), z0))
               for i in range(segs)]
        faces = []
        if r1 <= 0:
            tip = self.bm.verts.new((0, 0, z1))
            faces += [self.bm.faces.new((bot[i], bot[(i + 1) % segs], tip)) for i in range(segs)]
        else:
            top = [self.bm.verts.new((r1 * math.cos(2 * math.pi * i / segs + twist),
                                      r1 * math.sin(2 * math.pi * i / segs + twist), z1)) for i in range(segs)]
            faces += [self.bm.faces.new((bot[i], bot[(i + 1) % segs], top[(i + 1) % segs], top[i])) for i in range(segs)]
            faces.append(self.bm.faces.new(top))
        faces.append(self.bm.faces.new(list(reversed(bot))))
        self.paint(faces, rgba)
        return faces

    def ico(self, centre, radius, rgba, subdiv=1):
        res = bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=radius)
        bmesh.ops.translate(self.bm, verts=res["verts"], vec=Vector(centre))
        faces = list({f for v in res["verts"] for f in v.link_faces})
        self.paint(faces, rgba)

    def box(self, size, centre, rgba, rot_z=0.0):
        res = bmesh.ops.create_cube(self.bm, size=1.0)
        bmesh.ops.scale(self.bm, vec=Vector(size), verts=res["verts"])
        bmesh.ops.rotate(self.bm, verts=res["verts"], cent=Vector((0, 0, 0)),
                         matrix=Matrix.Rotation(rot_z, 3, "Z"))
        bmesh.ops.translate(self.bm, verts=res["verts"], vec=Vector(centre))
        faces = list({f for v in res["verts"] for f in v.link_faces})
        self.paint(faces, rgba)

    def star(self, centre, outer, inner, depth, rgba):
        pts = []
        for i in range(10):
            r = outer if i % 2 == 0 else inner
            a = math.pi / 2 + i * math.pi / 5
            pts.append((r * math.cos(a), r * math.sin(a)))
        cx, cy, cz = centre
        front = [self.bm.verts.new((cx + x, cy - depth, cz + y)) for x, y in pts]
        back = [self.bm.verts.new((cx + x, cy + depth, cz + y)) for x, y in pts]
        fc = self.bm.verts.new((cx, cy - depth * 2.2, cz))
        bc = self.bm.verts.new((cx, cy + depth * 2.2, cz))
        faces = []
        for i in range(10):
            j = (i + 1) % 10
            faces.append(self.bm.faces.new((front[j], front[i], fc)))
            faces.append(self.bm.faces.new((back[i], back[j], bc)))
            faces.append(self.bm.faces.new((front[i], front[j], back[j], back[i])))
        self.paint(faces, rgba)

    def finish(self, name):
        reset()
        me = bpy.data.meshes.new(name + "_Mesh")
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        self.bm.to_mesh(me)
        self.bm.free()
        obj = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(obj)
        me.color_attributes.active_color = me.color_attributes["Col"]
        me.materials.append(plain_material("M_TP_VertexColor", (1, 1, 1)))
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(island_margin=0.02)
        bpy.ops.object.mode_set(mode="OBJECT")
        return obj


GREEN = [(0.08, 0.46, 0.14, 1), (0.10, 0.52, 0.16, 1), (0.06, 0.38, 0.12, 1)]
GOLD = (1.0, 0.68, 0.22, 0.6)
RED = (0.85, 0.05, 0.04, 1)
BAUBLES = [(0.6, 0.015, 0.02, 0.35), GOLD, (0.05, 0.16, 0.55, 0.35), (0.75, 0.72, 0.68, 0.35)]


def yolka():
    """1.75 m fir in a walnut tub: jagged tiers, gold star, glossy baubles. Front -Y."""
    rnd = random.Random(2027)
    b = Builder()
    b.cone(0.17, 0.15, 0.0, 0.22, 12, (0.10, 0.035, 0.015, 1))           # tub
    b.cone(0.18, 0.18, 0.20, 0.23, 12, GOLD)                               # brass band
    b.cone(0.045, 0.04, 0.22, 0.40, 8, (0.06, 0.025, 0.01, 1))             # trunk
    tiers = [(0.50, 0.36, 0.34), (0.43, 0.58, 0.30), (0.36, 0.80, 0.28), (0.28, 1.02, 0.27), (0.20, 1.22, 0.26),
             (0.12, 1.40, 0.24)]
    for i, (radius, z0, h) in enumerate(tiers):
        b.cone(radius, 0.0, z0, z0 + h, 16, GREEN[i % 3], jag=0.12, twist=i * 0.4)
    b.star((0, 0, 1.70), 0.085, 0.036, 0.012, GOLD)
    # Baubles sit on the tier skirts.
    for i, (radius, z0, h) in enumerate(tiers[:-1]):
        count = 9 - i
        for k in range(count):
            a = 2 * math.pi * (k + rnd.random() * 0.4) / count + i
            t = 0.25 + rnd.random() * 0.15
            rr = radius * (1 - t) + 0.015
            b.ico((rr * math.cos(a), rr * math.sin(a), z0 + h * t - 0.03), 0.04 - i * 0.003, BAUBLES[(k + i) % 4])
    obj = b.finish("SM_NY_Yolka")
    export(obj, "SM_NY_Yolka", {"source": "procedural (this script)"})


def gifts():
    """Three wrapped boxes for under the yolka, origin at the tree's foot."""
    b = Builder()
    specs = [((0.30, 0.24, 0.20), (0.36, -0.20, 0.10), RED, 0.3, GOLD),
             ((0.22, 0.22, 0.16), (-0.33, -0.26, 0.08), (0.05, 0.35, 0.12, 1), -0.4, (0.75, 0.70, 0.62, 1)),
             ((0.18, 0.16, 0.24), (0.10, -0.42, 0.12), (0.10, 0.28, 0.85, 1), 0.15, GOLD)]
    for size, centre, wrap, rot, ribbon in specs:
        b.box(size, centre, wrap, rot)
        sx, sy, sz = size
        cx, cy, cz = centre
        b.box((sx + 0.006, 0.03, sz + 0.006), centre, ribbon, rot)
        b.box((0.03, sy + 0.006, sz + 0.006), centre, ribbon, rot)
        b.ico((cx, cy, cz + sz / 2 + 0.02), 0.03, ribbon, subdiv=1)
    obj = b.finish("SM_NY_Gifts")
    export(obj, "SM_NY_Gifts", {"source": "procedural (this script)"})


def simple_helpers():
    # Garland bulb: 2 cm glass drop with a brass cap; whole mesh is tinted by the emissive material.
    b = Builder()
    b.ico((0, 0, -0.012), 0.011, (1, 1, 1, 1), subdiv=1)
    b.cone(0.005, 0.005, -0.003, 0.004, 6, (1, 1, 1, 1))
    export(b.finish("SM_NY_Bulb"), "SM_NY_Bulb", {"source": "procedural"})
    # Wire: unit-length (1 m along +X) dark cord; scaled per segment.
    b = Builder()
    b.box((1.0, 0.004, 0.004), (0.5, 0, 0), (0.02, 0.03, 0.02, 1))
    export(b.finish("SM_NY_Wire"), "SM_NY_Wire", {"source": "procedural"})
    # Card: 1 m x 1 m vertical plane facing -Y, UV 0..1 (window snow and frost).
    reset()
    me = bpy.data.meshes.new("SM_NY_Card_Mesh")
    me.from_pydata([(-0.5, 0, -0.5), (0.5, 0, -0.5), (0.5, 0, 0.5), (-0.5, 0, 0.5)], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new(name="UV0")
    for loop, coord in zip(uv.data, [(0, 0), (1, 0), (1, 1), (0, 1)]):
        loop.uv = coord
    me.materials.append(plain_material("M_NY_Card", (1, 1, 1)))
    obj = bpy.data.objects.new("SM_NY_Card", me)
    bpy.context.scene.collection.objects.link(obj)
    if me.polygons[0].normal.y > 0:
        me.flip_normals()
    export(obj, "SM_NY_Card", {"source": "procedural"})


def textures():
    """Tileable snowflake dots (A = flake) and a frost vignette mask (A = frost)."""
    rnd = np.random.default_rng(2027)
    n = 256
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    alpha = np.zeros((n, n), np.float32)
    for _ in range(70):
        cx, cy = rnd.uniform(0, n, 2)
        r = rnd.uniform(1.2, 3.4)
        dx = np.minimum(np.abs(xx - cx), n - np.abs(xx - cx))
        dy = np.minimum(np.abs(yy - cy), n - np.abs(yy - cy))
        alpha = np.maximum(alpha, np.clip(1.0 - np.sqrt(dx * dx + dy * dy) / r, 0, 1) * rnd.uniform(0.55, 1.0))
    snow = np.ones((n, n, 4), np.float32)
    snow[:, :, 3] = alpha
    save_png(snow, "T_NY_SnowFlakes")

    n = 512
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32) / (n - 1)
    edge = np.minimum(np.minimum(xx, 1 - xx), np.minimum(yy, 1 - yy))
    corner = np.minimum(np.hypot(xx, yy), np.minimum(np.hypot(1 - xx, yy), np.minimum(np.hypot(xx, 1 - yy), np.hypot(1 - xx, 1 - yy))))
    noise = np.zeros((n, n), np.float32)
    for octave, weight in ((8, 0.5), (24, 0.3), (64, 0.2)):
        g = rnd.uniform(0, 1, (octave + 1, octave + 1)).astype(np.float32)
        gx = xx * octave
        gy = yy * octave
        x0 = gx.astype(int)
        y0 = gy.astype(int)
        fx = gx - x0
        fy = gy - y0
        x1 = np.minimum(x0 + 1, octave)
        y1 = np.minimum(y0 + 1, octave)
        noise += weight * ((g[y0, x0] * (1 - fx) + g[y0, x1] * fx) * (1 - fy) + (g[y1, x0] * (1 - fx) + g[y1, x1] * fx) * fy)
    # Feathery crystals creep in from the frame and the corners, the middle stays clear.
    frost = np.clip(1.25 - edge * 7.0 - corner * 1.6 + (noise - 0.5) * 0.9, 0, 1) ** 1.4
    tex = np.ones((n, n, 4), np.float32)
    tex[:, :, 3] = frost
    save_png(tex, "T_NY_Frost")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    snow_globe()
    shekerbura()
    yolka()
    gifts()
    simple_helpers()
    textures()
    (OUT / "manifest.json").write_text(json.dumps(MANIFEST, indent=2) + "\n", encoding="utf-8")
    print("NY_ALL_OK")


main()
