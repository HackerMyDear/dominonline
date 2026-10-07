"""Regenerate only LOD1 from the approved current character derivatives.

Keep the current face/eye source, cheap existing LOD1 clothing and exact current
hair/cap geometry. Protect facial loops and accessory-contact skin during body
reduction. No LOD0, skeleton, animation, Unreal package or source texture edit.
"""
from pathlib import Path
import hashlib
import json
import math
import sys

import bpy
from mathutils import Vector, kdtree
from mathutils.bvhtree import BVHTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_character_fix_only import export, object_contract, rig_signature

ROOT = Path.cwd()
APPROVED = ROOT/'ArtSource/Blender/Working/Characters/FacialExpressionFinal'
APPROVED_EXPORTS = ROOT/'ArtSource/Blender/Exports/Characters/FacialExpressionFinal'
OLD_LOD1 = ROOT/'ArtSource/Blender/Working/Characters/CharacterFixOnly'
OLD_EXPORTS = ROOT/'ArtSource/Blender/Exports/Characters/CharacterFixOnly'
WORK = ROOT/'ArtSource/Blender/Working/Characters/FinalLOD1'
OUT = ROOT/'ArtSource/Blender/Exports/Characters/FinalLOD1'
KINDS = ('Young', 'Mature', 'Elder')
CLOTHING = ('Pants_14249_Shape', 'TrendyLongSleevesShirt_v01_7902_Shape',
            'hnsshoes_6176_Shape', 'UnderarmCloth')
BODY_RATIO = .47
EXPECTED_RIG = 'c04e5b4fce63d520773f665e47988294d09ec332aa6827c553b9955d84b99ba3'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def mesh_snapshot(mesh):
    return ([v.co.copy() for v in mesh.vertices],
            [tuple(p.vertices) for p in mesh.polygons])


def tree_for(snapshot):
    return BVHTree.FromPolygons(*snapshot, all_triangles=False)


def smoother(x):
    x = min(1., max(0., x))
    return x*x*(3.-2.*x)


def front_priority(p):
    # Source mesh coordinates: +Y is up and +Z is face-forward. Every core
    # vertex has exactly weight1. The 1cm perimeter feathers toward the less
    # visible side/back head and lower neck instead of making a hard seam.
    return (smoother((p.y-145.8)/1.) * smoother((165.5-p.y)/1.) *
            smoother((8.4-abs(p.x))/1.) * smoother((p.z+1.5)/1.))


def core_face(p):
    return 146.8 <= p.y <= 164.5 and abs(p.x) <= 7.4 and p.z >= -.5


def core_weights(obj):
    names = {g.index: g.name for g in obj.vertex_groups}
    return [(v.co.copy(), {names[g.group]: g.weight for g in v.groups})
            for v in obj.data.vertices if core_face(v.co)]


def core_weight_audit(before, body):
    tree = kdtree.KDTree(len(body.data.vertices))
    for v in body.data.vertices:
        tree.insert(v.co, v.index)
    tree.balance()
    names = {g.index: g.name for g in body.vertex_groups}
    error = 0.
    for point, source in before:
        _, index, distance = tree.find(point)
        assert distance <= 1e-6
        target = {names[g.group]: g.weight for g in body.data.vertices[index].groups}
        error = max(error, max(abs(source.get(g, 0.)-target.get(g, 0.))
                               for g in set(source) | set(target)))
    assert error < 1e-6
    return dict(vertices_checked=len(before), max_core_skin_weight_error=error)


def contact_surface_audit(body, accessories, original, reduced):
    old_tree, new_tree = tree_for(original), tree_for(reduced)
    to_body = body.matrix_world.inverted()
    rows = {}
    for accessory in accessories:
        errors = []
        for v in accessory.data.vertices:
            point = to_body @ accessory.matrix_world @ v.co
            before = old_tree.find_nearest(point)[3]
            after = new_tree.find_nearest(point)[3]
            if before < .8:
                errors.append(abs(after-before))
        rows[accessory.name] = dict(contact_samples=len(errors),
                                   max_contact_gap_change_cm=max(errors, default=0.))
    return rows


