"""Small opaque armudu tea service. 24-sided silhouettes, no translucent overdraw."""
import sys, math, json
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
from export_static_mesh import reset_scene, material, finish
reset_scene()
brass = material('M_V2_TeaBrass', (0.32, 0.19, 0.065))
glass = material('M_V2_TeaGlass', (0.16, 0.055, 0.016))
tea = material('M_V2_TeaLiquid', (0.035, 0.007, 0.002))

def lathe(name, profile, mat, segments=24):
    vertices, faces = [], []
    for radius, z in profile:
        for i in range(segments):
            angle = i * 2 * math.pi / segments
            vertices.append((radius * math.cos(angle), radius * math.sin(angle), z))
    for j in range(len(profile)-1):
        for i in range(segments):
            k = (i+1)%segments
            faces.append((j*segments+i,j*segments+k,(j+1)*segments+k,(j+1)*segments+i))
    data=bpy.data.meshes.new(name); data.from_pydata(vertices, [], faces); data.update()
    obj=bpy.data.objects.new(name,data); bpy.context.collection.objects.link(obj)
    data.materials.append(mat)
    for p in data.polygons: p.use_smooth=True
    return obj

parts=[
    lathe('Saucer',[(0,0),(0.018,0),(0.036,0.001),(0.040,0.005),(0.039,0.007),(0.026,0.003),(0,0.003)],brass),
    lathe('Armudu',[(0,0.004),(0.015,0.004),(0.023,0.012),(0.024,0.023),(0.018,0.042),(0.020,0.056),(0.026,0.070),(0.025,0.072),(0.023,0.069),(0.017,0.050),(0.018,0.038)],glass),
    lathe('TeaSurface',[(0,0.052),(0.018,0.052)],tea),
    lathe('GlassLip',[(0.025,0.069),(0.026,0.070),(0.025,0.072),(0.024,0.071)],brass),
]
finish('SM_V2_ArmuduTea', 'Props', parts, (0,0,0), (0.08,0.08,0.072))
