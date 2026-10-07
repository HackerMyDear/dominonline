"""Face/eye-only Closure2 derivative for the original 101-bone seated rig.

Integration: import this module, then apply_face(body, eye, kind, ROOT, OUT)
on a pristine FinalMax LOD0 before authoring new hair and generating LOD1.
This module never saves a blend/FBX or touches an animation, rig or material.
The returned per-kind normal must be imported as a normal map, using UV1 and
restrained strength .08. Eye material: opaque, roughness .20, specular .38.
"""
from pathlib import Path
import hashlib,json,math
import bpy
import numpy as np
from mathutils import Vector

KINDS=('Young','Mature','Elder')

def _sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def _signature(value):
    return hashlib.sha256(json.dumps(value,separators=(',',':')).encode()).hexdigest()

def _pixels(path):
    image=bpy.data.images.load(str(path),check_existing=False)
    # Work in the PNG's stored channels; this avoids a second sRGB correction
    # when deriving an already colour-corrected previous atlas.
    image.colorspace_settings.name='Non-Color'
    data=np.empty(image.size[0]*image.size[1]*4,dtype=np.float32)
    image.pixels.foreach_get(data)
    result=data.reshape(image.size[1],image.size[0],4)
    bpy.data.images.remove(image)
    return result

def _write(path,data):
    height,width,_=data.shape
    image=bpy.data.images.new(Path(path).stem,width=width,height=height,alpha=True)
    image.colorspace_settings.name='Non-Color'
    image.pixels.foreach_set(np.clip(data,0,1).astype(np.float32).ravel())
    image.filepath_raw=str(path);image.file_format='PNG';image.save()
    bpy.data.images.remove(image)

def _smooth(value):
    value=np.clip(value,0,1)
    return value*value*(3-2*value)

def _gauss(value,centre,width):
    return math.exp(-((value-centre)/width)**2)

def _uv_signature(mesh):
    return _signature([(u.name,[list(p.uv) for p in u.data]) for u in mesh.uv_layers])

def _weights(body):
    return _signature([[(g.group,g.weight) for g in v.groups] for v in body.data.vertices])

def _position_map(body,size=1024):
    """Raster only the actual head/neck chart; most forward surface wins overlaps."""
    mesh=body.data;mesh.calc_loop_triangles();uv=mesh.uv_layers['SkinAtlas']
    result=np.full((size,size,3),np.nan,dtype=np.float32)
    front=np.full((size,size),-np.inf,dtype=np.float32)
    for tri in mesh.loop_triangles:
        coords=np.array([mesh.vertices[i].co[:] for i in tri.vertices],dtype=np.float32)
        if coords[:,1].min()<137 or np.max(np.abs(coords[:,0]))>13.5:
            continue
        points=np.array([uv.data[i].uv[:] for i in tri.loops],dtype=np.float32)
        # Under-collar source charts outside this atlas use vertex colour in
        # Unreal. Wrapping them here would overwrite unrelated head UV islands.
        # Clean their neck alpha separately rather than inventing atlas coverage.
        if points.min()<0 or points.max()>1:continue
        if np.ptp(points[:,0])>.5 or np.ptp(points[:,1])>.5:
            continue
        points*=size
        lo=np.maximum(0,np.floor(points.min(axis=0)).astype(int))
        hi=np.minimum(size-1,np.ceil(points.max(axis=0)).astype(int))
        if np.any(hi<lo):continue
        a,b,c=points
        den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
        if abs(den)<1e-8:continue
        yy,xx=np.mgrid[lo[1]:hi[1]+1,lo[0]:hi[0]+1]
        px,py=xx+.5,yy+.5
        wa=((b[1]-c[1])*(px-c[0])+(c[0]-b[0])*(py-c[1]))/den
        wb=((c[1]-a[1])*(px-c[0])+(a[0]-c[0])*(py-c[1]))/den
        wc=1-wa-wb
        inside=(wa>=-1e-5)&(wb>=-1e-5)&(wc>=-1e-5)
        xyz=wa[:,:,None]*coords[0]+wb[:,:,None]*coords[1]+wc[:,:,None]*coords[2]
        visible=inside&(xyz[:,:,2]>front[yy,xx])
        result[yy[visible],xx[visible]]=xyz[visible]
        front[yy[visible],xx[visible]]=xyz[:,:,2][visible]
    for _ in range(4):
        valid=np.isfinite(result[:,:,0]);original=result.copy()
        for axis,direction in ((0,1),(0,-1),(1,1),(1,-1)):
            neighbour=np.roll(original,direction,axis=axis)
            use=(~valid)&np.isfinite(neighbour[:,:,0]);result[use]=neighbour[use]
    return result