def region_filters():
    return {
        'visible_face': lambda p: 148 < p.y < 164.5 and abs(p.x) < 7 and p.z > 0,
        'inner_eye_brow': lambda p: 158.5 < p.y < 163.1 and abs(p.x) < 4.6 and p.z > .7,
        'nose': lambda p: 153.7 < p.y < 159.8 and abs(p.x) < 1.6 and p.z > .8,
        'jaw': lambda p: 146.8 < p.y < 153 and abs(p.x) < 7 and p.z > -.5,
        'core': core_face,
    }


def surface_audit(approved, old, new):
    old_tree, new_tree, approved_tree = [tree_for(s) for s in (old, new, approved)]
    old_nearest, new_nearest = [kdtree.KDTree(len(s[0])) for s in (old, new)]
    for tree, snapshot in ((old_nearest, old), (new_nearest, new)):
        for i, p in enumerate(snapshot[0]):
            tree.insert(p, i)
        tree.balance()
    result = {}
    for name, select in region_filters().items():
        vertices = [p for p in approved[0] if select(p)]
        old_vertices = [p for p in old[0] if select(p)]
        new_vertices = [p for p in new[0] if select(p)]
        old_errors = sorted(old_tree.find_nearest(p)[3] for p in vertices)
        new_errors = sorted(new_tree.find_nearest(p)[3] for p in vertices)
        reverse = [approved_tree.find_nearest(p)[3] for p in new_vertices]
        result[name] = dict(approved_vertices=len(vertices), old_lod1_vertices=len(old_vertices),
            new_lod1_vertices=len(new_vertices),
            old_exact_retained_vertices=sum(old_nearest.find(p)[2] <= 1e-6 for p in vertices),
            new_exact_retained_vertices=sum(new_nearest.find(p)[2] <= 1e-6 for p in vertices),
            old_nearest_surface_max_cm=max(old_errors),
            old_nearest_surface_p95_cm=old_errors[int(.95*(len(old_errors)-1))],
            new_nearest_surface_max_cm=max(new_errors),
            new_nearest_surface_p95_cm=new_errors[int(.95*(len(new_errors)-1))],
            new_reverse_nearest_surface_max_cm=max(reverse, default=0.))
    assert result['core']['new_exact_retained_vertices'] == result['core']['approved_vertices'], result['core']
    assert result['core']['new_nearest_surface_max_cm'] < .025, result['core']
    return result


def material_remap(obj, approved_materials):
    for slot in obj.material_slots:
        original_name = slot.material.name.split('.')[0]
        assert original_name in approved_materials, (obj.name, original_name)
        slot.material = approved_materials[original_name]


def reuse_clothing(kind, arm, source_materials):
    # Load exact cheap clothing from the already current LOD1. This is only a
    # clothing source; body/eye/accessory geometry always comes from approvedLOD0.
    path = OLD_LOD1/f'SK_V2_Seated_{kind}_LOD1.blend'
    requested = CLOTHING + ('CC_Base_Body', 'CC_Base_Eye')
    with bpy.data.libraries.load(str(path), link=False) as (data_from, data_to):
        assert set(requested).issubset(data_from.objects)
        data_to.objects = list(requested)
    loaded = dict(zip(requested, data_to.objects))
    old_body = mesh_snapshot(loaded['CC_Base_Body'].data)
    old_eye = object_contract(loaded['CC_Base_Eye'])
    clothing = {}
    for name in CLOTHING:
        source = loaded[name]
        # Keep the approved object's exact transforms/parent/modifier rather
        # than remapping an appended object's float cached world transform.
        # Only its cheap current LOD1 mesh datablock is substituted in this
        # new working scene. Group orders already match the approved source.
        obj = bpy.data.objects[name]
        assert [g.name for g in source.vertex_groups] == [g.name for g in obj.vertex_groups]
        obj.data = source.data.copy()
        material_remap(obj, source_materials)
        clothing[name] = object_contract(obj)
    for name in requested:
        bpy.data.objects.remove(loaded[name], do_unlink=True)
    for obj in list(bpy.data.objects):
        if obj.type == 'ARMATURE' and obj != arm:
            bpy.data.objects.remove(obj, do_unlink=True)
    return clothing, old_body, old_eye


