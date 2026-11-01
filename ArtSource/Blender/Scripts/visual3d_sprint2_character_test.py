"""Blender acceptance check against actual authored geometry, not source text.
Usage: blender -b -t 2 --python this.py -- BASELINE|FINAL
"""
import bpy,sys,json
from pathlib import Path

ROOT=Path.cwd()
MODE=sys.argv[-1]
SUBDIR='FinalP0Closure2' if MODE=='BASELINE' else 'Visual3DSprint2'
REPORT=ROOT/'Saved/Visual3D_Sprint2'/('character-red.json' if MODE=='BASELINE' else 'character-green.json')
results=[]
for kind in ('Young','Mature','Elder'):
    path=ROOT/f'ArtSource/Blender/Working/Characters/{SUBDIR}/SK_V2_Seated_{kind}.blend'
    bpy.ops.wm.open_mainfile(filepath=str(path))
    body=bpy.data.objects['CC_Base_Body']
    keys=body.data.shape_keys
    required=('V3D_Think','V3D_Joy','V3D_Disappointed')
    missing=[name for name in required if not keys or name not in keys.key_blocks]
    accessories=[o for o in bpy.context.scene.objects if o.type=='MESH' and o.name.startswith('V3D_')]
    brows=[o for o in accessories if 'Brow' in o.name]
    moustache=[o for o in accessories if 'Moustache' in o.name]
    for obj in brows+moustache:
        assert all(p.normal.z>0 for p in obj.data.polygons),'Opaque face cards must face outwards: '+obj.name
    for obj in moustache:
        assert max(v.co.y for v in obj.data.vertices)<154.8,'Moustache must sit below the nose rim'
        assert all(min(obj.data.vertices[i].co.x for i in p.vertices)*max(obj.data.vertices[i].co.x for i in p.vertices)>0 for p in obj.data.polygons),'Moustache must leave the central philtrum open'
    changes={}
    if not missing:
        base=keys.key_blocks['Basis']
        for name in required:
            moved=[i for i,(a,b) in enumerate(zip(base.data,keys.key_blocks[name].data)) if (a.co-b.co).length>1e-5]
            assert moved and all(150<body.data.vertices[i].co.y<166 for i in moved),'Morph must change only the visible face'
            changes[name]=len(moved)
    results.append({'kind':kind,'missing_morphs':missing,'brow_meshes':len(brows),'moustache_meshes':len(moustache),
                    'facial_vertices_changed':changes,'path':str(path)})
REPORT.write_text(json.dumps(results,indent=2))
assert all(not r['missing_morphs'] and r['brow_meshes']==2 and r['moustache_meshes']==1 for r in results),str(results)
print('VISUAL3D_SPRINT2_CHARACTER_ACCEPTANCE_PASS')
