"""Reshape the current FinalP0Closure2 Young shell without rebuilding it.

Open SK_V2_Seated_Young.blend (or its current LOD1), then call
``apply_young_hair()``. No file is saved and no object is created or removed.
For the closest LOD correspondence, call on LOD0, copy the resulting local
coordinates, and pass them as ``canonical_coordinates`` on LOD1. The shared
silhouette stays exact; a root safety adjustment is bounded to 0.14 cm.
Existing weights, materials, UVs, vertex colours, topology and armature are
asserted unchanged. All coordinates are inherited rig-local centimetres.
"""
import hashlib
import json
import math

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

REVISION = "character_fix_only_young_hair_v2"
ROWS = 12
SEGMENTS = 64
STRIDE = SEGMENTS + 1
CROWN = (ROWS + 1) * STRIDE
CENTER = Vector((0.0, 162.0, -6.4))
_LOD0_COORDINATES = None


def _digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()


def _gauss(angle, center, width):
    distance = (angle - center + math.pi) % math.tau - math.pi
    return math.exp(-(distance / width) ** 2)


def _contract(hair):
    mesh = hair.data
    return {
        "topology": _digest([list(p.vertices) for p in mesh.polygons]),
        "weights": _digest([[(g.group, g.weight) for g in v.groups] for v in mesh.vertices]),
        "groups": [g.name for g in hair.vertex_groups],
        "uv": _digest([[layer.name, [list(d.uv) for d in layer.data]] for layer in mesh.uv_layers]),
        "colours": _digest([[layer.name, [list(d.color) for d in layer.data]] for layer in mesh.color_attributes]),
        "materials": [m.name for m in mesh.materials],
        "matrix": [list(row) for row in hair.matrix_world],
        "parent": hair.parent.name if hair.parent else None,
        "modifiers": [(m.name, m.type, m.object.name if m.type == "ARMATURE" and m.object else None) for m in hair.modifiers],
    }


class _Skull:
    def __init__(self, body):
        self.tree = BVHTree.FromPolygons(
            [v.co for v in body.data.vertices], [list(p.vertices) for p in body.data.polygons]
        )

    def project(self, angle, latitude):
        direction = Vector((math.cos(latitude) * math.cos(angle), math.sin(latitude),
                            math.cos(latitude) * math.sin(angle)))
        hit, normal, _, _ = self.tree.ray_cast(CENTER, direction, 30)
        if hit is None:
            raise RuntimeError("Current Young skull projection is missing")
        return hit, normal

    def clearance(self, point):
        hit, normal, _, _ = self.tree.ray_cast(CENTER, (point - CENTER).normalized(), 30)
        if hit is None:
            raise RuntimeError("Current Young hair clearance ray is missing")
        return (point - hit).dot(normal), normal


def _hairline(angle):
    front, back = max(0.0, math.sin(angle)), max(0.0, -math.sin(angle))
    # Less bowl-like temple coverage, with a restrained unequal front contour.
    temple = 1.45 * _gauss(angle, .18, .70) + .95 * _gauss(angle, 3.00, .65)
    edge = (.110 * math.sin(angle * 9) + .052 * math.sin(angle * 19 + .5)) * front
    return (160.5 + 4.25 * front - 2.70 * back + edge + temple
            - .85 * _gauss(angle, 1.94, .36) + .85 * _gauss(angle, .99, .20))


def _latitude(bottom):
    return math.asin(max(-.9, min(.9, (bottom - 162) / 9.6)))


