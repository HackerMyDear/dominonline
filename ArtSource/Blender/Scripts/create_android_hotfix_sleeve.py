"""Targeted owner-only sleeve derivative; originals and 101-bone rest rig untouched.

The source underarm cover stops before the right shirt cuff. Replace only that
partial underlayer with continuous cloth following the same skin deformation,
then remove skin triangles hidden by the long sleeves. Retained hand vertices,
weights and UVs are copied unchanged.
No animation is authored/exported. Both authored LODs receive the same fix.
"""
import bpy, bmesh, hashlib, json, sys
from pathlib import Path
from mathutils import Vector
sys.dont_write_bytecode = True
ROOT = Path.cwd()
OUT = ROOT/'ArtSource/Blender/Exports/AndroidHotfix/Sleeve'
WORK = ROOT/'ArtSource/Blender/Working/AndroidHotfix/Sleeve'
EVIDENCE = ROOT/'Saved/AndroidTestBuild/Hotfix/Sleeve'
for path in (OUT, WORK, EVIDENCE): path.mkdir(parents=True, exist_ok=True)
report={'purpose':'Only local owner arms. Source skin-cloth overlap and short underarm shell; no animation or material changes.', 'lods':[]}

def fingerprint(obj):
    return hashlib.sha256(repr(([(tuple(v.co),tuple((g.group,g.weight) for g in v.groups)) for v in obj.data.vertices],
        [(tuple(p.vertices),p.material_index) for p in obj.data.polygons],
        [[tuple(d.uv) for d in uv.data] for uv in obj.data.uv_layers])).encode()).hexdigest()

def topology(obj):
    bm=bmesh.new();bm.from_mesh(obj.data)
    r={'vertices':len(bm.verts),'triangles':sum(len(f.verts)-2 for f in bm.faces),
        'boundary_edges':sum(e.is_boundary for e in bm.edges),
        'non_manifold_edges':sum(not e.is_manifold for e in bm.edges),
        'zero_area_faces':sum(f.calc_area()<1e-10 for f in bm.faces)}
    bm.free();return r

def close_skin(obj):
    bm=bmesh.new();bm.from_mesh(obj.data)
    deform=bm.verts.layers.deform.active
    color=bm.loops.layers.float_color.get('IdentityColor')
    uv_layers=list(bm.loops.layers.uv.values())
    values={v:{'weights':dict(v[deform]),'color':v.link_loops[0][color].copy() if color else None,
        'uvs':[v.link_loops[0][uv].uv.copy() for uv in uv_layers]} for v in bm.verts}
    remaining={e for e in bm.edges if e.is_boundary};caps=[]
    while remaining:
        first=remaining.pop();ring=[first.verts[0],first.verts[1]]
        while ring[-1]!=ring[0]:
            edges=[e for e in ring[-1].link_edges if e in remaining]
            if len(edges)!=1:raise RuntimeError('Branched wrist cut')
            e=edges[0];remaining.remove(e);ring.append(e.other_vert(ring[-1]))
        ring.pop();center=bm.verts.new(sum((v.co for v in ring),Vector())/len(ring))
        for group in {g for v in ring for g in values[v]['weights']}:
            center[deform][group]=sum(values[v]['weights'].get(group,0) for v in ring)/len(ring)
        values[center]={'weights':dict(center[deform]),'color':sum((values[v]['color'] for v in ring),Vector((0,0,0,0)))/len(ring) if color else None,
            'uvs':[sum((values[v]['uvs'][i] for v in ring),Vector((0,0)))/len(ring) for i in range(len(uv_layers))]}
        for i,v in enumerate(ring):
            f=bm.faces.new((v,ring[(i+1)%len(ring)],center));f.material_index=0;f.smooth=False
            for loop in f.loops:
                if color:loop[color]=values[loop.vert]['color']
                for j,uv in enumerate(uv_layers):loop[uv].uv=values[loop.vert]['uvs'][j]
            caps.append(f)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(obj.data);bm.free();obj.data.update()
    return len(caps)

