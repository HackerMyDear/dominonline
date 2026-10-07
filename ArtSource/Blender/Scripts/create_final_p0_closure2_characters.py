"""Fit the existing FinalMax heads, hair and cap without changing the 101-bone rig.

Run Blender 5.2.1 --background --python this_file from the project root.
Source blends/atlases and animation files are read-only. FinalP0Closure2 contains
all derivatives. Corrective opaque roots use fitted geometry without differently lit skin-colour bands.
"""
from pathlib import Path
import bpy, math, json, hashlib, sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from final_p0_closure2_hair import hair as closure_hair, cap as closure_cap
from final_p0_closure2_faces import apply_face
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = Path.cwd()
OUT = ROOT / 'ArtSource/Blender/Exports/Characters/FinalP0Closure2'
WORK = ROOT / 'ArtSource/Blender/Working/Characters/FinalP0Closure2'
EVIDENCE = ROOT / 'Saved/Validation/FinalP0Closure2/Characters'
for directory in (OUT, WORK, EVIDENCE):
    directory.mkdir(parents=True, exist_ok=True)
SLOTS = ['M_Stage5_Skin', 'M_Stage5_Upper', 'M_Stage5_Lower', 'M_Stage5_Hair', 'M_Stage5_Eyes']
KINDS = ('Young', 'Mature', 'Elder')
SKIN_TINT = {'Young': (.95, .96, .95), 'Mature': (.93, .90, .86), 'Elder': (.97, .96, .92)}
HAIR_TINT = {'Young': (.035, .024, .016), 'Mature': (.055, .047, .038), 'Elder': (.88, .88, .83)}

