"""Local expression and Mature follicle-edge edits to CURRENT Closure2 sources.

Root driver contract:
    apply_expression(body, kind) on each opened current LOD0/LOD1 blend;
    edit_face_textures(body, kind, current_texture_dir, derivative_dir) on LOD0.

No save, export, import, animation, skeleton, material, UV, weight, topology or
vertex-colour operation occurs here. All geometry fields use centimetre local
positions, identically for both LODs. The texture derivative starts exclusively
from current Closure2 PNGs and analytically removes their own prior overlays.
"""
from pathlib import Path
import hashlib
import json
import math

import bpy
import numpy as np
from mathutils import Vector
from mathutils.kdtree import KDTree

KINDS = ('Young', 'Mature', 'Elder')
EYE_TOP = {'Young': 161.7163543701172,
           'Mature': 161.49642944335938,
           'Elder': 161.364501953125}
UPPER_LID = {'Young': 160.57, 'Mature': 160.36, 'Elder': 160.23}
_ORIGINALS = {}
_FAIRING = {}


def _digest(value):
    return hashlib.sha256(json.dumps(value, separators=(',', ':')).encode()).hexdigest()


def _gauss(value, centre, width):
    return math.exp(-((value-centre)/width)**2)


def _smooth(value):
    value = np.clip(value, 0, 1)
    return value*value*(3-2*value)


def _contract(body):
    mesh = body.data
    return _digest({
        'weights': [[(g.group, g.weight) for g in v.groups] for v in mesh.vertices],
        'uv': [(u.name, [list(p.uv) for p in u.data]) for u in mesh.uv_layers],
        'topology': [list(p.vertices) for p in mesh.polygons],
        'materials': [m.name for m in mesh.materials],
        'colours': [(a.name, [list(d.color) for d in a.data])
                    for a in mesh.color_attributes],
    })


def _expression_delta(position, kind):
    """Compact fields: relaxed glabella/lids and neutral mouth, no skull edit."""
    x, y, z = position
    d = abs(x)
    lid = UPPER_LID[kind]
    # A compact support prevents even microscopic displacement of Elder's
    # cleaned upper forehead/hem and every skull, ear, neck and nose vertex.
    if not (151.4 < y < 163.45 and d < 6.1 and z > .60):
        return Vector((0, 0, 0))
    front = float(_smooth((z-.60)/.65))
    brow_support = float(_smooth((y-(lid+.02))/.32) *
                         _smooth((163.45-y)/.55))
    medial_guard = float(_smooth((d-.72)/.55))
    medial = (_gauss(d, 1.55, .98)*_gauss(y, lid+.53, .69)*
              brow_support*front*medial_guard)
    orbital = (_gauss(d, 3.05, 1.65)*_gauss(y, lid+.60, .74)*
               brow_support*front*medial_guard)
    # Relax the low medial brow and the projecting socket shelf which cast
    # the stern inner-eye wedge in the native portraits. Keep age-specific form.
    lift = {'Young': .27, 'Mature': .18, 'Elder': .18}[kind]
    relief = {'Young': .30, 'Mature': .32, 'Elder': .24}[kind]
    dy = lift*medial
    dz = -relief*(.78*medial+.60*orbital)
    # First native derivative retained the centre-axis pinched ridge because
    # the medial field was centred away from x0. Relax that ridge directly,
    # strictly above the nose bridge, leaving the cap/forehead chart untouched.
    glabella_guard = float(_smooth((y-161.55)/.35)*_smooth((163.45-y)/.55))
    glabella = _gauss(d, .25, .95)*_gauss(y, 162.05, .72)*glabella_guard*front
    dz -= {'Young': .18, 'Mature': .19, 'Elder': .19}[kind]*glabella
    dy += {'Young': .06, 'Mature': .035, 'Elder': .05}[kind]*glabella
    # Opening is confined to the existing upper rim. Neither eyeballs nor UVs
    # move, and the change is 0.8–1.2 mm rather than an expressive wide eye.
    rim = (_gauss(d, 3.05, 1.35)*_gauss(y, lid, .29)*front *
           float(_smooth((d-1.35)/.55)*_smooth((4.9-d)/.75)))
    dy += {'Young': .12, 'Mature': .085, 'Elder': .055}[kind]*rim
    # The mouth remains closed and nearly level. Remove a small inherited
    # downturn and compressed corner/cheek shelf, without lifting a smile.
    corner = _gauss(d, 2.48, .82)*_gauss(y, 153.44, .72)*front
    dy += {'Young': .18, 'Mature': .13, 'Elder': .08}[kind]*corner
    # Bring the depressed corner slightly forward, releasing the compressed
    # dark fold rather than deepening it with the first pass's retraction.
    dz += {'Young': .105, 'Mature': .065, 'Elder': .055}[kind]*corner
    dx = math.tanh(x)*{'Young': .065, 'Mature': .035, 'Elder': .025}[kind]*corner
    cheek = _gauss(d, 4.5, .88)*_gauss(y, 155.8, 1.25)*front
    dz -= {'Young': .065, 'Mature': .045, 'Elder': .015}[kind]*cheek
    # Preserve the Young narrower jaw and Mature broader jaw; only reduce a
    # projecting clench plane locally, never scale or homogenize the face.
    jaw = _gauss(d, 4.0, 1.0)*_gauss(y, 152.35, .65)*front
    dz -= {'Young': .055, 'Mature': .035, 'Elder': .0}[kind]*jaw
    # Low-amplitude left/right variation avoids a rigid mirrored pose.
    dy += (.012 if kind == 'Young' else .006 if kind == 'Mature' else 0)*math.tanh(x)*medial
    result = Vector((dx, dy, dz))
    limit = {'Young': .50, 'Mature': .35, 'Elder': .39}[kind]
    if result.length > limit:
        result = result.normalized()*limit
    return result


