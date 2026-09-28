"""Render the generated seated character derivative for a quick DCC validation."""

from pathlib import Path

import bpy
from mathutils import Vector


project = Path.cwd()
source = project / "ArtSource/Blender/Exports/Characters/Stage5/SK_V2_CartoonGameMan_Seated.fbx"
output = project / "ArtSource/Blender/Exports/Characters/Stage5/main_opponent_preview.png"

bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
bpy.ops.import_scene.fbx(filepath=str(source), use_anim=False)

# The runtime component offsets the 98 cm standing-origin hips down to the
# 45 cm chair cushion while retaining foot contact from the bent-leg pose.
for obj in bpy.context.scene.objects:
    if obj.type in {"MESH", "ARMATURE"}:
        obj.location.z -= 0.53

def cube(name, location, scale, color):
    bpy.ops.mesh.primitive_cube_add(location=location)
    obj = bpy.context.object
    obj.name = name
    obj.scale = scale
    mat = bpy.data.materials.new(name + "_Mat")
    mat.diffuse_color = color
    obj.data.materials.append(mat)
    return obj

cube("Seat", (0.0, 0.05, 0.425), (0.23, 0.23, 0.025), (0.12, 0.055, 0.03, 1.0))
cube("Back", (0.0, 0.26, 0.65), (0.23, 0.025, 0.25), (0.09, 0.035, 0.015, 1.0))
cube("Floor", (0.0, 0.0, -0.03), (2.0, 2.0, 0.03), (0.12, 0.12, 0.12, 1.0))

bpy.ops.object.light_add(type="AREA", location=(1.5, -2.0, 2.5))
bpy.context.object.data.energy = 900
bpy.context.object.data.shape = "DISK"
bpy.context.object.data.size = 3.0
bpy.ops.object.camera_add(location=(2.6, -4.1, 1.45))
camera = bpy.context.object
bpy.context.scene.camera = camera

def point_at(obj, point):
    obj.rotation_euler = (Vector(point) - obj.location).to_track_quat("-Z", "Y").to_euler()

point_at(camera, (0.0, 0.0, 0.8))
bpy.context.scene.render.engine = "BLENDER_EEVEE"
bpy.context.scene.render.resolution_x = 900
bpy.context.scene.render.resolution_y = 900
bpy.context.scene.render.resolution_percentage = 100
bpy.context.scene.render.image_settings.file_format = "PNG"
bpy.context.scene.render.filepath = str(output)
bpy.context.scene.world.color = (0.025, 0.025, 0.025)
bpy.ops.render.render(write_still=True)
print("STAGE5_PREVIEW " + str(output))