def accessory_tree(objects, body):
    vertices, polygons = [], []
    # Blender object-world transforms scale imported centimetres to metres;
    # measure contact in body-local centimetres, matching the facial mask.
    to_body = body.matrix_world.inverted()
    for obj in objects:
        offset = len(vertices)
        vertices.extend(to_body @ obj.matrix_world @ v.co for v in obj.data.vertices)
        polygons.extend(tuple(offset+i for i in p.vertices) for p in obj.data.polygons)
    return BVHTree.FromPolygons(vertices, polygons, all_triangles=False)


def reduce_body(body, accessories):
    original = mesh_snapshot(body.data)
    source_group_names = [g.name for g in body.vertex_groups]
    group = body.vertex_groups.new(name='LOD1_FacialPriority_Temporary')
    near_accessories = accessory_tree(accessories, body)
    core_count, accessory_contact_count = 0, 0
    for v in body.data.vertices:
        weight = front_priority(v.co)
        if core_face(v.co):
            weight = 1.
            core_count += 1
        if v.co.y > 146.:
            distance = near_accessories.find_nearest(v.co)[3]
            contact = 1.-smoother((distance-.35)/.45)
            if contact == 1.:
                accessory_contact_count += 1
            weight = max(weight, contact)
        group.add([v.index], weight, 'REPLACE')
    dec = body.modifiers.new('LOD1_FacialPriority', 'DECIMATE')
    dec.decimate_type = 'COLLAPSE'
    dec.ratio = BODY_RATIO
    dec.vertex_group = group.name
    dec.vertex_group_factor = 1000.
    # Empirically verified in Blender5.2.1: inverted weight1 protects the core.
    dec.invert_vertex_group = True
    dec.use_symmetry = False
    dec.use_collapse_triangulate = False
    bpy.context.view_layer.objects.active = body
    while list(body.modifiers).index(dec):
        bpy.ops.object.modifier_move_up(modifier=dec.name)
    bpy.ops.object.modifier_apply(modifier=dec.name)
    body.vertex_groups.remove(body.vertex_groups[group.name])
    assert [g.name for g in body.vertex_groups] == source_group_names
    if body.data.has_custom_normals:
        body.data.normals_split_custom_set([(0., 0., 0.)]*len(body.data.loops))
    for poly in body.data.polygons:
        poly.use_smooth = True
    body.data.update()
    return original, mesh_snapshot(body.data), dict(ratio=BODY_RATIO,
        priority_strength=1000., invert_group=True, exact_core_vertices=core_count,
        accessory_contact_vertices=accessory_contact_count,
        temporary_priority_group_removed=True, symmetry_disabled=True)


def mesh_contract(arm):
    meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    unweighted, max_weight_error, accessory_nonhead = 0, 0., 0
    for obj in meshes:
        names = {g.index: g.name for g in obj.vertex_groups}
        for v in obj.data.vertices:
            weights = [g.weight for g in v.groups if names[g.group] in arm.data.bones]
            unweighted += not bool(weights)
            if weights:
                max_weight_error = max(max_weight_error, abs(sum(weights)-1.))
            if obj.name.startswith('P0_'):
                accessory_nonhead += any(names[g.group] != 'CC_Base_Head' for g in v.groups)
    assert unweighted == 0 and max_weight_error < .005 and accessory_nonhead == 0
    return dict(unweighted_vertices=unweighted, max_weight_sum_error=max_weight_error,
                accessory_non_head_weight_vertices=accessory_nonhead)