def _point(skull, angle, t):
    front = max(0.0, math.sin(angle))
    low = _latitude(_hairline(angle))
    latitude = low + (math.pi / 2 - .025 - low) * t
    wave = max(0.0, math.sin(math.pi * t))
    sweep = .22 * wave * front
    hit, normal = skull.project(angle + sweep, latitude)
    # Old volume was applied across the whole frontal hemisphere. Short sides
    # and rear now lie close to the skull; volume lives in one swept forelock.
    forelock = _gauss(angle, 1.98 - .12 * t, .56)
    ridge = (.5 + .5 * math.cos(angle * 7 + t * 2.0)) ** 5
    clearance = .065 + .10 * t + (.105 + .055 * ridge) * wave ** .9
    clearance += .74 * forelock * wave ** 1.45
    clearance -= .32 * _gauss(angle, 1.10 - .24 * t, .18) * wave
    # Retain a sub-2 mm root/part envelope over coarse scalp triangles.
    # A mathematically positive vertex clearance alone does not protect the
    # interpolated shell face from cutting through a convex skull facet.
    point = hit + normal * max(.09 + .10 * wave, clearance)
    point.y += .52 * forelock * wave ** 1.6
    point.z += .14 * forelock * wave
    # A short side-part has a shallow, sloped upper plane. Merely reducing the
    # radial offset preserved the skull's circular dome in native portraits.
    # Raise the upper shoulder toward a plane, flatten the rear/part side and
    # leave one subdued forward crest; the head underneath remains unchanged.
    upper = max(0.0, min(1.0, (point.y - 169.8) / 1.6))
    upper = upper * upper * (3 - 2 * upper)
    plane = (171.72 - .045 * point.x - .020 * point.x ** 2
             + .050 * (point.z + 6.4) - .010 * (point.z + 6.4) ** 2)
    plane += .12 * math.exp(-((point.x + 2.4) / 1.9) ** 2) * max(0, min(1, (point.z + 5.5) / 4))
    point.y += (plane - point.y) * upper
    return point


def _fit_shell_faces(skull, hair, target):
    """Keep the exported triangles above the skull, including their interiors."""
    triangles = []
    for polygon in hair.data.polygons[:ROWS * SEGMENTS + SEGMENTS]:
        indices = list(polygon.vertices)
        triangles.extend((indices[0], indices[i], indices[i + 1])
                         for i in range(1, len(indices) - 1))
    weights = [(i / 4, j / 4, 1 - (i + j) / 4)
               for i in range(5) for j in range(5 - i)]
    maximum = 0.0
    for _ in range(4):
        pushes = {}
        minimum = 999.0
        for triangle in triangles:
            a, b, c = (target[index] for index in triangle)
            for wa, wb, wc in weights:
                point = a * wa + b * wb + c * wc
                clearance, normal = skull.clearance(point)
                minimum = min(minimum, clearance)
                if clearance >= .025:
                    continue
                amount = (.025 - clearance) * 1.1 + .008
                for index in triangle:
                    if index not in pushes or pushes[index].length < amount:
                        pushes[index] = normal * amount
        if not pushes:
            return maximum, minimum
        for index, push in pushes.items():
            target[index] += push
            maximum = max(maximum, push.length)
    # No intentionally hidden poke-through is allowed after the bounded repair.
    minimum = min(skull.clearance(target[a] * wa + target[b] * wb + target[c] * wc)[0]
                  for a, b, c in triangles for wa, wb, wc in weights)
    if minimum < -.005:
        raise RuntimeError("Young shell interpolated face intersects the current skull")
    return maximum, minimum