def _relax_geometry(body,eye):
    mesh=body.data;original=[v.co.copy() for v in mesh.vertices]
    neighbours=[set() for _ in mesh.vertices]
    for edge in mesh.edges:
        a,b=edge.vertices;neighbours[a].add(b);neighbours[b].add(a)
    eye_top=max(v.co.y for v in eye.data.vertices)
    # Native unlit capture proved the residual neck marks are lighting-side.
    # Relax only the exposed front neck's small inherited surface folds; keep
    # its border, chin, collar, eyes, rig and every skin-weight assignment.
    for _ in range(12):
        positions=[v.co.copy() for v in mesh.vertices]
        for v in mesh.vertices:
            x,y,z=positions[v.index]
            if not (137.0<y<150.0 and abs(x)<5.4 and z>-4.5):continue
            weight=.46*_gauss(y,145.5,3.0)*_gauss(x,0,3.7)
            linked=neighbours[v.index]
            if linked:
                average=sum((positions[i] for i in linked),Vector())/len(linked)
                v.co+=(average-v.co)*weight
    # Flatten the inherited peaked brow ridge while keeping all eyelid rims,
    # nose, eye socket boundaries and body weights at their original locations.
    for _ in range(14):
        positions=[v.co.copy() for v in mesh.vertices]
        for v in mesh.vertices:
            x,y,z=positions[v.index]
            if not (eye_top+.12<y<165.0 and .8<abs(x)<6.4 and z>.15):continue
            strength=.34*_gauss(y,eye_top+.95,1.35)*_gauss(abs(x),3.2,2.9)
            linked=neighbours[v.index]
            if linked:
                average=sum((positions[i] for i in linked),Vector())/len(linked)
                v.co+=(average-v.co)*strength
    for v in mesh.vertices:
        x,y,z=original[v.index]
        if eye_top+.15<y<165.0 and abs(x)<6.5 and z>.10:
            medial=_gauss(abs(x),1.65,1.35)*_gauss(y,eye_top+.9,.85)
            ridge=_gauss(abs(x),3.15,2.0)*_gauss(y,eye_top+.85,1.25)
            v.co.y+=.16*medial
            v.co.z-=.27*ridge+.15*medial
        # A restrained neutral mouth corner; no smile or change of identity.
        if 151.5<y<155.3 and z>1.0:
            v.co.y+=.40*_gauss(abs(x),2.55,1.12)*_gauss(y,153.70,.92)
        change=v.co-original[v.index]
        if change.length>.65:v.co=original[v.index]+change.normalized()*.65
    mesh.update()
    for polygon in mesh.polygons:polygon.use_smooth=True
    mesh.normals_split_custom_set([(0,0,0)]*len(mesh.loops))
    lengths=[(v.co-original[v.index]).length for v in mesh.vertices]
    return {'changed_face_vertices':sum(n>1e-5 for n in lengths),
            'neck_lighting_correction':'native unlit albedo clean; bounded front-neck fold relaxation and neutral neck tangent normal',
            'max_face_delta_cm':max(lengths),'eye_top_cm':eye_top,
            'eyelid_vertex_geometry_unchanged':all(lengths[i]<1e-5 for i,v in enumerate(mesh.vertices)
                if 158.0<v.co.y<=eye_top+.10 and abs(v.co.x)<6.2 and v.co.z>-.5)}