def main():
    assert bpy.app.version_string.startswith('5.2.1'), bpy.app.version_string
    WORK.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(parents=True, exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    approved_manifest = json.loads((APPROVED_EXPORTS/'facial_expression_manifest.json').read_text())
    old_manifest = json.loads((OLD_EXPORTS/'character_fix_manifest.json').read_text())
    protected = {str(p): sha(p) for kind in KINDS for p in (
        APPROVED/f'SK_V2_Seated_{kind}.blend',
        APPROVED_EXPORTS/f'SK_V2_Seated_{kind}.fbx',
        OLD_LOD1/f'SK_V2_Seated_{kind}_LOD1.blend',
        OLD_EXPORTS/f'SK_V2_Seated_{kind}_LOD1.fbx')}
    report = dict(blender=bpy.app.version_string, source=str(APPROVED),
        clothing_source=str(OLD_LOD1), only_lod1_generated=True,
        lod0_files_changed=False, skeleton_animations_materials_unchanged=True,
        original_source_fingerprints=protected, variants=[])
    for kind in KINDS:
        path = APPROVED/f'SK_V2_Seated_{kind}.blend'
        bpy.ops.wm.open_mainfile(filepath=str(path))
        arm = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
        rig = rig_signature(arm)
        assert rig == EXPECTED_RIG and len(arm.data.bones) == 101
        objects = {o.name: o for o in bpy.context.scene.objects if o.type == 'MESH'}
        original = {name: object_contract(obj) for name, obj in objects.items()}
        reference = next(v for v in approved_manifest['variants'] if v['identity'] == kind)
        assert original == reference['objects'], (kind, 'Approved source contract mismatch')
        source_materials = {m.name: m for obj in objects.values() for m in obj.data.materials}
        clothing, old_body, old_eye = reuse_clothing(kind, arm, source_materials)
        old_reference = next(v for v in old_manifest['variants'] if v['identity'] == kind and v['lod'] == 1)
        for name, contract in clothing.items():
            expected = old_reference['objects'][name]
            assert contract == expected, (kind, name, 'Current LOD1 clothing mismatch',
                {key: (expected.get(key), contract.get(key)) for key in expected if expected[key] != contract.get(key)})
        body = objects['CC_Base_Body']
        accessories = [o for name, o in objects.items() if name.startswith('P0_')]
        approved_core_weights = core_weights(body)
        approved_body, new_body, policy = reduce_body(body, accessories)
        core_surface = surface_audit(approved_body, old_body, new_body)
        retained_weights = core_weight_audit(approved_core_weights, body)
        contact_surface = contact_surface_audit(body, accessories, approved_body, new_body)
        after = {o.name: object_contract(o) for o in bpy.context.scene.objects if o.type == 'MESH'}
        assert after['CC_Base_Eye'] == original['CC_Base_Eye'], (kind, 'Approved eyes changed')
        for obj in accessories:
            assert after[obj.name] == original[obj.name], (kind, 'Approved hair/cap changed')
        assert rig_signature(arm) == rig
        lod0_triangles = sum(d['triangles'] for d in original.values())
        lod1_triangles = sum(d['triangles'] for d in after.values())
        reduction = 100.*(1-lod1_triangles/lod0_triangles)
        assert 4800 <= after['CC_Base_Body']['triangles'] <= 5300
        assert lod1_triangles <= 17000, (kind, 'Existing mobile LOD1 triangle budget', lod1_triangles)
        assert 40. <= reduction <= 55., (kind, 'Meaningful LOD1 budget', reduction)
        weights = mesh_contract(arm)
        output = OUT/f'SK_V2_Seated_{kind}_LOD1.fbx'
        export(output, arm)
        bpy.ops.wm.save_as_mainfile(filepath=str(WORK/f'SK_V2_Seated_{kind}_LOD1.blend'))
        entry = dict(identity=kind, bones=101, rig_rest_sha256=rig,
            lod0_triangles=lod0_triangles, old_lod1_triangles=old_reference['triangles'],
            lod1_triangles=lod1_triangles, reduction_percent=reduction,
            approved_eye_geometry_uv_weights_exact=True,
            current_lod1_clothing_exact=True, approved_hair_cap_exact=True,
            accessory_nearest_surface_error_cm=0., facial_surface_audit=core_surface,
            retained_core_weights=retained_weights, accessory_contact_surface=contact_surface,
            body_reduction_policy=policy, weights=weights,
            objects=after, fbx=str(output.relative_to(ROOT)), fbx_sha256=sha(output))
        report['variants'].append(entry)
        print('FINAL_LOD1_VARIANT '+json.dumps({k: v for k, v in entry.items() if k != 'objects'}))
    assert {p: sha(Path(p)) for p in protected} == protected, 'Current approved source file changed'
    report['source_files_unchanged'] = True
    (OUT/'final_lod1_manifest.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print('FINAL_LOD1_DCC_PASS')


if __name__ == '__main__':
    main()
