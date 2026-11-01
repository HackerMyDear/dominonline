"""Read-only DCC topology audit for the heavy visual pass."""
import bpy, bmesh, json
from pathlib import Path
from mathutils import Vector

ROOT = Path.cwd()
OUT = ROOT / 'Saved/Validation/HeavyVisualPass'
OUT.mkdir(parents=True, exist_ok=True)
rows = []
for relative in (
    'ArtSource/Blender/Working/Furniture/SM_V2_CafeChair_A.blend',
    'ArtSource/Blender/Working/ReferencePolish/SM_Ref_ArmuduTea.blend',
    'ArtSource/Blender/Working/Characters/ReferencePolish/SK_Ref_ShuffleArms.blend',
):
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / relative))
    for obj in bpy.context.scene.objects:
        if obj.type != 'MESH':
            continue
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        boundaries = [e for e in bm.edges if e.is_boundary]
        remaining = set(boundaries)
        loops = []
        while remaining:
            pending = [remaining.pop()]
            component = set(pending)
            while pending:
                edge = pending.pop()
                for vert in edge.verts:
                    for linked in vert.link_edges:
                        if linked in remaining:
                            remaining.remove(linked)
                            component.add(linked)
                            pending.append(linked)
            verts = {v for e in component for v in e.verts}
            center = sum((v.co for v in verts), Vector()) / len(verts)
            loops.append({'edges': len(component), 'center': list(center),
                          'min': [min(v.co[i] for e in component for v in e.verts) for i in range(3)],
                          'max': [max(v.co[i] for e in component for v in e.verts) for i in range(3)]})
        bm.calc_loop_triangles()
        rows.append({'source': relative, 'object': obj.name, 'vertices': len(bm.verts),
                     'faces': len(bm.faces), 'boundary_edges': len(boundaries),
                     'non_manifold_edges': sum(not e.is_manifold for e in bm.edges),
                     'zero_area_faces': sum(f.calc_area() < 1e-10 for f in bm.faces),
                     'loops': loops})
        bm.free()
(OUT / 'props_topology_before.json').write_text(json.dumps(rows, indent=2))
print('HEAVY_PROPS_AUDIT', json.dumps(rows))