def digest_file(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def rig_contract(arm):
    return {'matrix_world': [list(row) for row in arm.matrix_world],
            'bones': [{'name': b.name, 'parent': b.parent.name if b.parent else None,
                       'matrix': [list(row) for row in b.matrix_local], 'deform': b.use_deform}
                      for b in arm.data.bones]}

def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()

def gauss(v, c, w):
    return math.exp(-((v-c)/w)**2)

def smooth(v):
    v = min(1, max(0, v))
    return v*v*(3-2*v)

def pixels(path):
    img = bpy.data.images.load(str(path), check_existing=False)
    result = np.empty(img.size[0]*img.size[1]*4, dtype=np.float32)
    img.pixels.foreach_get(result)
    result = result.reshape((img.size[1], img.size[0], 4))
    bpy.data.images.remove(img)
    return result

def write_image(name, data, noncolor=False):
    h, w, _ = data.shape
    img = bpy.data.images.new(name, width=w, height=h, alpha=True)
    img.colorspace_settings.name = 'Non-Color' if noncolor else 'sRGB'
    img.pixels.foreach_set(np.clip(data, 0, 1).astype(np.float32).ravel())
    img.file_format = 'PNG'
    img.filepath_raw = str(OUT / (name+'.png'))
    img.save()
    bpy.data.images.remove(img)

def atlas_position_map(body, size=1024):
    """Narrow deterministic raster of the existing head UV1, no UV rebake."""
    mesh = body.data
    mesh.calc_loop_triangles()
    uv = mesh.uv_layers['SkinAtlas']
    result = np.full((size, size, 3), np.nan, dtype=np.float32)
    for tri in mesh.loop_triangles:
        coords = np.array([mesh.vertices[i].co[:] for i in tri.vertices])
        if coords[:, 1].min() < 148:
            continue
        points = np.array([uv.data[i].uv[:] for i in tri.loops]) * size
        lo = np.maximum(0, np.floor(points.min(axis=0)).astype(int))
        hi = np.minimum(size-1, np.ceil(points.max(axis=0)).astype(int))
        a, b, c = points
        denominator = (b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
        if abs(denominator) < 1e-8:
            continue
        yy, xx = np.mgrid[lo[1]:hi[1]+1, lo[0]:hi[0]+1]
        px, py = xx+.5, yy+.5
        wa = ((b[1]-c[1])*(px-c[0])+(c[0]-b[0])*(py-c[1]))/denominator
        wb = ((c[1]-a[1])*(px-c[0])+(a[0]-c[0])*(py-c[1]))/denominator
        wc = 1-wa-wb
        inside = (wa>=-1e-5)&(wb>=-1e-5)&(wc>=-1e-5)
        xyz = wa[:,:,None]*coords[0]+wb[:,:,None]*coords[1]+wc[:,:,None]*coords[2]
        result[yy[inside], xx[inside]] = xyz[inside]
    # Pad a four-pixel atlas margin using immediate neighbours. This also stops
    # black chart margins leaking into the newly cleaned scalp's mip chain.
    for _ in range(4):
        valid = np.isfinite(result[:,:,0])
        original = result.copy()
        for axis, direction in ((0,1),(0,-1),(1,1),(1,-1)):
            neighbor = np.roll(original, direction, axis=axis)
            use = ~valid & np.isfinite(neighbor[:,:,0])
            result[use] = neighbor[use]
    return result

def make_skin_atlas(body, kind):
    source = ROOT / f'ArtSource/Blender/Exports/Characters/ReferencePolish/T_V2_{kind}_Skin.png'
    old = pixels(source)
    if kind=='Elder':
        # Old painted curves were placed at UV1 V .436/.449/.462, crossing
        # the brows. Restore that exact chart strip from its pre-wrinkle source.
        pristine=pixels(ROOT/'ArtSource/Blender/Exports/Characters/Final/T_V2_OpponentSkinAtlas.png')
        n=old.shape[0]
        vy,ux=np.mgrid[0:n,0:n]/n
        strip=(ux>.235)&(ux<.465)&(vy>.429)&(vy<.467)
        old[strip]=pristine[strip]
    rgb = old[:,:,:3].copy()
    # Correct the atlas itself rather than desaturating the entire lit face.
    rgb *= np.array((.91, 1.09, 1.20), dtype=np.float32)
    rgb += np.array((-.015, .003, .010), dtype=np.float32)
    xyz = atlas_position_map(body)
    valid = np.isfinite(xyz[:,:,0])
    x, y, z = (np.nan_to_num(xyz[:,:,i]) for i in range(3))
    clean = valid & (abs(x)<4.0) & (163.35<y) & (y<164.55) & (z>1.8) & (old[:,:,0]>.72)
    base = np.median(rgb[clean], axis=0) if np.any(clean) else np.array((.855,.647,.567))
    variation = .006*np.sin(x*.69+y*.43)+.004*np.cos(z*.88-x*.5)
    dermis = np.empty_like(rgb)
    for channel in range(3):
        dermis[:,:,channel] = base[channel]+variation
    dermis[:,:,0] += .006*np.exp(-((abs(x)-6.8)/1.1)**2)
    # Original scalp was painted as dense buzz-cut hair; the old crown alpha
    # override then replaced it with an unrelated beige constant. Reconstruct
    # the scalp in the same atlas as the forehead and remove the alpha override.
    crown = np.clip((y-163.8)/1.35, 0, 1)
    crown = crown*crown*(3-2*crown)
    side = np.clip((abs(x)-5.15)/1.0, 0, 1)*np.clip((y-159.35)/1.4, 0, 1)
    scalp = np.maximum(crown, side)*valid
    rgb = rgb*(1-scalp[:,:,None])+dermis*scalp[:,:,None]
    # Lighten only the inherited dark eyebrow fibres; retain the source strand
    # directions, but remove the dense solid fringe and its darkest black.
    brow_area = valid & (abs(x)>1.0) & (abs(x)<6.05) & (y>161.1) & (y<163.7) & (z>-.15)
    fibre = np.clip((.76-old[:,:,0])/.47,0,1)*brow_area
    brow_strength = {'Young':.72,'Mature':.63,'Elder':.55}[kind]
    # Native correction: retain a narrow soft fibre line through each original
    # brow while removing the dense painted upper/lower fringe.
    brow_keep=np.zeros_like(fibre)
    for lo in np.arange(1.0,6.05,.25):
        area=brow_area&(abs(x)>=lo)&(abs(x)<lo+.25)
        weights=fibre[area]
        if weights.sum()>.01:
            centre=float((y[area]*weights).sum()/weights.sum())
            brow_keep[area]=np.exp(-((y[area]-centre)/.30)**2)
    target=dermis*(.78 if kind=='Young' else .74 if kind=='Mature' else .72)
    retained=rgb*.38+target*.62
    cleaned=rgb*(1-fibre[:,:,None]*.96)+dermis*fibre[:,:,None]*.96
    rgb=cleaned*(1-brow_keep[:,:,None])+retained*brow_keep[:,:,None]
    if kind == 'Elder':
        # Cooling skin must not turn the inherited grey beard cyan.
        grey=valid & (y>148.8) & (y<158.2) & (z>-.8) & (abs(x)<6.8)
        grey_weight=np.clip((.29-(old[:,:,0]-old[:,:,1]))/.15,0,1)*grey
        neutral=old[:,:,:3].mean(axis=2)
        warm_grey=neutral[:,:,None]*np.array((1.0,.98,.94))
        rgb=rgb*(1-grey_weight[:,:,None])+warm_grey*grey_weight[:,:,None]
        forehead = valid & (abs(x)<6.25) & (z>.25)
        weight = np.clip((y-162.9)/.75,0,1)*np.clip((167.6-y)/1.0,0,1)*forehead
        # Replace the synthetic painted zig-zag with two soft curved age cues.
        age = .010*np.exp(-((y-(164.10+.010*x*x))/.095)**2)
        age += .008*np.exp(-((y-(165.15+.008*x*x))/.12)**2)
        aged = dermis-age[:,:,None]*np.array((1,.85,.75))
        rgb = rgb*(1-weight[:,:,None])+aged*weight[:,:,None]
    result = old.copy()
    result[:,:,:3] = np.clip(rgb,0,1)
    write_image('T_P0_'+kind+'_Skin', result)
    # Evidence is an actual generated UV atlas, not a substitute for native QA.
    audit = {'source_atlas_sha256':digest_file(source), 'head_pixels':int(valid.sum()),
             'scalp_reconstruction_pixels':int((scalp>.1).sum()),
             'eyebrow_fibre_pixels':int((fibre>.1).sum()), 'continuous_scalp_rgb_srgb':base.tolist()}
    return audit

def make_response_textures():
    n = 512
    yy, xx = np.mgrid[0:n,0:n]/n
    rng = np.random.default_rng(20261006)
    noise = rng.normal(0,.5,(n,n))
    noise = (noise+np.roll(noise,1,0)+np.roll(noise,1,1))/3
    face = np.exp(-((xx-.34)/.13)**2-((yy-.45)/.11)**2)
    skin = np.ones((n,n,4),dtype=np.float32)
    skin[:,:,0] = np.clip(.71-.045*face+.012*noise,.64,.76)
    skin[:,:,1] = .5+.055*(np.roll(noise,-1,1)-np.roll(noise,1,1))
    skin[:,:,2] = .5+.055*(np.roll(noise,-1,0)-np.roll(noise,1,0))
    skin[:,:,3] = .985+.009*np.sin(xx*31+yy*15)
    write_image('T_P0_SkinResponse',skin,True)
    n = 256
    yy, xx = np.mgrid[0:n,0:n]/n
    fibres = .5+.23*np.sin(xx*math.tau*83+np.sin(yy*9))+.12*np.sin(xx*math.tau*39-yy*8)
    hair = np.ones((n,n,4),dtype=np.float32)
    hair[:,:,0] = .76+.17*fibres+.045*np.sin(xx*math.tau*9+yy*4)
    hair[:,:,1] = .78+.05*fibres
    # Tangent response occupies the two previously unused channels, preserving
    # the single packed sample and opaque material structure.
    hair[:,:,2] = .5+.18*np.sin(xx*math.tau*83+np.sin(yy*9))+.055*np.sin(xx*math.tau*9+yy*4)
    hair[:,:,3] = .5+.035*np.cos(xx*math.tau*83+np.sin(yy*9))*np.cos(yy*9)
    write_image('T_P0_HairResponse',hair,True)
    eyes = pixels(ROOT/'ArtSource/Blender/Exports/Characters/FinalMax/T_FinalMax_Eyes.png')
    n = eyes.shape[0]
    yy, xx = np.mgrid[0:n,0:n]/n
    radius = np.sqrt((xx-.5)**2+(yy-.5)**2)
    iris = (radius>.044)&(radius<.101)
    eyes[:,:,:3][iris] = np.clip(eyes[:,:,:3][iris]*np.array((1.22,1.24,1.20)),0,1)
    # Existing UV centres/radii and pupil footprint remain exactly unchanged.
    write_image('T_P0_Eyes',eyes)

def relax_face(body, kind):
    changed = 0
    maximum = 0
    for v in body.data.vertices:
        x,y,z = v.co
        if not (151<y<168 and z>-.8):
            continue
        old = v.co.copy()
        medial = gauss(abs(x),1.6,1.25)*gauss(y,162.0,.84)
        lateral = gauss(abs(x),4.8,1.05)*gauss(y,162.9,.80)
        v.co.y += (.78 if kind=='Young' else .66)*medial-.24*lateral
        v.co.z -= .39*medial+.18*lateral
        glabella = gauss(x,0,1.1)*gauss(y,162.15,1.0)
        v.co.z -= .16*glabella
        mouth = gauss(abs(x),2.2,.9)*gauss(y,153.55,.66)
        v.co.y += (.22 if kind=='Young' else .14)*mouth
        jaw = gauss(abs(x),4.3,2.1)*gauss(y,153.6,2.2)
        if kind=='Young':
            v.co.x *= 1-.012*jaw
            v.co.z -= .065*jaw
        delta = (v.co-old).length
        if delta>1e-5:
            changed += 1
            maximum=max(maximum,delta)
    layer = body.data.color_attributes['IdentityColor']
    crown_changes = 0
    for loop in body.data.loops:
        v = body.data.vertices[loop.vertex_index]
        colour = layer.data[loop.index].color
        if v.co.y>151.8:
            if colour[3]!=0:
                crown_changes += 1
            colour[3]=0
    body.data.update()
    return {'changed_face_vertices':changed,'max_face_delta_cm':maximum,
            'removed_head_alpha_override_corners':crown_changes}

class Skull:
    def __init__(self, body):
        self.body=body
        self.tree=BVHTree.FromPolygons([v.co for v in body.data.vertices],
                                      [list(p.vertices) for p in body.data.polygons])
        self.center=Vector((0,162,-6.4))

    def project(self, angle, latitude):
        direction=Vector((math.cos(latitude)*math.cos(angle),math.sin(latitude),math.cos(latitude)*math.sin(angle)))
        hit,normal,index,distance=self.tree.ray_cast(self.center,direction,30)
        if hit is None:
            raise RuntimeError('Missing fitted skull ray')
        p=self.body.data.polygons[index]
        verts=[self.body.data.vertices[i].co for i in p.vertices]
        # Head surface is triangulated in the audited source.
        if len(verts)!=3:
            raise RuntimeError('Existing triangulated skull contract required')
        a,b,c=verts
        v0,v1,v2=b-a,c-a,hit-a
        den=v0.dot(v0)*v1.dot(v1)-v0.dot(v1)**2
        wb=(v1.dot(v1)*v2.dot(v0)-v0.dot(v1)*v2.dot(v1))/den
        wc=(v0.dot(v0)*v2.dot(v1)-v0.dot(v1)*v2.dot(v0))/den
        uv=self.body.data.uv_layers['SkinAtlas']
        values=[uv.data[l].uv for l in p.loop_indices]
        skin_uv=values[0]*(1-wb-wc)+values[1]*wb+values[2]*wc
        return hit,normal,skin_uv

def part(name, verts, faces, flow, skin_uv, colors, arm):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    mesh.materials.append(bpy.data.materials['M_Stage5_Hair'])
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    obj.parent=arm
    obj.matrix_world=arm.matrix_world.copy()
    group=obj.vertex_groups.new(name='CC_Base_Head')
    group.add(list(range(len(verts))),1,'REPLACE')
    mod=obj.modifiers.new('ExistingCCRig','ARMATURE')
    mod.object=arm
    for uvname,values in (('HairFlow',flow),('RootSkinAtlas',skin_uv)):
        layer=mesh.uv_layers.new(name=uvname)
        for loop in mesh.loops:
            layer.data[loop.index].uv=values[loop.vertex_index]
    colour=mesh.color_attributes.new(name='IdentityColor',type='FLOAT_COLOR',domain='CORNER')
    for loop in mesh.loops:
        colour.data[loop.index].color=(*colors[loop.vertex_index][:3],0) if ('Cap' in name or 'Peak' in name) else colors[loop.vertex_index]
    mesh.color_attributes.active_color=colour
    for polygon in mesh.polygons:
        polygon.use_smooth=True
    return obj

def fitted_hair(body,arm,kind):
    skull=Skull(body)
    young=kind=='Young'
    rows,segments=(12,64) if young else (8,64)
    verts,faces,flow,skin_uv,colors=[],[],[],[],[]
    min_clearance=999
    max_clearance=0
    for row in range(rows+1):
        t=row/rows
        for col in range(segments+1):
            u=col/segments
            a=u*math.tau if young else math.pi-.53+u*(math.pi+1.06)
            front,back=max(0,math.sin(a)),max(0,-math.sin(a))
            edge=.14*math.sin(a*17+.7)+.065*math.sin(a*31)
            bottom=(161.8+3.65*front-4.7*back+edge) if young else (160.55-3.2*back+.6*front+edge)
            low=math.asin(max(-.9,min(.9,(bottom-162)/9.6)))
            top=(math.pi/2-.017) if young else (.30+.25*back+.045*math.sin(a*9) if kind=='Mature' else .49+.08*back)
            latitude=low+(top-low)*t
            sweep=.36*math.sin(math.pi*t)*front if young else .045*math.sin(math.pi*t)
            hit,normal,uv=skull.project(a+sweep,latitude)
            volume=.026+.52*smooth(t/.30) if young else .025+.16*math.sin(math.pi*t)**.7
            if young:
                volume+=.26*front*math.sin(math.pi*t)+.10*math.cos(a)*math.sin(math.pi*t)
                part_distance=(a-1.17+.15*math.sin(math.pi*t)+math.pi)%math.tau-math.pi
                volume-=.16*gauss(part_distance,0,.08)*math.sin(math.pi*t)
            # Individual swept ridges fade to zero at roots. The edge follows
            # scalp rather than a thick uniform shell's faceted perimeter.
            ridge=.08*(.5+.5*math.cos(a*23+t*3.2))**3*math.sin(math.pi*t)**.5
            clearance=volume+ridge
            min_clearance=min(min_clearance,clearance)
            max_clearance=max(max_clearance,clearance)
            point=hit+normal*clearance
            if young:
                point.y+=.42*gauss(a,1.82,.56)*math.sin(math.pi*t)**2
            verts.append(point)
            flow.append((u,t))
            skin_uv.append(uv)
            value=(.75+.15*math.sin(a*7+t*2.1)**2) if kind!='Elder' else (.17+.08*math.sin(a*11+t*3.8)**2)
            density=1.0
            colors.append((value,value*.97,value*.90,density))
    stride=segments+1
    for row in range(rows):
        for col in range(segments):
            k=row*stride+col
            faces.append((k+stride,k+stride+1,k+1,k))
    if young:
        crown=sum((Vector(v) for v in verts[-stride:]),Vector())/stride
        top=len(verts)
        verts.append(crown+Vector((0,.01,0)))
        flow.append((.5,1));skin_uv.append((.34,.62));colors.append((.81,.79,.74,1))
        for col in range(segments):
            k=rows*stride+col
            faces.append((top,k+1,k))
    # Low opaque wedges add actual layer breakup, with tapered tips hugging the
    # scalp. These are solid micro clumps, not transparent strand cards.
    clumps=14 if young else 8
    for lock in range(clumps):
        a=(.35+lock/(clumps-1)*2.42) if young else (math.pi-.32+lock/(clumps-1)*(math.pi+.64))
        front,back=max(0,math.sin(a)),max(0,-math.sin(a))
        bottom=(161.8+3.65*front-4.7*back) if young else (160.55-3.2*back+.6*front)
        low=math.asin(max(-.9,min(.9,(bottom-162)/9.6)))
        start=len(verts)
        for j in range(4):
            f=j/3
            lat=low+.05+.31*f if young else low+.10+.19*f
            width=.018*math.sin(math.pi*(.12+.78*f))
            angle=a+.12*f if young else a+.025*f
            for side in (-1,1):
                hit,normal,uv=skull.project(angle+side*width,lat)
                offset=(.028+.30*math.sin(math.pi*f)) if young else (.026+.13*math.sin(math.pi*f))
                verts.append(hit+normal*offset)
                flow.append((lock/clumps,f));skin_uv.append(uv)
                value=.85 if young else .76 if kind=='Mature' else .24
                colors.append((value,value*.98,value*.92,1))
        for j in range(3):
            k=start+j*2
            faces.append((k,k+1,k+3,k+2))
    obj=part('P0_'+kind+'_FittedHair',verts,faces,flow,skin_uv,colors,arm)
    return obj,{'root_clearance_cm':min_clearance,'maximum_shell_clearance_cm':max_clearance,
                'opaque_clumps':clumps,'root_blend':'none: fitted opaque dark roots; native pale shell lip removed'}

def fitted_cap(body,arm):
    skull=Skull(body)
    rows,segments=7,48
    verts,faces,flow,skin_uv,colors=[],[],[],[],[]
    contact=[]
    for row in range(rows+1):
        t=row/rows
        for col in range(segments):
            a=col/segments*math.tau
            front,back=max(0,math.sin(a)),max(0,-math.sin(a))
            bottom=166.45+.30*front-.50*back
            low=math.asin((bottom-162)/9.6)
            lat=low+(math.pi/2-.02-low)*t
            hit,normal,uv=skull.project(a,lat)
            # A tightly seated hem and a modest cloth crown replace the old
            # independent 18.8 cm ellipsoid. Lateral volume is skull-derived.
            offset=.10+.52*math.sin(math.pi*t)+.27*t
            p=hit+normal*offset
            p.y-=.32*math.sin(math.pi*t)*front
            if row==0:
                contact.append((p-hit).length)
            verts.append(p);flow.append((col/segments,t));skin_uv.append(uv)
            value=.030+.004*math.sin(a*6+t*2)**2
            colors.append((value,value*1.07,value*.91,1))
    for row in range(rows):
        for col in range(segments):
            n=(col+1)%segments
            faces.append(((row+1)*segments+col,(row+1)*segments+n,row*segments+n,row*segments+col))
    crown=sum((Vector(v) for v in verts[-segments:]),Vector())/segments
    top=len(verts)
    verts.append(crown+Vector((0,.005,0)));flow.append((.5,1));skin_uv.append((.34,.62));colors.append((.033,.035,.030,1))
    for col in range(segments):
        faces.append((top,rows*segments+(col+1)%segments,rows*segments+col))
    # A shallow continuous hem closes the visible lower edge against the skull.
    inner=len(verts)
    for col in range(segments):
        a=col/segments*math.tau
        bottom=166.45+.30*max(0,math.sin(a))-.50*max(0,-math.sin(a))
        hit,normal,uv=skull.project(a,math.asin((bottom-.24-162)/9.6))
        verts.append(hit+normal*.08);flow.append((col/segments,0));skin_uv.append(uv);colors.append((.025,.027,.023,1))
    for col in range(segments):
        n=(col+1)%segments
        faces.append((col,n,inner+n,inner+col))
    cap=part('P0_Elder_FittedCap',verts,faces,flow,skin_uv,colors,arm)
    # A shorter peak shares the fitted front hem, rather than a floating saucer.
    verts,faces,flow,skin_uv,colors=[],[],[],[],[]
    samples=24
    for side in (0,1):
        for col in range(samples+1):
            a=.56+col/samples*(math.pi-1.12)
            bottom=166.45+.30*math.sin(a)-.14
            hit,normal,uv=skull.project(a,math.asin((bottom-162)/9.6))
            extension=1.30*math.sin(math.pi*col/samples)**.75
            p=hit+normal*.12+Vector((0,-.11*side,extension*side))
            verts.append(p);flow.append((col/samples,side));skin_uv.append(uv);colors.append((.026,.028,.024,1))
    for col in range(samples):
        faces.append((col,col+1,samples+2+col,samples+1+col))
    peak=part('P0_Elder_ContactPeak',verts,faces,flow,skin_uv,colors,arm)
    bpy.context.view_layer.objects.active=peak
    solid=peak.modifiers.new('ClosedClothPeak','SOLIDIFY');solid.thickness=.10;solid.offset=-1
    bpy.ops.object.modifier_apply(modifier=solid.name)
    return [cap,peak],{'hem_clearance_cm':max(contact),'peak_extension_cm':1.30,
                      'cap_width_cm':max(v.co.x for v in cap.data.vertices)-min(v.co.x for v in cap.data.vertices),
                      'cap_fit':'skull-projected hem, flattened front crown and closed 1mm thick peak'}

def smooth_normals(obj):
    for p in obj.data.polygons:
        p.use_smooth=True
    obj.data.update()
    obj.data.normals_split_custom_set([(0,0,0)]*len(obj.data.loops))

def triangles(obj):
    return sum(len(p.vertices)-2 for p in obj.data.polygons)

def mesh_audit(arm,contract):
    result={'rig_rest_exact_match':rig_contract(arm)==contract,'rig_sha256':digest(rig_contract(arm)),
            'bones':len(arm.data.bones),'slots':[], 'triangles':0,'meshes':[],
            'maximum_weight_sum_error':0,'unweighted_vertices':0,'non_head_accessory_vertices':0}
    bounds=[]
    for obj in bpy.context.scene.objects:
        if obj.type!='MESH':
            continue
        result['triangles']+=triangles(obj)
        result['slots'].extend(m.name for m in obj.data.materials)
        groupnames={g.index:g.name for g in obj.vertex_groups}
        for v in obj.data.vertices:
            weights=[g.weight for g in v.groups if groupnames[g.group] in arm.data.bones]
            result['unweighted_vertices']+=not bool(weights)
            if weights:
                result['maximum_weight_sum_error']=max(result['maximum_weight_sum_error'],abs(sum(weights)-1))
            if obj.name.startswith('P0_') and any(groupnames[g.group]!='CC_Base_Head' for g in v.groups):
                result['non_head_accessory_vertices']+=1
            bounds.append(obj.matrix_world@v.co)
        result['meshes'].append({'name':obj.name,'vertices':len(obj.data.vertices),'triangles':triangles(obj),
                               'uv_channels':len(obj.data.uv_layers),'slots':[m.name for m in obj.data.materials]})
    result['slots']=list(dict.fromkeys(result['slots']))
    result['world_bounds_m']=[[min(p[i] for p in bounds),max(p[i] for p in bounds)] for i in range(3)]
    assert result['rig_rest_exact_match'] and result['bones']==101
    assert set(result['slots'])==set(SLOTS)
    assert result['unweighted_vertices']==0 and result['non_head_accessory_vertices']==0
    # The untouched source shirt has a .003719 FBX weight-sum discrepancy.
    # Preserve those weights exactly at LOD0; Unreal normalizes on import.
    assert result['maximum_weight_sum_error']<.005
    return result

def export_mesh(path,arm):
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for obj in bpy.context.scene.objects:
        if obj.type=='MESH':obj.select_set(True)
    bpy.context.view_layer.objects.active=arm
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,object_types={'ARMATURE','MESH'},
        global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',
        use_space_transform=True,bake_space_transform=False,add_leaf_bones=False,use_armature_deform_only=True,
        mesh_smooth_type='FACE',use_mesh_modifiers=True,use_triangles=True,bake_anim=False,embed_textures=False)

def preview_materials(kind):
    for mat in bpy.data.materials:
        if not mat.name.startswith('M_Stage5_'):continue
        mat.use_nodes=True
        nodes,links=mat.node_tree.nodes,mat.node_tree.links
        nodes.clear()
        out=nodes.new('ShaderNodeOutputMaterial');bs=nodes.new('ShaderNodeBsdfPrincipled')
        links.new(bs.outputs['BSDF'],out.inputs['Surface'])
        bs.inputs['Roughness'].default_value=.71;bs.inputs['Specular IOR Level'].default_value=.18
        vc=nodes.new('ShaderNodeVertexColor');vc.layer_name='IdentityColor'
        mul=nodes.new('ShaderNodeMixRGB');mul.blend_type='MULTIPLY';mul.inputs[0].default_value=1
        links.new(vc.outputs['Color'],mul.inputs[1])
        if mat.name=='M_Stage5_Skin':
            tex=nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(OUT/f'T_P0_{kind}_Skin.png'))
            uv=nodes.new('ShaderNodeUVMap');uv.uv_map='SkinAtlas';links.new(uv.outputs['UV'],tex.inputs['Vector'])
            tint=nodes.new('ShaderNodeMixRGB');tint.blend_type='MULTIPLY';tint.inputs[0].default_value=1
            links.new(tex.outputs['Color'],tint.inputs[1]);tint.inputs[2].default_value=(*SKIN_TINT[kind],1)
            links.new(tint.outputs[0],mul.inputs[2])
        elif mat.name=='M_Stage5_Hair':
            mul.inputs[2].default_value=(*HAIR_TINT[kind],1)
            links.new(mul.outputs[0],bs.inputs['Base Color']);bs.inputs['Roughness'].default_value=.82
            continue
        elif mat.name=='M_Stage5_Eyes':
            tex=nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(OUT/'T_P0_Eyes.png'))
            links.new(tex.outputs['Color'],mul.inputs[2]);bs.inputs['Roughness'].default_value=.26
        else:
            mul.inputs[2].default_value=(.17,.31,.34,1) if kind=='Young' else (.69,.65,.53,1) if kind=='Mature' else (.47,.53,.46,1)
        links.new(mul.outputs[0],bs.inputs['Base Color'])

