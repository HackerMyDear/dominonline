"""Contact sheet of the exported table props (Workbench, vertex colours).
Output: Saved/TableProps/table_props_preview.png"""
import bpy, math
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
SRC = ROOT / 'ArtSource/Blender/Exports/TableProps'
OUT = ROOT / 'Saved/TableProps'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete()
names = sorted(p.stem for p in SRC.glob('SM_TP_*.fbx'))
for i, name in enumerate(names):
    bpy.ops.import_scene.fbx(filepath=str(SRC / (name + '.fbx')))
    obj = bpy.context.selected_objects[0]
    scale = 0.45 if 'Hookah' in name else 1.0
    obj.scale = (obj.scale[0] * scale,) * 3
    obj.location = ((i % 5) * 0.22, -(i // 5) * 0.22, 0)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_WORKBENCH'
scene.display.shading.color_type = 'VERTEX'
scene.display.shading.light = 'STUDIO'
scene.display.shading.show_shadows = True
scene.render.resolution_x, scene.render.resolution_y = 1600, 1000
cam_data = bpy.data.cameras.new('Cam'); cam_data.type = 'ORTHO'; cam_data.ortho_scale = 1.2
cam = bpy.data.objects.new('Cam', cam_data); bpy.context.collection.objects.link(cam)
cam.location = (0.44, -1.4, 0.75); cam.rotation_euler = (math.radians(62), 0, 0)
scene.camera = cam
scene.render.filepath = str(OUT / 'table_props_preview.png')
bpy.ops.render.render(write_still=True)
print('PREVIEW_OK', scene.render.filepath, names)