def _eyes(path):
    n=512;yy,xx=np.mgrid[0:n,0:n]/n
    dx,dy=xx-.5,yy-.5;radius=np.sqrt(dx*dx+dy*dy);angle=np.arctan2(dy,dx)
    result=np.ones((n,n,4),dtype=np.float32)
    # Warm off-white, muted iris and a circular pupil. Preserve the exact
    # inherited .103 iris/.043 pupil UV footprint and all original eye vertices.
    edge=_smooth((radius-.105)/.23)
    for channel,value in enumerate((.865,.858,.829)):
        result[:,:,channel]=value-.035*edge
    iris=_smooth((.103-radius)/.002)
    fibres=.5+.20*np.sin(angle*81+radius*230)+.10*np.sin(angle*47-radius*190)
    pupil_border=_smooth((radius-.043)/.016)
    limbal=_smooth((.103-radius)/.010)
    for channel,dark,light in ((0,.25,.13),(1,.235,.105),(2,.18,.08)):
        colour=(dark+light*fibres)*(.66+.34*limbal)*(.72+.28*pupil_border)
        result[:,:,channel]=result[:,:,channel]*(1-iris)+colour*iris
        result[:,:,channel][radius<.043]=.021
    # Small art-authored catchlights are below white and stay within the iris;
    # real material specular supplies the view-dependent wet sheen separately.
    glint=.37*np.exp(-(((dx+.030)/.009)**2+((dy-.035)/.011)**2))
    glint+=.075*np.exp(-(((dx-.028)/.006)**2+((dy+.022)/.007)**2))
    result[:,:,:3]+=glint[:,:,None]*iris[:,:,None]
    _write(path,result)
    return {'size':512,'iris_radius_uv':.103,'pupil_radius_uv':.043,
            'geometry_and_uv_unchanged':True,'sclera':'warm off-white',
            'reflection':'restrained authored iris glint plus native wet specular',
            'native_material_recommendation':{'roughness':.20,'specular':.38}}