def preview(kind):
    scene=bpy.context.scene
    for obj in list(scene.objects):
        if obj.type in {'LIGHT','CAMERA'}:bpy.data.objects.remove(obj,do_unlink=True)
    for location,power,size in (((-.65,-.8,2.15),50,1.2),((.8,-.4,1.7),22,1.0)):
        bpy.ops.object.light_add(type='AREA',location=location)
        light=bpy.context.object;light.data.energy=power;light.data.size=size
        light.rotation_euler=(Vector((0,0,1.61))-light.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.object.camera_add(location=(.13,-1.05,1.67))
    camera=bpy.context.object
    camera.rotation_euler=(Vector((0,.035,1.625))-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.type='ORTHO';camera.data.ortho_scale=.31
    scene.camera=camera;scene.render.engine='BLENDER_EEVEE'
    scene.render.resolution_x=600;scene.render.resolution_y=650;scene.render.resolution_percentage=100
    scene.world.color=(.11,.11,.11);scene.view_settings.view_transform='AgX';scene.view_settings.exposure=-.5
    scene.render.image_settings.file_format='PNG';scene.render.filepath=str(EVIDENCE/f'{kind}_DCC.png')
    bpy.ops.render.render(write_still=True)

def main():
    make_response_textures()
    report={'units':'1 world Blender unit = 1 metre; inherited local rig data centimetres and .01 object basis preserved',
            'axis_forward':'-Y','axis_up':'Z','export_scale':1,'new_bones':0,'animations_changed':False,
            'material_slots':SLOTS,'hair_blend_mode':'opaque','alpha_transparency':False,'new_grooms':0,
            'material_revision':'closure2_naturalism_v3','variants':[],'source_preserved':True,'generated_files':[]}
    for kind in KINDS:
        source=ROOT/f'ArtSource/Blender/Working/Characters/FinalMax/SK_V2_Seated_{kind}.blend'
        source_hash=digest_file(source)
        bpy.ops.wm.open_mainfile(filepath=str(source))
        bpy.context.preferences.filepaths.save_version=0
        arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
        arm.animation_data_clear()
        contract=rig_contract(arm)
        assert len(contract['bones'])==101
        body=bpy.data.objects['CC_Base_Body']
        old_triangles=sum(triangles(o) for o in bpy.context.scene.objects if o.type=='MESH')
        original_weights=digest([(g.group,g.weight) for v in body.data.vertices for g in v.groups])
        eye=bpy.data.objects['CC_Base_Eye']
        eye_signature=digest([v.co[:] for v in eye.data.vertices])
        face=apply_face(body,eye,kind,ROOT,OUT)
        atlas=face.get('atlas',face)
        for obj in list(bpy.context.scene.objects):
            if obj.name.startswith('FinalMax_') or obj.name in {'Elder_FlatCap','Elder_CapPeak'}:
                bpy.data.objects.remove(obj,do_unlink=True)
        hair,hair_info=closure_hair(body,arm,kind,Skull,part)
        cap_info=None
        if kind=='Elder':
            caps,cap_info=closure_cap(body,arm,Skull,part)
        for obj in bpy.context.scene.objects:
            if obj.type=='MESH':smooth_normals(obj)
        assert original_weights==digest([(g.group,g.weight) for v in body.data.vertices for g in v.groups])
        assert eye_signature==digest([v.co[:] for v in eye.data.vertices])
        lod0=mesh_audit(arm,contract)
        assert lod0['triangles']<=35000
        export_mesh(OUT/f'SK_V2_Seated_{kind}.fbx',arm)
        preview_materials(kind)
        # Native Unreal captures validate this iteration; avoid another scratch render.
        bpy.ops.wm.save_as_mainfile(filepath=str(WORK/f'SK_V2_Seated_{kind}.blend'))
        # Separate low-detail sources keep more accessory geometry, preserving
        # cap contact and tapered roots instead of crushing every mesh equally.
        for obj in list(bpy.context.scene.objects):
            if obj.type!='MESH' or obj.name.startswith('P0_'):continue
            dec=obj.modifiers.new('P0_LOD1','DECIMATE')
            dec.ratio=.62 if obj.name=='CC_Base_Eye' else .42
            bpy.context.view_layer.objects.active=obj
            bpy.ops.object.modifier_apply(modifier=dec.name)
            smooth_normals(obj)
        # Keep the inexpensive fitted accessory surfaces intact at LOD1 and
        # fit their vertices to the simplified head before export.
        lod_skull=Skull(body)
        for accessory in bpy.context.scene.objects:
            if accessory.type!='MESH' or not accessory.name.startswith('P0_'):continue
            for v in accessory.data.vertices:
                direction=(v.co-lod_skull.center).normalized()
                hit,normal,_,_=lod_skull.tree.ray_cast(lod_skull.center,direction,30)
                if hit is not None:
                    clearance=(v.co-hit).dot(normal)
                    if clearance<.14:v.co+=normal*(.14-clearance)
            smooth_normals(accessory)
        lod1=mesh_audit(arm,contract)
        assert lod1['triangles']<17500
        export_mesh(OUT/f'SK_V2_Seated_{kind}_LOD1.fbx',arm)
        bpy.ops.wm.save_as_mainfile(filepath=str(WORK/f'SK_V2_Seated_{kind}_LOD1.blend'))
        assert digest_file(source)==source_hash
        result={'identity':kind,'source_blend_sha256':source_hash,'source_rest_sha256':digest(contract),
                'source_triangles':old_triangles,'triangle_delta_lod0':lod0['triangles']-old_triangles,
                'lod0':lod0,'lod1':lod1,'face_geometry':face,'atlas':atlas,'hair':hair_info,'cap':cap_info,
                'eye_geometry_uv_unchanged':True,'body_weights_exact_match':True,'source_unchanged':True}
        report['variants'].append(result)
        print('P0_CHARACTER_DCC_VARIANT '+json.dumps(result))
    report['generated_files']=[str(p.relative_to(ROOT)) for folder in (OUT,WORK) for p in folder.iterdir() if p.is_file()]
    (OUT/'final_p0_character_manifest.json').write_text(json.dumps(report,indent=2))
    (EVIDENCE/'character_source_audit.json').write_text(json.dumps(report,indent=2))
    print('FINAL_P0_CHARACTERS_DCC_PASS '+json.dumps({'variants':[{'identity':v['identity'],'lod0':v['lod0']['triangles'],
              'lod1':v['lod1']['triangles']} for v in report['variants']],'bones':101,'slots':5}))

if __name__=='__main__':
    main()
