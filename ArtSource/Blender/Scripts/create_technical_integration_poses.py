"""Derivative arm-only pose cleanup; reuse the seated rig, meshes and subtle idles."""
from pathlib import Path
root=Path.cwd()
source=(root/'ArtSource/Blender/Scripts/create_table_clearance_animations.py').read_text()
source=source.replace("Characters/TableClearance'","Characters/TechnicalIntegration'")
source=source.replace('sign*(18+3*math.sin(t*4*math.pi)*movement),134.5,38+12*movement',
                      'sign*(15.5+3*math.sin(t*4*math.pi)*movement),133.8,34.5+12*movement')
source=source.replace('Vector((sign, .3, 0))','Vector((sign, -.55, 0))')
# Evaluate weighted arm/finger surfaces inside the actual table footprint.
# Rig-local values are centimetres; the source armature keeps its existing world-unit transform.
source=source.replace('lowest = 999','''lowest = 999
    surface_min = 999
    arm_indices = {}
    for obj in [o for o in scene.objects if o.type=='MESH']:
        groups={g.index for g in obj.vertex_groups if 'Toe' not in g.name and any(word in g.name for word in
            ('Upperarm','Forearm','Hand','Thumb','Index','Mid','Ring','Pinky'))}
        selected=[v.index for v in obj.data.vertices if sum(g.weight for g in v.groups if g.group in groups)>.2]
        if selected: arm_indices[obj.name]=selected''')
source=source.replace("for bone in arm.pose.bones:\n            bone.rotation_mode",'''if frame in {0,scene.frame_end//4,scene.frame_end//2,scene.frame_end*3//4,scene.frame_end}:
            deps=bpy.context.evaluated_depsgraph_get()
            for name,indices in arm_indices.items():
                obj=bpy.data.objects[name]
                evaluated=obj.evaluated_get(deps); mesh=evaluated.to_mesh()
                transform=arm.matrix_world.inverted()@obj.matrix_world
                for index in indices:
                    point=transform@mesh.vertices[index].co
                    if point.z>32 and abs(point.x)<53.76:
                        surface_min=min(surface_min,point.y-53)
                evaluated.to_mesh_clear()
        for bone in arm.pose.bones:
            bone.rotation_mode''')
source=source.replace("report.append({'clip':clip,'lowest_elbow_wrist_cm':lowest-53,'bones':len(arm.pose.bones)})",
                      "assert surface_min>=76.0, f'{clip}: arm surface intersects 76 cm table rim: {surface_min}'\n    report.append({'clip':clip,'lowest_elbow_wrist_cm':lowest-53,'sampled_surface_min_inside_table_cm':surface_min,'rim_top_cm':76.0,'bones':len(arm.pose.bones)})")
exec(compile(source,'table_clearance_derivative','exec'))
