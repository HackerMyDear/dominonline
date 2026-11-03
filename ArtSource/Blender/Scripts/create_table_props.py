"""Table-prop cosmetics (drinks, snacks, hookahs) for the per-seat table slots.

Every prop is one opaque mesh with one material slot. Colour lives in the
'Col' corner attribute; its alpha selects the surface (0 = polished metal,
1 = matte dielectric) so one cheap vertex-colour material serves all props on
ES3.1. Brands are original: no real logo, name or trade dress.
Run: blender --background --factory-startup --python-exit-code 1 --python create_table_props.py
"""
import sys, math, json, random
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
from mathutils import Vector
from export_static_mesh import reset_scene, material, WORKING, EXPORTS

CATEGORY = 'TableProps'
METAL, MATTE, GLOSS = 0.0, 1.0, 0.55


def colored(obj, rgb, surface=MATTE, speckle=0.0, seed=0):
    data = obj.data
    layer = data.color_attributes.get('Col') or data.color_attributes.new(name='Col', type='FLOAT_COLOR', domain='CORNER')
    rng = random.Random(seed)
    for poly in data.polygons:
        k = 1.0 - rng.random() * speckle
        for loop in poly.loop_indices:
            layer.data[loop].color = (rgb[0] * k, rgb[1] * k, rgb[2] * k, surface)
    return obj


def link(name, vertices, faces):
    data = bpy.data.meshes.new(name)
    data.from_pydata(vertices, [], faces)
    data.update()
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    for p in data.polygons:
        p.use_smooth = True
    return obj


def lathe(name, profile, rgb, surface=MATTE, segments=20, speckle=0.0):
    """Revolve (radius, z) points; zero-radius ends become triangle fans."""
    vertices, faces, rings = [], [], []
    for radius, z in profile:
        if radius <= 1e-6:
            rings.append([len(vertices)]); vertices.append((0.0, 0.0, z))
        else:
            ring = []
            for i in range(segments):
                a = i * 2 * math.pi / segments
                ring.append(len(vertices)); vertices.append((radius * math.cos(a), radius * math.sin(a), z))
            rings.append(ring)
    for lower, upper in zip(rings, rings[1:]):
        if len(lower) == 1 and len(upper) == 1:
            continue
        if len(lower) == 1:
            faces += [(lower[0], upper[i], upper[(i + 1) % segments]) for i in range(segments)]
        elif len(upper) == 1:
            faces += [(lower[i], upper[0], lower[(i + 1) % segments]) for i in range(segments)]
        else:
            faces += [(lower[i], lower[(i + 1) % segments], upper[(i + 1) % segments], upper[i]) for i in range(segments)]
    return colored(link(name, vertices, faces), rgb, surface, speckle, hash(name) & 0xffff)


def cylinder(name, radius, z0, z1, rgb, surface=MATTE, segments=20):
    return lathe(name, [(0, z0), (radius, z0), (radius, z1), (0, z1)], rgb, surface, segments)


def place(obj, offset=(0, 0, 0), rotation=None, scale=None):
    if scale:
        obj.scale = scale
    if rotation:
        obj.rotation_euler = rotation
    obj.location = offset
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    obj.select_set(False)
    return obj


def cube(name, size, center, rgb, surface=MATTE, rotation_z=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1)
    obj = bpy.context.object
    obj.name = name
    place(obj, center, (0, 0, rotation_z), size)
    return colored(obj, rgb, surface)


def blob(name, radius, height, center, rgb, speckle, rings=6, segments=16):
    """Low mound (seeds, nuts) with per-face speckle so it reads as many pieces."""
    profile = [(radius * math.cos(t * math.pi / 2), height * math.sin(t * math.pi / 2)) for t in [i / rings for i in range(rings + 1)]]
    profile = [(0, 0)] + profile + [(0, height)]
    return place(lathe(name, profile, rgb, MATTE, segments, speckle), center)


def tube(name, points, radius, rgb, surface=METAL):
    curve = bpy.data.curves.new(name, 'CURVE')
    curve.dimensions = '3D'
    curve.bevel_depth = radius
    curve.bevel_resolution = 2
    curve.resolution_u = 6
    spline = curve.splines.new('BEZIER')
    spline.bezier_points.add(len(points) - 1)
    for bp, p in zip(spline.bezier_points, points):
        bp.co = p
        bp.handle_left_type = bp.handle_right_type = 'AUTO'
    obj = bpy.data.objects.new(name, curve)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.convert(target='MESH')
    obj.select_set(False)
    return colored(obj, rgb, surface)


