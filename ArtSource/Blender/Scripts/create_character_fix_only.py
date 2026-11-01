"""Direct bounded edits of current Closure2 sources; no rig/animation rebuild."""
from pathlib import Path
import bpy, sys, json, hashlib, os
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from character_fix_only_hair import apply_young_hair
from character_fix_only_faces import apply_expression, edit_face_textures

ROOT = Path.cwd()
SOURCE = ROOT / 'ArtSource/Blender/Working/Characters/FinalP0Closure2'
TEXTURES = ROOT / 'ArtSource/Blender/Exports/Characters/FinalP0Closure2'
WORK = ROOT / 'ArtSource/Blender/Working/Characters/CharacterFixOnly'
OUT = ROOT / 'ArtSource/Blender/Exports/Characters/CharacterFixOnly'
SLOTS = ['M_Stage5_Skin', 'M_Stage5_Upper', 'M_Stage5_Lower', 'M_Stage5_Hair', 'M_Stage5_Eyes']

def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def rig_signature(arm):
    return digest({'world': [list(r) for r in arm.matrix_world], 'bones': [
        {'name': b.name, 'parent': b.parent.name if b.parent else None,
         'matrix': [list(r) for r in b.matrix_local], 'deform': b.use_deform}
        for b in arm.data.bones]})

def object_contract(obj):
    return {
        'vertices': len(obj.data.vertices), 'polygons': len(obj.data.polygons),
        'positions': digest([list(v.co) for v in obj.data.vertices]),
        'topology': digest([list(p.vertices) for p in obj.data.polygons]),
        'weights': digest([(v.index, [(g.group, g.weight) for g in v.groups]) for v in obj.data.vertices]),
        'groups': [g.name for g in obj.vertex_groups],
        'uv': digest([(l.name, [list(d.uv) for d in l.data]) for l in obj.data.uv_layers]),
        'colors': digest([(l.name, [list(d.color) for d in l.data]) for l in obj.data.color_attributes]),
        'slots': [m.name for m in obj.data.materials],
        'transform': digest([list(r) for r in obj.matrix_world]),
        'triangles': sum(len(p.vertices)-2 for p in obj.data.polygons)}

def export(path, arm):
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for obj in bpy.context.scene.objects:
        if obj.type == 'MESH': obj.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True,
        object_types={'ARMATURE','MESH'}, global_scale=1, apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', axis_forward='-Y', axis_up='Z',
        use_space_transform=True, bake_space_transform=False, add_leaf_bones=False,
        use_armature_deform_only=True, mesh_smooth_type='FACE', use_mesh_modifiers=True,
        use_triangles=True, bake_anim=False, embed_textures=False)

def main():
    WORK.mkdir(parents=True, exist_ok=True); OUT.mkdir(parents=True, exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    report = {'source': str(SOURCE), 'blender': bpy.app.version_string,
              'new_bones': 0, 'animations_changed': False, 'variants': []}
    for kind in ('Young','Mature','Elder'):
        for lod in (0,1):
            suffix = '_LOD1' if lod else ''
            name = f'SK_V2_Seated_{kind}{suffix}'
            source = SOURCE / (name+'.blend'); source_hash = sha(source)
            bpy.ops.wm.open_mainfile(filepath=str(source))
            arm = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
            rig = rig_signature(arm); assert len(arm.data.bones) == 101
            objects = {o.name: o for o in bpy.context.scene.objects if o.type == 'MESH'}
            before = {n: object_contract(o) for n,o in objects.items()}
            expression = apply_expression(objects['CC_Base_Body'], kind)
            body_mesh = objects['CC_Base_Body'].data
            if body_mesh.has_custom_normals:
                body_mesh.normals_split_custom_set([(0,0,0)] * len(body_mesh.loops))
            hair = apply_young_hair(objects['P0_Young_FittedHair'], objects['CC_Base_Body']) if kind == 'Young' else None
            texture_audit = edit_face_textures(objects['CC_Base_Body'], kind, TEXTURES, OUT) if lod == 0 else None
            after = {n: object_contract(o) for n,o in objects.items()}
            allowed_positions = {'CC_Base_Body'} | ({'P0_Young_FittedHair'} if kind == 'Young' else set())
            for n in objects:
                for key in before[n]:
                    if key == 'positions' and n in allowed_positions: continue
                    assert before[n][key] == after[n][key], (kind,lod,n,key)
            assert rig_signature(arm) == rig
            # Preserve current preview nodes while redirecting only changed atlases.
            for img in bpy.data.images:
                if img.source != 'FILE': continue
                dest = OUT / Path(bpy.path.abspath(img.filepath)).name
                if dest.is_file(): img.filepath = str(dest); img.reload()
            fbx = OUT / (name+'.fbx'); export(fbx, arm)
            bpy.ops.wm.save_as_mainfile(filepath=str(WORK/(name+'.blend')))
            assert sha(source) == source_hash
            entry = {'identity': kind, 'lod': lod, 'source_sha256': source_hash,
                'rig_rest_sha256': rig, 'bones': 101, 'weights_uv_colors_topology_exact': True,
                'protected_meshes_exact': True, 'triangles': sum(a['triangles'] for a in after.values()),
                'expression': expression, 'hair': hair, 'textures': texture_audit,
                'objects': after, 'fbx_sha256': sha(fbx)}
            report['variants'].append(entry)
            print('CHARACTER_FIX_VARIANT '+json.dumps({k:v for k,v in entry.items() if k!='objects'}))
    (OUT/'character_fix_manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print('CHARACTER_FIX_DCC_PASS')

if __name__ == '__main__': main()