def _fairing_weight(position, kind):
    """Fair only the exposed brow hood, keeping the actual eye rim fixed."""
    if kind == 'Mature':
        return 0.0
    x, y, z = position
    d = abs(x)
    lid = UPPER_LID[kind]
    if not (lid+.21 < y < 163.40 and d < 5.1 and z > 1.05):
        return 0.0
    # The bridge remains the identity-preserving central fixed boundary. Its
    # upper connection participates only in the glabella, above y161.70.
    if d < .85 and y < 161.70:
        return 0.0
    width = float(_smooth((5.1-d)/.9))
    vertical = float(_smooth((y-(lid+.21))/.43)*_smooth((163.40-y)/.55))
    frontal = float(_smooth((z-1.05)/.5))
    return width*vertical*frontal


def _fair_existing_hood(body, original, kind):
    """Weighted Jacobi fairing, transferred from current LOD0 onto LOD1."""
    if kind == 'Mature':
        return {'method': 'Mature revision2 retained', 'changed_vertices': 0}
    mesh = body.data
    baseline = [v.co.copy() for v in mesh.vertices]
    weights = [_fairing_weight(p, kind) for p in original]
    key = (kind, len(mesh.vertices))
    # Both current lower-detail sources have <3000 body vertices. Root opens
    # each LOD0 before LOD1, so the same physical fairing field is reused rather
    # than deriving a second response from larger coarse triangles.
    is_lod1 = len(mesh.vertices) < 3000
    cache = _FAIRING.get(kind)
    if is_lod1 and cache:
        tree, deltas = cache
        for v, position, weight in zip(mesh.vertices, original, weights):
            if weight <= 0:
                continue
            hits = tree.find_n(position, 5)
            total = 0.0
            change = Vector()
            for _, index, distance in hits:
                value = 1/max(.12, distance)**3
                total += value
                change += deltas[index]*value
            v.co += change/total if total else Vector()
        method = 'same LOD0 fairing delta, 5-neighbour inverse-distance transfer'
    else:
        neighbours = [[] for _ in mesh.vertices]
        for edge in mesh.edges:
            a, b = edge.vertices
            length = (original[a]-original[b]).length
            value = 1/max(length, .12)
            neighbours[a].append((b, value))
            neighbours[b].append((a, value))
        for _ in range(14):
            positions = [v.co.copy() for v in mesh.vertices]
            for v, weight in zip(mesh.vertices, weights):
                links = neighbours[v.index]
                if weight <= 0 or not links:
                    continue
                average = sum((positions[i]*value for i, value in links), Vector())/sum(value for _, value in links)
                change = (average-positions[v.index])*.32*weight
                # Fair the depth ridge most strongly. Lower tangential motion
                # prevents a large UV/feature slide or identity homogenization.
                change.x *= .14
                change.y *= .28
                v.co += change
                offset = v.co-baseline[v.index]
                if offset.length > .42:
                    v.co = baseline[v.index]+offset.normalized()*.42
        # Mouth-corner depressions are released outwards only; never smooth the
        # lip aperture, or pull its hidden cavity into the visible skin.
        for _ in range(3):
            positions = [v.co.copy() for v in mesh.vertices]
            for v, position in zip(mesh.vertices, original):
                x, y, z = position
                if not (152.9 < y < 154.1 and 1.9 < abs(x) < 3.15 and z > 2.15):
                    continue
                links = neighbours[v.index]
                if not links:
                    continue
                average_z = sum(positions[i].z*value for i, value in links)/sum(value for _, value in links)
                w = _gauss(abs(x), 2.5, .55)*_gauss(y, 153.5, .48)
                v.co.z += min(.035, max(0, average_z-v.co.z)*.18*w)
        deltas = [v.co-p for v, p in zip(mesh.vertices, baseline)]
        tree = KDTree(len(original))
        for i, position in enumerate(original):
            tree.insert(position, i)
        tree.balance()
        _FAIRING[kind] = (tree, deltas)
        method = '14 compact weighted Jacobi hood passes, fixed eye rims/bridge/upper forehead'
    lengths = []
    for v, position in zip(mesh.vertices, original):
        limit = .60 if kind == 'Young' else .52
        offset = v.co-position
        if offset.length > limit:
            v.co = position+offset.normalized()*limit
        lengths.append((v.co-baseline[v.index]).length)
    return {'method': method, 'changed_vertices': sum(v > 1e-6 for v in lengths),
            'max_added_delta_cm': max(lengths, default=0),
            'eye_rims_nose_bridge_upper_forehead_fixed_during_fairing': True}