def export(name, parts):
    bpy.ops.object.select_all(action='DESELECT')
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name, obj.data.name = name, name + '_Mesh'
    bounds = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    base = Vector(((min(v.x for v in bounds) + max(v.x for v in bounds)) / 2,
                   (min(v.y for v in bounds) + max(v.y for v in bounds)) / 2, min(v.z for v in bounds)))
    for vertex in obj.data.vertices:
        vertex.co += obj.location - base
    obj.location = (0, 0, 0)
    obj.data.materials.clear()
    obj.data.materials.append(material('M_TP_VertexColor', (1, 1, 1)))
    obj.data.color_attributes.active_color = obj.data.color_attributes['Col']
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(island_margin=0.015); bpy.ops.object.mode_set(mode='OBJECT')
    obj.data.uv_layers.active.name = 'UV0'
    bpy.context.view_layer.update()
    working, out = WORKING / CATEGORY, EXPORTS / CATEGORY
    working.mkdir(parents=True, exist_ok=True); out.mkdir(parents=True, exist_ok=True)
    bpy.ops.export_scene.fbx(
        filepath=str(out / (name + '.fbx')), use_selection=True, object_types={'MESH'},
        global_scale=1.0, apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS',
        axis_forward='-Y', axis_up='Z', use_space_transform=True, bake_space_transform=False,
        use_mesh_modifiers=True, use_triangles=True, mesh_smooth_type='FACE', colors_type='LINEAR',
        add_leaf_bones=False, bake_anim=False, path_mode='AUTO', embed_textures=False)
    triangles = sum(len(p.vertices) - 2 for p in obj.data.polygons)
    manifest = {'name': name, 'dimensions_m': [round(v, 4) for v in obj.dimensions], 'pivot': 'base_center',
                'triangles': triangles, 'material_slots': ['M_TP_VertexColor'], 'blender_version': bpy.app.version_string}
    (out / (name + '.json')).write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print('TABLE_PROP_OK', json.dumps(manifest, sort_keys=True))
    bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete()
    return manifest


# ---- palette (linear) ----
BRASS = (0.42, 0.26, 0.08)
COPPER = (0.55, 0.22, 0.10)
GOLD = (0.80, 0.55, 0.16)
SILVER = (0.62, 0.62, 0.64)
TEA = (0.20, 0.035, 0.008)
PORCELAIN = (0.82, 0.80, 0.74)
ARMUDU = 0.06


def saucer(prefix, rgb=BRASS, surface=METAL, r=0.040):
    return lathe(prefix + 'Saucer', [(0, 0), (r * .45, 0), (r * .9, .001), (r, .005), (r * .97, .007), (r * .65, .003), (0, .003)], rgb, surface)


def armudu(prefix, x=0.0, y=0.0):
    glass = lathe(prefix + 'Armudu', [(0, .004), (.015, .004), (.023, .012), (.024, .023), (.018, .042), (.020, .056),
                                      (.026, .070), (.025, .072), (.023, .069), (.017, .050), (.016, .044), (0, .044)], TEA, GLOSS, 24)
    rim = lathe(prefix + 'Rim', [(.025, .069), (.0265, .070), (.0255, .0725), (.024, .071)], GOLD, METAL, 24)
    return [place(glass, (x, y, 0)), place(rim, (x, y, 0))]


