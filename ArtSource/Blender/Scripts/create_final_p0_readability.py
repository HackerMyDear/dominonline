"""Small flat geometry pip: 24 sides, 92 triangles, no texture/mip dependency."""
import bpy, json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT/'ArtSource/Blender/Exports/FinalP0Closure/Domino'
WORK = ROOT/'ArtSource/Blender/Working/FinalP0Closure/Domino'
for folder in (OUT, WORK):
    folder.mkdir(parents=True, exist_ok=True)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = 1
bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=.5, depth=1, end_fill_type='NGON')
obj = bpy.context.object
obj.name = 'SM_V2_ReadablePipDisc'
mat = bpy.data.materials.new('M_V2_PipInk')
mat.diffuse_color = (.001, .001, .001, 1)
obj.data.materials.append(mat)
for face in obj.data.polygons:
    face.use_smooth = abs(face.normal.z) < .5
obj.data.uv_layers.active.name = 'UV0'
bpy.ops.wm.save_as_mainfile(filepath=str(WORK/(obj.name+'.blend')))
bpy.ops.export_scene.fbx(filepath=str(OUT/(obj.name+'.fbx')), use_selection=True,
    object_types={'MESH'}, global_scale=1, apply_unit_scale=True,
    apply_scale_options='FBX_SCALE_UNITS', axis_forward='-Y', axis_up='Z',
    use_space_transform=True, bake_space_transform=False, mesh_smooth_type='FACE',
    use_mesh_modifiers=True, use_triangles=True, add_leaf_bones=False,
    bake_anim=False, embed_textures=False)
obj.data.calc_loop_triangles()
report = {'name': obj.name, 'dimensions_m': list(obj.dimensions),
          'triangles': len(obj.data.loop_triangles), 'radial_segments': 24,
          'runtime_diameter_1_to_5_cm': .75, 'six_pip_diameter_xy_cm': [.58,.70], 'runtime_height_cm': .03,
          'baseline_pip_triangles': 92, 'baseline_six_diameter_xy_cm': [.50,.50],
          'six_pip_min_center_spacing_cm': .86,
          'six_pip_min_clearance_cm': .28,
          'values': 'unchanged', 'positions': 'six local row pitch .86 cm; half centers +/-1.29cm; other patterns unchanged', 'sampled_textures': 0}
(OUT/'manifest.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
print('FINAL_P0_READABILITY_GENERATE_PASS '+json.dumps(report))