def apply_expression(body, kind):
    """Apply once to an opened CURRENT body; no topology/normals rebuild."""
    assert kind in KINDS and body.type == 'MESH'
    assert body.name == 'CC_Base_Body'
    if body.get('CharacterFixOnlyExpressionApplied'):
        raise RuntimeError('Expression derivative already applied to this body')
    original = [v.co.copy() for v in body.data.vertices]
    _ORIGINALS[body.data.as_pointer()] = original
    before = _contract(body)
    for vertex, position in zip(body.data.vertices, original):
        delta = _expression_delta(position, kind)
        vertex.co = position+delta
    fairing = _fair_existing_hood(body, original, kind)
    lengths = [(v.co-p).length for v, p in zip(body.data.vertices, original)]
    body.data.update()
    # Root updates smooth imported normals after these final positions. This
    # module preserves the source normal structure outside the edited surface.
    assert _contract(body) == before, 'A protected body attribute changed'
    body['CharacterFixOnlyExpressionApplied'] = True
    return {
        'identity': kind,
        'basis': 'current FinalP0Closure2 LOD, position fields shared with LOD1',
        'revision': 3,
        'localized_fairing': fairing,
        'changed_vertices': sum(v > 1e-7 for v in lengths),
        'max_delta_cm': max(lengths, default=0),
        'brow': 'small medial lift and orbital shelf relief',
        'eyelid': 'bounded upper-rim opening; eyeball geometry unchanged',
        'mouth': 'small closed neutral corner relaxation',
        'cheek_jaw': 'local projection relief, age proportions retained',
        'uv_weights_colours_materials_topology_unchanged': True,
        'elder_forehead_above_163_45_cm_unchanged': True,
    }


def _pixels(path):
    image = bpy.data.images.load(str(path), check_existing=False)
    image.colorspace_settings.name = 'Non-Color'
    data = np.empty(image.size[0]*image.size[1]*4, dtype=np.float32)
    image.pixels.foreach_get(data)
    result = data.reshape(image.size[1], image.size[0], 4)
    bpy.data.images.remove(image)
    return result


def _write(path, data):
    height, width, _ = data.shape
    image = bpy.data.images.new(Path(path).stem, width=width, height=height, alpha=True)
    image.colorspace_settings.name = 'Non-Color'
    image.pixels.foreach_set(np.clip(data, 0, 1).astype(np.float32).ravel())
    image.filepath_raw = str(path)
    image.file_format = 'PNG'
    image.save()
    bpy.data.images.remove(image)