def apply_face(body,eye,kind,ROOT,OUT):
    """Apply once to pristine FinalMax LOD0 and return a serializable audit."""
    ROOT,OUT=Path(ROOT),Path(OUT)
    assert kind in KINDS and body.type=='MESH' and eye.type=='MESH'
    assert 'FinalP0Closure2' in OUT.parts,'Only new Closure2 derivatives may be written'
    if body.get('Closure2FaceApplied'):raise RuntimeError('Face derivative already applied to this body')
    OUT.mkdir(parents=True,exist_ok=True)
    evidence=ROOT/'Saved/Validation/FinalP0Closure2/Faces';evidence.mkdir(parents=True,exist_ok=True)
    source=ROOT/f'ArtSource/Blender/Exports/Characters/FinalP0Closure/T_P0_{kind}_Skin.png'
    normal_source=ROOT/'ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_OpponentNormalAtlas.png'
    source_hashes={str(p):_sha(p) for p in (source,normal_source)}
    before_weights=_weights(body);before_uv=_uv_signature(body.data)
    eye_contract=_signature(([list(v.co) for v in eye.data.vertices],_uv_signature(eye.data)))
    vertex_count=len(body.data.vertices);poly_count=len(body.data.polygons)
    geometry=_relax_geometry(body,eye)
    albedo=_pixels(source);normal=_pixels(normal_source)
    assert albedo.shape==normal.shape==(1024,1024,4)
    xyz=_position_map(body);valid=np.isfinite(xyz[:,:,0])
    x,y,z=(np.nan_to_num(xyz[:,:,i]) for i in range(3))
    yy,xx=np.mgrid[0:1024,0:1024]/1024
    clean=valid&(np.abs(x)<4.7)&(y>164.6)&(y<165.9)&(z>.5)&(albedo[:,:,0]>.64)
    base=np.median(albedo[:,:,:3][clean],axis=0)
    if not np.all(np.isfinite(base)):base=np.array((.84,.66,.59),dtype=np.float32)
    dermis=np.empty_like(albedo[:,:,:3]);noise=.0023*np.sin(x*21.4+y*13.7)*np.sin(z*16.1-x*8.4)
    for channel in range(3):dermis[:,:,channel]=base[channel]+noise
    dermis[:,:,0]+=.007*np.exp(-((np.abs(x)-5.2)/2.0)**2)*valid
    # Erase the complete baked brow chart, including normal strands, before
    # painting a new thin world-space arc. A UV guard covers atlas-overlap gaps.
    chart=_smooth((xx-.235)/.012)*_smooth((.456-xx)/.012)
    chart*=_smooth((yy-.441)/.009)*_smooth((.506-yy)/.012)
    brow_plane=valid&(np.abs(x)<6.45)&(z>-.25)
    world=_smooth((y-(geometry['eye_top_cm']-.05))/.30)*_smooth((165.0-y)/.65)*brow_plane
    erase=np.maximum(chart,world)
    albedo[:,:,:3]=albedo[:,:,:3]*(1-erase[:,:,None])+dermis*erase[:,:,None]
    eye_top=geometry['eye_top_cm'];distance=np.abs(x)
    # The inherited albedo/normal contain a second dark under-brow socket band
    # below the original cleanup chart. Reduce that baked contrast while the
    # actual new surface geometry and room lights retain the eye-socket form.
    socket=valid&(z>.45)&(distance>1.1)&(distance<5.9)
    socket_weight=.38*np.exp(-((y-(eye_top-.44))/.48)**2)*socket
    albedo[:,:,:3]=albedo[:,:,:3]*(1-socket_weight[:,:,None])+dermis*socket_weight[:,:,None]
    centre=eye_top+.33+.20*np.exp(-((distance-3.5)/1.6)**2)-.20*_smooth((distance-4.2)/1.7)
    centre+=.035*np.sin(x*.72) if kind=='Young' else .018*np.sin(x*.61)
    taper=_smooth((distance-1.45)/.44)*_smooth((6.00-distance)/.70)
    thickness={'Young':.195,'Mature':.210,'Elder':.205}[kind]
    arc=np.exp(-((y-centre)/thickness)**2)*taper*valid*(z>.0)
    # A soft density envelope plus discrete short tapered fibres avoids the
    # first native iteration's single thin pencil line. Strands do not add mesh.
    strand_phase=x*63.0+(y-centre)*27.0+.4*np.sin(x*9.0)
    strands=.26+.74*np.clip(np.sin(strand_phase)*.5+.5,0,1)**2
    strength={'Young':.61,'Mature':.55,'Elder':.47}[kind]
    downy=.12*np.exp(-((y-centre)/(thickness*1.35))**2)*taper*valid*(z>.0)
    paint=np.clip(arc*strands*strength+downy,0,.76)
    brow_colour=dermis*np.array((.43,.41,.38) if kind!='Elder' else (.65,.63,.60),dtype=np.float32)
    albedo[:,:,:3]=albedo[:,:,:3]*(1-paint[:,:,None])+brow_colour*paint[:,:,None]
    # Native review showed ink on front-underchin vertices at y150.55–151.72,
    # z1.66–3.25, where the first Z cutoff retained partial source alpha. Clean
    # the entire front neck instead; feather only the actual chin transition.
    neck=valid&(y<153.2)&(np.abs(x)<6.9)
    neck_weight=neck*_smooth((153.2-y)/.85)
    albedo[:,:,:3]=albedo[:,:,:3]*(1-neck_weight[:,:,None])+dermis*neck_weight[:,:,None]
    if kind=='Elder':
        beard=valid&(y>150.5)&(y<158.0)&(np.abs(x)<6.8)&(z>.0)
        blue=np.clip((albedo[:,:,2]-albedo[:,:,0]-.020)/.055,0,1)*beard
        neutral=albedo[:,:,:3].mean(axis=2)
        warm=neutral[:,:,None]*np.array((1.035,1.010,.955),dtype=np.float32)
        albedo[:,:,:3]=albedo[:,:,:3]*(1-blue[:,:,None])+warm*blue[:,:,None]
    layer=body.data.color_attributes['IdentityColor'];alpha_changes=0;neck_corners=0
    for loop in body.data.loops:
        vertex=body.data.vertices[loop.vertex_index];vx,vy,vz=vertex.co;colour=layer.data[loop.index].color
        if vy>153.2:
            if colour[3]!=0:alpha_changes+=1
            colour[3]=0
        elif abs(vx)<6.9:
            value=float(_smooth((153.2-vy)/1.0))
            # RGB multiplies both atlas and clean-neck lerp in the native
            # material. Neutralize its inherited complexion noise here too.
            for channel in range(3):colour[channel]=colour[channel]*(1-value)+value
            colour[3]=max(colour[3],value);neck_corners+=1
    body.data.color_attributes.active_color=layer
    # Paint short hair directly on the skull. Geometry wisps remain a separate
    # root-owned addition, so density gradients cannot form a panel seam.
    hair=np.zeros_like(x,dtype=np.float32)
    if kind in ('Mature','Elder'):
        back=_smooth((-z-5.0)/6.0)
        side=_smooth((np.abs(x)-5.25)/1.20)
        rear=_smooth((-z-11.0)/2.0)
        front_temple=_smooth((z+.4)/3.5)
        upper=164.20+.60*back-.70*front_temple+.16*np.sin(x*.85+z*.61)
        lower=157.50-.70*back
        hair=np.maximum(side,rear)*_smooth((y-lower)/1.0)*_smooth((upper-y)/1.50)
        hair*=_smooth((3.10-z)/1.70)*valid
        # Coherent salt-and-pepper stubble, without noisy one-pixel solid ink.
        grain=.83+.10*np.sin(x*24+y*31+z*13)**2+.07*np.sin(x*11-z*23)**2
        density=.57 if kind=='Mature' else .55
        tone=np.array((.23,.21,.185) if kind=='Mature' else (.61,.59,.55),dtype=np.float32)
        hair_colour=grain[:,:,None]*tone
        weight=hair*density
        albedo[:,:,:3]=albedo[:,:,:3]*(1-weight[:,:,None])+hair_colour*weight[:,:,None]
    # Clear the exact authored brow/neck normal detail. Keep face/ear/lip source
    # normals elsewhere, so geometry—not a shader workaround—carries expression.
    normal_weight=np.maximum(np.maximum(erase,neck_weight),socket_weight)
    normal[:,:,:3]=normal[:,:,:3]*(1-normal_weight[:,:,None])+np.array((.5,.5,1.0))*normal_weight[:,:,None]
    normal[:,:,3]=1
    skin_path=OUT/f'T_P0_{kind}_Skin.png';normal_path=OUT/f'T_P0_{kind}_Normal.png';eye_path=OUT/'T_P0_Eyes.png'
    _write(skin_path,albedo);_write(normal_path,normal);eye_audit=_eyes(eye_path)
    assert _weights(body)==before_weights and _uv_signature(body.data)==before_uv
    assert _signature(([list(v.co) for v in eye.data.vertices],_uv_signature(eye.data)))==eye_contract
    assert len(body.data.vertices)==vertex_count and len(body.data.polygons)==poly_count
    assert all(_sha(p)==h for p,h in source_hashes.items())
    body['Closure2FaceApplied']=True
    audit={**geometry,'identity':kind,'geometry_vertex_count_unchanged':True,
           'body_weights_exact_match':True,'body_uvs_exact_match':True,'eye_geometry_uv_unchanged':True,
           'removed_head_alpha_override_corners':alpha_changes,'neck_override_corners':neck_corners,
           'atlas':{'source':str(source),'source_sha256':source_hashes[str(source)],
                    'continuous_skin_rgb_srgb':base.tolist(),'brow_reconstruction_pixels':int((erase>.5).sum()),
                    'new_brow_pixels':int((arc>.15).sum()),'brow_half_width_cm':thickness,
                    'brow_strength':strength,'neck_cleaned_pixels':int((neck_weight>.3).sum()),
                    'native_corrective_revision':2,'upper_socket_cleanup_pixels':int((socket_weight>.10).sum()),
                    'normal_brow_neck_cleanup_pixels':int((normal_weight>.5).sum())},
           'scalp_hair':{'painted_pixels':int((hair>.10).sum()),'opaque_skull_skin':True,
                         'side_start_abs_x_cm':5.25,'lower_y_cm':157.5,'upper_y_cm':164.2,
                         'back_upper_extension_cm':.6,'front_temple_upper_drop_cm':.7,
                         'crown_fade_cm':1.5,'front_fade_z_cm':3.1,'front_fade_width_cm':1.7,
                         'neck_excluded':True,'colour':'muted dark brown' if kind=='Mature' else 'warm neutral grey' if kind=='Elder' else 'Young authored mesh hair only'},
           'eyes':eye_audit,'textures':{'skin':str(skin_path),'normal':str(normal_path),'eyes':str(eye_path)},
           'source_hashes_unchanged':True,'source_hashes':source_hashes,
           'cost':{'new_face_triangles':0,'new_eye_triangles':0,'new_face_material_slots':0,
                   'normal_texture_size':1024,'normal_sampler_replaces_old_sampler':True}}
    (evidence/f'{kind}_face_source_audit.json').write_text(json.dumps(audit,indent=2)+'\n')
    return audit