def apply_young_hair(hair=None, body=None, canonical_coordinates=None):
    """Edit only Young hair, return a small JSON-safe diagnostic dictionary.

    ``canonical_coordinates`` is an optional sequence of 990 local xyz triples
    from the edited LOD0 hair. It gives LOD1 the same shape. Use the current
    LOD1 body for bounded collision correction; no new LOD is generated here.
    """
    global _LOD0_COORDINATES
    is_lod1 = "_LOD1" in bpy.data.filepath
    if canonical_coordinates is None and is_lod1 and _LOD0_COORDINATES is not None:
        canonical_coordinates = _LOD0_COORDINATES
    body = body or bpy.data.objects.get("CC_Base_Body")
    hair = hair or bpy.data.objects.get("P0_Young_FittedHair")
    if body is None or hair is None or body.type != "MESH" or hair.type != "MESH":
        raise RuntimeError("Open the current FinalP0Closure2 Young source first")
    if len(hair.data.vertices) != 990 or len(hair.data.polygons) != 912:
        raise RuntimeError("Expected current Young single shell with eight fringe tips")
    if [m.name for m in hair.data.materials] != ["M_Stage5_Hair"]:
        raise RuntimeError("Current Young hair material contract differs")
    before_contract = _contract(hair)
    before = [v.co.copy() for v in hair.data.vertices]
    body_signature = _digest([list(v.co) for v in body.data.vertices])
    skull = _Skull(body)
    before_clearances = [skull.clearance(v)[0] for v in before]
    if canonical_coordinates is not None:
        if len(canonical_coordinates) != len(before):
            raise RuntimeError("Canonical Young hair vertex count differs")
        target = [Vector(p) for p in canonical_coordinates]
    else:
        target = list(before)
        for row in range(ROWS + 1):
            t = row / ROWS
            for col in range(STRIDE):
                target[row * STRIDE + col] = _point(skull, col / SEGMENTS * math.tau, t)
        target[CROWN] = sum(target[ROWS * STRIDE:CROWN], Vector()) / STRIDE
        # Keep the existing rooted micro tips attached to the revised edge.
        # Their cross-section and count are retained, with no overlapping locks.
        for lock in range(8):
            angle = .35 + lock / 7 * 2.42
            low = _latitude(_hairline(angle))
            start = CROWN + 1 + lock * 18
            for row in range(6):
                t = row / 5
                latitude = low - .045 + .05 * t
                a = angle + .035 * t
                width = .010 * math.sin(math.pi * (.10 + .86 * t))
                for lane in (-1, 0, 1):
                    hit, normal = skull.project(a + lane * width, latitude)
                    clearance = .075 + (.065 if lane == 0 else .015) * math.sin(math.pi * t)
                    target[start + row * 3 + lane + 1] = hit + normal * clearance
    correction = 0.0
    # For LOD0 retain the original 0.65 mm contact. For LOD1, protect against
    # a scalp facet crossing the shared shell without globally inflating it.
    minimum = .035
    for index, point in enumerate(target):
        clearance, normal = skull.clearance(point)
        if clearance < minimum:
            amount = minimum - clearance
            if canonical_coordinates is not None and amount > .14:
                raise RuntimeError("LOD1 Young skull requires excessive hair displacement")
            correction = max(correction, amount)
            target[index] = point + normal * amount
    face_correction, face_clearance = _fit_shell_faces(skull, hair, target)
    correction = max(correction, face_correction)
    if canonical_coordinates is not None and correction > .14:
        raise RuntimeError("LOD1 Young interpolated shell requires excessive displacement")
    changes = [(target[i] - before[i]).length for i in range(len(before))]
    # The stronger shortened temple contour remains a bounded local edit.
    if max(changes) > 2.0:
        raise RuntimeError("Young hair change exceeds bounded 2 cm silhouette edit")
    for vertex, point in zip(hair.data.vertices, target):
        vertex.co = point
    # Topology supplies smooth normals again after the geometric edit. UVs and
    # material bindings stay intact; the normal update adds no shader cost.
    for polygon in hair.data.polygons:
        polygon.use_smooth = True
    hair.data.update()
    if hair.data.has_custom_normals:
        hair.data.normals_split_custom_set([(0.0, 0.0, 0.0)] * len(hair.data.loops))
    assert _contract(hair) == before_contract, "Young protected hair attributes changed"
    assert _digest([list(v.co) for v in body.data.vertices]) == body_signature
    after_clearances = [skull.clearance(v.co)[0] for v in hair.data.vertices]
    if not is_lod1:
        _LOD0_COORDINATES = [list(v.co) for v in hair.data.vertices]
    return {
        "revision": REVISION,
        "changed_vertices": sum(d > 1e-6 for d in changes),
        "max_delta_cm": max(changes),
        "old_max_normal_clearance_cm": max(before_clearances),
        "new_max_normal_clearance_cm": max(after_clearances),
        "new_min_normal_clearance_cm": min(after_clearances),
        "old_crown_y_cm": max(v.y for v in before),
        "new_crown_y_cm": max(v.co.y for v in hair.data.vertices),
        "lod_contact_correction_cm": correction,
        "sampled_triangle_min_clearance_cm": face_clearance,
        "vertices": len(hair.data.vertices),
        "triangles": sum(len(p.vertices) - 2 for p in hair.data.polygons),
        "protected_contract_exact": True,
        "body_geometry_unchanged": True,
        "new_groom": False,
        "canonical_lod0_coordinates_used": canonical_coordinates is not None,
        "design": "short temple contour, shallow sloped side-part crown plane, localized forward crest and unequal diagonal fringe",
    }