for lod in (0,1):
    source=ROOT/('ArtSource/Blender/Working/HeavyVisualPass/SK_Ref_ShuffleArms'+('_LOD1' if lod else '')+'.blend')
    source_sha=hashlib.sha256(source.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(source));bpy.context.preferences.filepaths.save_version=0
    arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE');arm.animation_data_clear()
    rest={b.name:[list(r) for r in b.matrix_local] for b in arm.data.bones}
    assert len(rest)==101
    body=bpy.data.objects['CC_Base_Body'];old_cover=bpy.data.objects['UnderarmCloth']
    shirt=bpy.data.objects['TrendyLongSleevesShirt_v01_7902_Shape'];shirt_before=fingerprint(shirt)
    before={o.name:topology(o) for o in (body,old_cover,shirt)}
    cloth_material=old_cover.data.materials[0]
    bpy.data.objects.remove(old_cover,do_unlink=True)
    cover=body.copy();cover.data=body.data.copy();cover.name='UnderarmCloth';bpy.context.collection.objects.link(cover)
    cover.data.materials.clear();cover.data.materials.append(cloth_material)
    for p in cover.data.polygons:p.material_index=0
    transform=arm.matrix_world.inverted()@cover.matrix_world
    covered=set()
    for v in cover.data.vertices:
        p=transform@v.co;side='L' if p.x>0 else 'R'
        elbow=arm.data.bones[f'CC_Base_{side}_Forearm'].head_local
        axis=arm.data.bones[f'CC_Base_{side}_Hand'].head_local-elbow
        if (p-elbow).dot(axis)/axis.length_squared<1.01:covered.add(v.index)
    # The same .42 cm offset used by the source partial underarm cloth. The
    # body weights make this closed underlayer follow the skin through the
    # approved poses without changing the outer shirt or its original weights.
    for v in cover.data.vertices:v.co+=v.normal*.42
    bm=bmesh.new();bm.from_mesh(cover.data);bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm,geom=[f for f in bm.faces if not all(v.index in covered for v in f.verts)],context='FACES')
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    bm.to_mesh(cover.data);bm.free();cover.data.update();cloth_caps=close_skin(cover)
    body_transform=arm.matrix_world.inverted()@body.matrix_world
    original_vertices={tuple(v.co):tuple((g.group,g.weight) for g in v.groups) for v in body.data.vertices}
    def face_uvs(mesh):
        return {tuple(tuple(mesh.vertices[vi].co) for vi in p.vertices):
            tuple(tuple(tuple(uv.data[li].uv) for li in p.loop_indices) for uv in mesh.uv_layers) for p in mesh.polygons}
    original_uvs=face_uvs(body.data)
    keep=set()
    for v in body.data.vertices:
        p=body_transform@v.co;side='L' if p.x>0 else 'R'
        elbow=arm.data.bones[f'CC_Base_{side}_Forearm'].head_local;axis=arm.data.bones[f'CC_Base_{side}_Hand'].head_local-elbow
        if (p-elbow).dot(axis)/axis.length_squared>=.98:keep.add(v.index)
    bm=bmesh.new();bm.from_mesh(body.data);bm.verts.ensure_lookup_table()
    faces=[f for f in bm.faces if not all(v.index in keep for v in f.verts)]
    removed=len(faces);bmesh.ops.delete(bm,geom=faces,context='FACES')
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    bm.to_mesh(body.data);bm.free();body.data.update()
    for v in body.data.vertices:
        assert tuple((g.group,g.weight) for g in v.groups)==original_vertices[tuple(v.co)], 'Retained hand weights changed'
    assert all(original_uvs[key]==uvs for key,uvs in face_uvs(body.data).items()), 'Retained hand UVs changed'
    retained=len(body.data.vertices);new_caps=close_skin(body)
    assert fingerprint(shirt)==shirt_before, 'Original shirt cuff/sleeve changed'
    assert rest=={b.name:[list(r) for r in b.matrix_local] for b in arm.data.bones},'Skeleton changed'
    after={o.name:topology(o) for o in (body,cover,shirt)}
    assert all(not r['boundary_edges'] and not r['non_manifold_edges'] and not r['zero_area_faces'] for r in after.values())
    bpy.ops.object.select_all(action='DESELECT');arm.select_set(True)
    for o in bpy.context.scene.objects:
        if o.type=='MESH':o.select_set(True)
    bpy.context.view_layer.objects.active=arm
    name='SK_AH_OwnerArms'+('_LOD1' if lod else '')
    bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,object_types={'ARMATURE','MESH'},
        global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',
        use_space_transform=True,bake_space_transform=False,add_leaf_bones=False,use_armature_deform_only=True,
        mesh_smooth_type='FACE',use_mesh_modifiers=True,use_triangles=True,bake_anim=False,embed_textures=False)
    bpy.ops.wm.save_as_mainfile(filepath=str(WORK/(name+'.blend')))
    assert hashlib.sha256(source.read_bytes()).hexdigest()==source_sha
    report['lods'].append({'lod':lod,'source':str(source),'source_sha256':source_sha,'before':before,'after':after,
        'continuous_underlayer':{'offset_cm':.42,'ends_before_forearm_parameter':1.01,'skin_retained_from_forearm_parameter':.98,'wrist_cap_triangles':cloth_caps,'weights':'Original skin weights; matched deformation'},'hidden_skin_faces_removed':removed,'unchanged_retained_hand_vertices':retained,
        'closed_wrist_cap_triangles':new_caps,'bones':101,'shirt_geometry_weights_uvs_unchanged':True,
        'retained_hand_positions_weights_unchanged':True,'retained_hand_uvs_unchanged':True,'animations_exported':False})
(OUT/'sleeve_manifest.json').write_text(json.dumps(report,indent=2)+'\n')
(EVIDENCE/'SleeveGeneratorValidation.json').write_text(json.dumps(report,indent=2)+'\n')
print('ANDROID_HOTFIX_SLEEVE_SOURCE_PASS',json.dumps(report))