def build_all():
    out = []
    # Drinks ----------------------------------------------------------------
    pot = [lathe('PotBody', [(0, 0), (.028, 0), (.036, .02), (.034, .045), (.022, .058), (0, .058)], PORCELAIN, GLOSS),
           lathe('PotLid', [(.022, .058), (.024, .060), (.012, .068), (.004, .074), (0, .076)], BRASS, METAL),
           tube('PotSpout', [(.030, 0, .025), (.050, 0, .045), (.060, 0, .062)], .004, PORCELAIN, GLOSS),
           tube('PotHandle', [(-.030, 0, .045), (-.050, 0, .040), (-.033, 0, .016)], .0035, BRASS)]
    for p in pot:
        place(p, (.075, .02, 0))
    out.append(export('SM_TP_Drink_TeaSet', [saucer('T')] + armudu('T') + pot))

    lemon = lathe('Lemon', [(0, 0), (.012, 0), (.012, .004), (0, .004)], (0.85, 0.65, 0.05), GLOSS, 16)
    place(lemon, (.030, 0, .006), (0, math.radians(18), 0))
    out.append(export('SM_TP_Drink_LemonTea', [saucer('L')] + armudu('L') + [lemon]))

    cup = lathe('Cup', [(0, 0), (.016, 0), (.021, .010), (.023, .040), (.0215, .040), (.019, .012), (0, .033)], PORCELAIN, GLOSS)
    coffee = cylinder('Coffee', .0205, .033, .036, (0.05, 0.025, 0.012), MATTE)
    handle = tube('CupHandle', [(.022, 0, .032), (.036, 0, .026), (.022, 0, .014)], .003, PORCELAIN, GLOSS)
    band = lathe('CupBand', [(.0232, .034), (.0235, .036), (.0235, .038), (.0232, .040)], GOLD, METAL)
    delight = cube('Lokum', (.014, .014, .012), (-.026, .022, .009), (0.85, 0.35, 0.45), MATTE, .5)
    out.append(export('SM_TP_Drink_TurkishCoffee', [saucer('C', PORCELAIN, GLOSS, .046)] + [place(x, (0, 0, .003)) for x in (cup, coffee, handle, band)] + [delight]))

    tall = lathe('AyranGlass', [(0, 0), (.026, 0), (.031, .11), (.029, .11), (.024, .004), (0, .004)], (0.70, 0.72, 0.72), GLOSS)
    milk = lathe('Ayran', [(0, .004), (.024, .004), (.0288, .095), (0, .095)], (0.88, 0.88, 0.84), MATTE)
    foam = lathe('Foam', [(0, .095), (.0288, .095), (.020, .099), (0, .100)], (0.95, 0.95, 0.92), MATTE)
    mint = cube('Mint', (.012, .007, .002), (.008, .006, .1005), (0.10, 0.35, 0.08), MATTE, .7)
    out.append(export('SM_TP_Drink_Ayran', [tall, milk, foam, mint]))

    # 'Qara Kola': original contour-free bottle, burgundy label, no script logo.
    bottle = lathe('Bottle', [(0, 0), (.030, 0), (.031, .010), (.030, .090), (.024, .120), (.012, .155), (.0115, .175), (.0125, .178), (0, .178)],
                   (0.035, 0.012, 0.008), GLOSS, 24)
    label = lathe('Label', [(.0312, .045), (.0316, .046), (.0316, .082), (.0312, .083)], (0.45, 0.04, 0.05), MATTE, 24)
    stripe = lathe('LabelStripe', [(.0318, .060), (.0320, .061), (.0320, .066), (.0318, .067)], (0.85, 0.80, 0.70), MATTE, 24)
    cap = cylinder('Cap', .0135, .178, .186, (0.55, 0.05, 0.05), METAL, 16)
    out.append(export('SM_TP_Drink_Cola', [bottle, label, stripe, cap]))

    def can(prefix, radius, height, body, accents):
        parts = [lathe(prefix + 'Body', [(0, 0), (radius * .85, 0), (radius, .006), (radius, height - .010), (radius * .82, height - .002), (0, height - .002)], body, GLOSS, 24),
                 lathe(prefix + 'Lid', [(0, height - .002), (radius * .82, height - .002), (radius * .80, height), (0, height - .001)], SILVER, METAL, 24),
                 cube(prefix + 'Tab', (.012, .006, .0015), (0, 0, height), SILVER, METAL)]
        for i, (z0, z1, rgb) in enumerate(accents):
            parts.append(lathe(prefix + 'Band%d' % i, [(radius + .0002, z0), (radius + .0006, z0 + .001), (radius + .0006, z1 - .001), (radius + .0002, z1)], rgb, GLOSS, 24))
        return parts

    out.append(export('SM_TP_Drink_OrangeSoda', can('O', .033, .122, (0.85, 0.30, 0.02),
                                                     [(.045, .075, (0.92, 0.90, 0.85)), (.055, .065, (0.10, 0.35, 0.08))])))
    # 'Şimşək' energy: slim navy can, silver band and a yellow bolt strip.
    energy = can('E', .0265, .155, (0.02, 0.04, 0.16), [(.030, .045, SILVER), (.110, .120, SILVER)])
    for i in range(3):
        bpy.ops.mesh.primitive_cube_add(size=1)
        bolt = bpy.context.object
        bolt.name = 'Bolt%d' % i
        place(bolt, (0, -.0268, .060 + i * .016), (0, math.radians(35 if i % 2 == 0 else -35), 0), (.006, .002, .022))
        energy.append(colored(bolt, (0.95, 0.75, 0.02), GLOSS))
    out.append(export('SM_TP_Drink_Energy', energy))

    # Snacks ----------------------------------------------------------------
    def bowl(prefix, rgb, surface, r=.055, h=.030):
        return lathe(prefix + 'Bowl', [(0, 0), (r * .45, 0), (r * .8, h * .4), (r, h), (r * .94, h), (r * .74, h * .4), (0, h * .15)], rgb, surface, 24)

    out.append(export('SM_TP_Snack_Semichka', [bowl('S', COPPER, METAL), blob('Seeds', .039, .022, (0, 0, .012), (0.07, 0.07, 0.07), .65, 7, 20)]))
    out.append(export('SM_TP_Snack_Nuts', [bowl('N', (0.20, 0.10, 0.04), MATTE), blob('Nuts', .039, .024, (0, 0, .012), (0.40, 0.21, 0.08), .55, 7, 20)]))
    plate = lathe('Plate', [(0, 0), (.040, 0), (.060, .008), (.057, .009), (.038, .003), (0, .003)], PORCELAIN, GLOSS, 24)
    cubes = []
    rng = random.Random(7)
    for i, (x, y) in enumerate([(-.020, -.015), (.005, -.022), (.022, .002), (-.010, .012), (.012, .022), (-.026, .010)]):
        rgb = (0.85, 0.35, 0.45) if i % 2 == 0 else (0.92, 0.88, 0.80)
        cubes.append(cube('Lokum%d' % i, (.018, .018, .015), (x, y, .011), rgb, MATTE, rng.random() * 1.5))
    out.append(export('SM_TP_Snack_Lokum', [plate] + cubes))
    sugar = [lathe('SugarBowl', [(0, 0), (.022, 0), (.034, .018), (.036, .034), (.032, .040), (0, .040)], BRASS, METAL, 24),
             lathe('SugarLid', [(0, .040), (.033, .040), (.026, .048), (.006, .052), (.007, .060), (0, .062)], BRASS, METAL, 24)]
    out.append(export('SM_TP_Snack_SugarBowl', sugar))

    # Hookahs: one silhouette, three finishes ------------------------------
    for key, metal, vase in (('Classic', BRASS, (0.06, 0.18, 0.12)), ('Copper', COPPER, (0.18, 0.05, 0.03)), ('Gold', GOLD, (0.03, 0.03, 0.06))):
        parts = [
            lathe('Vase', [(0, 0), (.060, 0), (.090, .060), (.095, .110), (.070, .180), (.030, .220), (.022, .240), (0, .240)], vase, GLOSS, 24),
            lathe('Stem', [(.026, .240), (.030, .250), (.016, .270), (.013, .520), (.022, .540), (.014, .560), (.012, .600), (0, .600)], metal, METAL, 16),
            lathe('Tray', [(0, .600), (.075, .600), (.080, .608), (.074, .610), (.020, .606), (0, .606)], metal, METAL, 24),
            lathe('HeadBowl', [(0, .606), (.020, .606), (.032, .640), (.034, .655), (0, .652)], (0.30, 0.12, 0.06), MATTE, 16),
            lathe('Coal', [(0, .652), (.030, .652), (.022, .662), (0, .664)], (0.05, 0.05, 0.05), MATTE, 12),
            lathe('Knob', [(.013, .40), (.024, .41), (.024, .43), (.013, .44)], metal, METAL, 16),
            tube('Hose', [(.014, 0, .42), (.11, .02, .44), (.18, .04, .30), (.17, .05, .12), (.12, .07, .04)], .009, (0.06, 0.05, 0.04), MATTE),
            lathe('Mouthpiece', [(0, 0), (.006, 0), (.009, .05), (.007, .07), (0, .07)], metal, METAL, 12),
        ]
        place(parts[-1], (.12, .07, .04), (math.radians(90), 0, 0))
        out.append(export('SM_TP_Hookah_' + key, parts))
    return out


reset_scene()
for obj in list(bpy.data.objects):
    bpy.data.objects.remove(obj)
results = build_all()
summary = EXPORTS / CATEGORY / 'table_props_manifest.json'
summary.write_text(json.dumps(results, indent=2) + '\n', encoding='utf-8')
print('TABLE_PROPS_DONE', len(results))
