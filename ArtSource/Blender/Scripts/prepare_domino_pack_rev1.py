"""Normalize the downloaded domino pack without modifying its original files."""
import json
from pathlib import Path

import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / 'ArtSource/Fab/DominoPackRev1'
EXPORT = ROOT / 'ArtSource/Blender/Exports/Domino/PackRev1'
WORKING = ROOT / 'ArtSource/Blender/Working/Domino/PackRev1'
EXPORT.mkdir(parents=True, exist_ok=True)
WORKING.mkdir(parents=True, exist_ok=True)
bpy.context.preferences.filepaths.save_version = 0
bpy.data.use_autopack = False
reports = []

for left in range(7):
    for right in range(left, 7):
        name = f'SM_Domino_{left}{right}'
        bpy.ops.object.select_all(action='SELECT')
        bpy.ops.object.delete(use_global=False)
        bpy.ops.import_scene.fbx(filepath=str(SOURCE / 'MODELS/Individual Model Exports FBXs' / (name + '.fbx')))
        objects = [obj for obj in bpy.context.scene.objects if obj.type == 'MESH']
        if len(objects) != 1:
            raise RuntimeError(f'{name}: expected one complete authored mesh')
        obj = objects[0]
        obj.name = name
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        # Original front is -Y and long axis is Z. Low value is at +Z.
        # Two sign changes preserve winding: -Z -> X, X -> Y, -Y -> Z.
        for vertex in obj.data.vertices:
            x, y, z = vertex.co
            vertex.co = Vector((-z, x, -y))
        mins = Vector(tuple(min(v.co[i] for v in obj.data.vertices) for i in range(3)))
        maxs = Vector(tuple(max(v.co[i] for v in obj.data.vertices) for i in range(3)))
        center = (mins + maxs) * .5
        size = maxs - mins
        target = Vector((.05, .025, .009))
        for vertex in obj.data.vertices:
            vertex.co = Vector(tuple((vertex.co[i] - center[i]) * target[i] / size[i] for i in range(3)))
        obj.data.update()
        bpy.context.scene.unit_settings.system = 'METRIC'
        bpy.context.scene.unit_settings.scale_length = 1.0
        # Keep every source UV and pip. Repair only the external texture link.
        palette = bpy.data.images.load(str(SOURCE / 'TEXTURES/T_DominoPallete.png'), check_existing=True)
        for material in obj.data.materials:
            material.name = 'M_DominoPackPalette'
            for node in material.node_tree.nodes:
                if node.type == 'TEX_IMAGE' and node.image:
                    node.image = palette
        for image in list(bpy.data.images):
            if image != palette and image.users == 0:
                bpy.data.images.remove(image)
        # Dark connected islands verify the baked numbers and their X sides.
        uv = obj.data.uv_layers.active.data
        dark = [p for p in obj.data.polygons
                if sum(uv[i].uv.x for i in p.loop_indices) / len(p.loop_indices) > .5]
        adjacency = {}
        for polygon in dark:
            for vertex in polygon.vertices:
                adjacency.setdefault(vertex, set()).update(polygon.vertices)
        remaining = set(adjacency)
        centers = []
        while remaining:
            todo = [remaining.pop()]
            component = set(todo)
            while todo:
                for neighbor in adjacency[todo.pop()]:
                    if neighbor in remaining:
                        remaining.remove(neighbor)
                        component.add(neighbor)
                        todo.append(neighbor)
            centers.append(sum((obj.data.vertices[i].co for i in component), Vector()) / len(component))
        negative = sum(c.x < -.001 for c in centers)
        positive = sum(c.x > .001 for c in centers)
        if (negative, positive) != (left, right):
            raise RuntimeError(f'{name}: authored pip islands {(negative, positive)} expected {(left, right)}')
        bpy.ops.wm.save_as_mainfile(filepath=str(WORKING / (name + '.blend')))
        bpy.ops.export_scene.fbx(filepath=str(EXPORT / (name + '.fbx')), use_selection=True,
            object_types={'MESH'}, global_scale=1.0, apply_unit_scale=True,
            apply_scale_options='FBX_SCALE_UNITS', axis_forward='-Y', axis_up='Z',
            use_space_transform=True, bake_space_transform=False, use_mesh_modifiers=True,
            use_triangles=True, mesh_smooth_type='FACE', bake_anim=False,
            path_mode='AUTO', embed_textures=False)
        entry = {'mesh': name, 'dimensions_cm': [5, 2.5, .9], 'pivot': 'center',
                 'negative_x_pips': negative, 'positive_x_pips': positive,
                 'triangles': sum(len(p.vertices) - 2 for p in obj.data.polygons)}
        reports.append(entry)
        print('DOMINO_PACK_PREPARED ' + json.dumps(entry))
(EXPORT / 'manifest.json').write_text(json.dumps(reports, indent=2) + '\n', encoding='utf-8')