def _position_map(body, size):
    """Current unedited surface -> existing SkinAtlas chart, including padding."""
    mesh = body.data
    original = _ORIGINALS.get(mesh.as_pointer(), [v.co.copy() for v in mesh.vertices])
    mesh.calc_loop_triangles()
    uv = mesh.uv_layers['SkinAtlas']
    result = np.full((size, size, 3), np.nan, dtype=np.float32)
    front = np.full((size, size), -np.inf, dtype=np.float32)
    for tri in mesh.loop_triangles:
        coords = np.array([original[i][:] for i in tri.vertices], dtype=np.float32)
        if coords[:, 1].min() < 137 or np.max(np.abs(coords[:, 0])) > 13.5:
            continue
        points = np.array([uv.data[i].uv[:] for i in tri.loops], dtype=np.float32)
        if points.min() < 0 or points.max() > 1 or np.any(np.ptp(points, axis=0) > .5):
            continue
        points *= size
        lo = np.maximum(0, np.floor(points.min(axis=0)).astype(int))
        hi = np.minimum(size-1, np.ceil(points.max(axis=0)).astype(int))
        if np.any(hi < lo):
            continue
        a, b, c = points
        den = (b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
        if abs(den) < 1e-8:
            continue
        yy, xx = np.mgrid[lo[1]:hi[1]+1, lo[0]:hi[0]+1]
        px, py = xx+.5, yy+.5
        wa = ((b[1]-c[1])*(px-c[0])+(c[0]-b[0])*(py-c[1]))/den
        wb = ((c[1]-a[1])*(px-c[0])+(a[0]-c[0])*(py-c[1]))/den
        wc = 1-wa-wb
        inside = (wa >= -1e-5) & (wb >= -1e-5) & (wc >= -1e-5)
        xyz = wa[:, :, None]*coords[0]+wb[:, :, None]*coords[1]+wc[:, :, None]*coords[2]
        visible = inside & (xyz[:, :, 2] > front[yy, xx])
        result[yy[visible], xx[visible]] = xyz[visible]
        front[yy[visible], xx[visible]] = xyz[:, :, 2][visible]
    # Match the existing 4-texel chart gutter, preventing a mip seam at the UV
    # perimeter without repainting unrelated atlas islands or chart margins.
    for _ in range(4):
        valid = np.isfinite(result[:, :, 0])
        original = result.copy()
        for axis, direction in ((0, 1), (0, -1), (1, 1), (1, -1)):
            neighbour = np.roll(original, direction, axis=axis)
            use = (~valid) & np.isfinite(neighbour[:, :, 0])
            result[use] = neighbour[use]
    return result


def _brow_paint(x, y, z, valid, kind, relaxed=False):
    d = np.abs(x)
    top = EYE_TOP[kind]
    if relaxed:
        centre = top+.37+.12*np.exp(-((d-3.5)/1.6)**2)-.14*_smooth((d-4.2)/1.7)
        centre += .045*np.exp(-((d-1.7)/.8)**2)
        centre += (.022 if kind == 'Young' else .012)*np.sin(x*.72)
    else:
        centre = top+.33+.20*np.exp(-((d-3.5)/1.6)**2)-.20*_smooth((d-4.2)/1.7)
        centre += .035*np.sin(x*.72) if kind == 'Young' else .018*np.sin(x*.61)
    taper = _smooth((d-1.45)/.44)*_smooth((6.0-d)/.7)
    thickness = {'Young': .195, 'Mature': .210, 'Elder': .205}[kind]
    arc = np.exp(-((y-centre)/thickness)**2)*taper*valid*(z > 0)
    phase = x*63+(y-centre)*27+.4*np.sin(x*9)
    strands = .26+.74*np.clip(np.sin(phase)*.5+.5, 0, 1)**2
    strength = {'Young': .61, 'Mature': .55, 'Elder': .47}[kind]
    downy = .12*np.exp(-((y-centre)/(thickness*1.35))**2)*taper*valid*(z > 0)
    return np.clip(arc*strands*strength+downy, 0, .76)


def _mature_temple(albedo, x, y, z, valid):
    """Replace Closure2's plateau overlay with a tapered follicle distribution."""
    back = _smooth((-z-5)/6)
    side = _smooth((np.abs(x)-5.25)/1.2)
    rear = _smooth((-z-11)/2)
    front_temple = _smooth((z+.4)/3.5)
    old_upper = 164.2+.60*back-.70*front_temple+.16*np.sin(x*.85+z*.61)
    old_lower = 157.5-.70*back
    old_hair = np.maximum(side, rear)*_smooth((y-old_lower)/1)*_smooth((old_upper-y)/1.5)
    old_hair *= _smooth((3.1-z)/1.7)*valid
    grain = .83+.10*np.sin(x*24+y*31+z*13)**2+.07*np.sin(x*11-z*23)**2
    hair_colour = grain[:, :, None]*np.array((.23, .21, .185), dtype=np.float32)
    old_weight = old_hair*.57
    # This is inversion of the CURRENT overlay, never sampling an older skin.
    # max weight .57 makes the operation bounded and retains underlying skin.
    dermis = (albedo[:, :, :3]-hair_colour*old_weight[:, :, None])/(1-old_weight[:, :, None])
    # Top and front outlines fluctuate by low amplitude coherent tufts. Their
    # 2.8/3.0 cm ramps no longer become a broad solid panel above the ear.
    boundary = (163.95+.75*back-.50*front_temple +
                .24*np.sin(x*1.9+z*.72)+.13*np.sin(z*2.4-x*.65))
    upper_fade = _smooth((boundary-y)/2.8)
    front_fade = _smooth((.75-z)/3.0)
    side_fade = _smooth((np.abs(x)-5.30)/1.75)
    lower_fade = _smooth((y-(157.55-.70*back))/1.45)
    density = np.maximum(side_fade, rear)*upper_fade*front_fade*lower_fade*valid
    # Fine follicles reduce density at the edge with visible gaps. The interior
    # retains the .57 colour density, preserving the balding cut's identity.
    tuft = .72+.28*np.sin(x*17.3+y*13.7+z*9.4)**2
    strand = .60+.40*np.sin(x*49+y*37-z*15)**2
    edge = _smooth((density-.12)/.60)
    follicles = (tuft*strand)*(1-edge)+edge
    new_weight = np.clip(density*follicles*.57, 0, .57)
    result = dermis*(1-new_weight[:, :, None])+hair_colour*new_weight[:, :, None]
    region = (old_weight > 1e-5) | (new_weight > 1e-5)
    albedo[:, :, :3][region] = result[region]
    return {
        'root_cause': 'Closure2 skin-atlas hair density plateau with short upper/front falloff',
        'excluded_causes': 'single continuous skin mesh/material, alpha zero, no sharp or loose temple edges; wisps below upper boundary',
        'fix': 'invert current paint overlay, replace with asymmetric sparse follicles and 2.8 cm upper / 3.0 cm front density ramps',
        'density_preserved_interior': .57,
        'changed_pixels': int(region.sum()),
        'bald_crown_unchanged': bool(np.all(new_weight[(y > 166) & valid] == 0)),
        'material_normal_alpha_geometry_unchanged': True,
    }


def edit_face_textures(body, kind, current_texture_dir, derivative_dir):
    """Write changed albedo only; preserve current normal/eyes/response maps."""
    current_texture_dir, derivative_dir = Path(current_texture_dir), Path(derivative_dir)
    assert kind in KINDS and current_texture_dir.name == 'FinalP0Closure2'
    assert derivative_dir != current_texture_dir and derivative_dir.name == 'CharacterFixOnly'
    source = current_texture_dir/f'T_P0_{kind}_Skin.png'
    source_hash = hashlib.sha256(source.read_bytes()).hexdigest()
    albedo = _pixels(source)
    assert albedo.shape == (1024, 1024, 4)
    original = albedo.copy()
    xyz = _position_map(body, 1024)
    valid = np.isfinite(xyz[:, :, 0])
    x, y, z = [np.nan_to_num(xyz[:, :, i]) for i in range(3)]
    old_paint = _brow_paint(x, y, z, valid, kind)
    new_paint = _brow_paint(x, y, z, valid, kind, relaxed=True)
    factor = np.array((.43, .41, .38) if kind != 'Elder' else (.65, .63, .60), dtype=np.float32)
    # Undo the current thin brow fibre envelope then reapply a slightly flatter
    # arc, leaving lip/beard and the Elder cleaned forehead source intact.
    skin = albedo[:, :, :3]/(1-old_paint[:, :, None]*(1-factor))
    region = ((old_paint > 1e-6) | (new_paint > 1e-6)) & valid & (y < 163.45)
    adjusted = skin*(1-new_paint[:, :, None]*(1-factor))
    albedo[:, :, :3][region] = adjusted[region]
    temple = _mature_temple(albedo, x, y, z, valid) if kind == 'Mature' else None
    changed = np.max(np.abs(albedo-original), axis=2) > 1e-6
    assert np.array_equal(albedo[:, :, 3], original[:, :, 3])
    assert np.array_equal(albedo[y > 166], original[y > 166]), 'Upper forehead/crown changed'
    derivative_dir.mkdir(parents=True, exist_ok=True)
    output = derivative_dir/source.name
    _write(output, albedo)
    assert hashlib.sha256(source.read_bytes()).hexdigest() == source_hash
    return {
        'identity': kind, 'source': str(source), 'source_sha256': source_hash,
        'output': str(output), 'changed_pixels': int(changed.sum()),
        'brow_fix': 'current fibre paint shifted to flatter neutral arc; density and age colour retained',
        'mature_temple': temple,
        'texture_alpha_unchanged': True,
        'normal_texture_unchanged': True,
        'eye_texture_unchanged': True,
        'elder_cap_temple_upper_forehead_unchanged': kind == 'Elder',
        'current_source_unchanged': True,
    }
