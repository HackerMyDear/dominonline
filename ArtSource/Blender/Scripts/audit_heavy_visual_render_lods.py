"""Audit Unreal-exported rendered LODs after positional seam welding.

All exported input files remain read-only. A 0.01 mm positional tolerance merges
normal/UV section seams without bridging the separate shirt/skin surfaces.
"""
import bpy, bmesh, json
from pathlib import Path

ROOT = Path.cwd()
SOURCE = ROOT / 'Saved/Validation/HeavyVisualPass/RenderedPropLODs'
rows = []
for path in sorted(SOURCE.glob('*.fbx')):
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    bpy.ops.import_scene.fbx(filepath=str(path), use_anim=False)
    for obj in bpy.context.scene.objects:
        if obj.type != 'MESH':
            continue
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        bm.transform(obj.matrix_world)
        before = len(bm.verts)
        bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=.00001)
        row = {'asset_export': path.name, 'lod_object': obj.name,
            'exported_vertices': before, 'welded_vertices': len(bm.verts),
            'faces': len(bm.faces), 'boundary_edges': sum(e.is_boundary for e in bm.edges),
            'non_manifold_edges': sum(not e.is_manifold for e in bm.edges),
            'zero_area_faces': sum(f.calc_area() < 1e-14 for f in bm.faces),
            'weld_tolerance_m': .00001}
        rows.append(row)
        bm.free()
result = {'render_data_not_source': True, 'lods': rows,
          'all_closed': bool(rows) and all(not row['boundary_edges'] and not row['non_manifold_edges'] for row in rows)}
(SOURCE.parent / 'props_rendered_lod_topology.json').write_text(json.dumps(result, indent=2))
print('HEAVY_PROPS_RENDER_LOD_AUDIT', json.dumps(result))
