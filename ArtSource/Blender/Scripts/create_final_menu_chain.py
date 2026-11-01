"""Single static decorative chain for the front end, never an authoritative board."""
import sys,math
from pathlib import Path
sys.dont_write_bytecode=True;sys.path.insert(0,str(Path(__file__).resolve().parent))
import bpy
from export_static_mesh import reset_scene,material,finish
reset_scene()
ivory=material('M_V2_MenuIvory',(.69,.61,.46));ink=material('M_V2_MenuPips',(.004,.005,.004))
parts=[]
chain=[(0,1),(1,2),(2,3),(3,3),(3,6),(6,6),(6,2),(2,4),(4,4),(4,5)]
length=sum(.025 if a==b else .05 for a,b in chain)
cursor=-length/2
def cube(name,pos,size,mat,bevel=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=pos);o=bpy.context.object;o.name=name;o.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);o.data.materials.append(mat)
    if bevel:
        m=o.modifiers.new('Finished edge','BEVEL');m.width=bevel;m.segments=2
        bpy.ops.object.modifier_apply(modifier=m.name)
    parts.append(o);return o
def dots(n):
    if n==0:return []
    if n==1:return [(0,0)]
    if n==2:return [(-1,-1),(1,1)]
    if n==3:return [(-1,-1),(0,0),(1,1)]
    if n in (4,5):return [(-1,-1),(-1,1),(1,-1),(1,1)]+([(0,0)] if n==5 else [])
    return [(x,y) for x in (-1,1) for y in (-1,0,1)]
for i,(a,b) in enumerate(chain):
    double=a==b;step=.025 if double else .05;cx=cursor+step/2;cursor+=step
    yaw=math.pi/2 if double else 0
    body=cube('Tile'+str(i),(cx,0,.0045),(.05,.025,.009),ivory,.0012);body.rotation_euler.z=yaw
    def transformed(x,y):return (cx+x*math.cos(yaw)-y*math.sin(yaw),x*math.sin(yaw)+y*math.cos(yaw))
    divider=cube('Divider'+str(i),(cx,0,.00903),(.0005,.018,.00025),ink);divider.rotation_euler.z=yaw
    for half,n in enumerate((a,b)):
        for dx,dy in dots(n):
            x,y=transformed((-.0125 if half==0 else .0125)+dx*.006,dy*.006)
            bpy.ops.mesh.primitive_cylinder_add(vertices=8,radius=.00155,depth=.00035,location=(x,y,.00915))
            pip=bpy.context.object;pip.name='Pip';pip.data.materials.append(ink);parts.append(pip)
finish('SM_V2_MenuChain','Domino',parts,(0,0,0),(length,.05,.009325))
