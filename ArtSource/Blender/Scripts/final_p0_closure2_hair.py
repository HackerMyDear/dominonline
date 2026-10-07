"""Layered opaque coiffure, short scalp wisps and a flattened cloth driver cap."""
import math,bpy
from mathutils import Vector

def hair(body,arm,kind,skull_type,part):
    skull=skull_type(body);verts=[];faces=[];flow=[];uvs=[];colors=[]
    def add(a,lat,clearance,u,v,value):
        hit,n,uv=skull.project(a,lat);verts.append(hit+n*clearance);flow.append((u,v));uvs.append(uv);colors.append((value,value*.94,value*.84,1));return len(verts)-1
    if kind=='Young':
        rows,segments=12,64
        for row in range(rows+1):
            t=row/rows
            for col in range(segments+1):
                u=col/segments;a=u*math.tau;front=max(0,math.sin(a));back=max(0,-math.sin(a))
                edge=.065*math.sin(a*9)+.025*math.sin(a*19+.5)
                # Uneven receding temples and swept fringe, with tapered roots.
                bottom=160.5+4.25*front-2.70*back+edge-.42*math.exp(-((a-1.9)/.38)**2)
                lo=math.asin(max(-.9,min(.9,(bottom-162)/9.6)))
                lat=lo+(math.pi/2-.025-lo)*t
                sweep=.28*math.sin(math.pi*t)*front
                phase=a*7+t*2.0
                ridge=(.5+.5*math.cos(phase))**5
                clearance=.065+.32*t+(.25+.18*ridge+.66*front)*math.sin(math.pi*t)**.9
                part_distance=(a-1.1+.24*t+math.pi)%math.tau-math.pi
                clearance-=.38*math.exp(-(part_distance/.14)**2)*math.sin(math.pi*t)
                idx=add(a+sweep,lat,max(.065,clearance),u,t,.82+.14*ridge)
                # Broad swept quiff with a low rear silhouette. One continuous
                # surface prevents the prior overlapping locks' black slits.
                verts[idx].y+=.72*math.exp(-((a-1.95)/.60)**2)*math.sin(math.pi*t)**1.5
                verts[idx].z+=.40*front*math.sin(math.pi*t)
        stride=segments+1
        for row in range(rows):
            for col in range(segments):
                k=row*stride+col;faces.append((k+stride,k+stride+1,k+1,k))
        top=len(verts);verts.append(sum(verts[-stride:],Vector())/stride);flow.append((.5,1));uvs.append((.34,.62));colors.append((.30,.282,.252,1))
        for col in range(segments):faces.append((top,rows*stride+col+1,rows*stride+col))
        # Sparse rooted tips are outside the shell's edge only. Their heights
        # are kept below the first surface row, avoiding interpenetrating locks.
        for lock in range(8):
            a=.35+lock/7*2.42;front=max(0,math.sin(a));bottom=160.5+4.25*front-.42*math.exp(-((a-1.9)/.38)**2)
            lo=math.asin(max(-.9,min(.9,(bottom-162)/9.6)));start=len(verts)
            for j in range(6):
                t=j/5;lat=lo-.045+.05*t;angle=a+.035*t
                width=.010*math.sin(math.pi*(.10+.86*t))
                for lane in (-1,0,1):
                    # Outer tips sit just above scalp; inner ridge has solid volume.
                    c=.075+(.065 if lane==0 else .015)*math.sin(math.pi*t)
                    add(angle+lane*width,lat,c,lock/8,t,.46 if lane==0 else .41)
            for j in range(5):
                for lane in range(2):
                    k=start+j*3+lane;faces.append((k,k+1,k+4,k+3))
        description='continuous asymmetric swept quiff, seven shallow flow ridges, eight rooted fringe tips; no intersecting longitudinal locks'
    else:
        # The actual skull's painted follicles provide continuity. No solid panels.
        for lock in range(32):
            a=math.pi-.38+lock/31*(math.pi+.76);back=max(0,-math.sin(a))
            bottom=158.0-1.0*back;lo=math.asin((bottom-162)/9.6);start=len(verts)
            for j in range(3):
                t=j/2;lat=lo+.08+.16*t;angle=a+.025*t;width=.006*math.sin(math.pi*(.18+.74*t))
                for side in (-1,1):
                    add(angle+side*width,lat,.055+.095*math.sin(math.pi*t),lock/32,t,.22 if kind=='Mature' else .40)
            for j in range(2):
                k=start+j*2;faces.append((k,k+1,k+3,k+2))
        description='short follicle paint on real skull plus 32 shallow opaque wisps; no rectangular side shell'
    obj=part('P0_'+kind+'_FittedHair',verts,faces,flow,uvs,colors,arm)
    return obj,{'design':description,'opaque':True,'new_groom':False,'scalp_shader':'continuous skin shading from isolated albedo'}

def cap(body,arm,skull_type,part):
    skull=skull_type(body);verts=[];faces=[];flow=[];uvs=[];colors=[];rows=7;segments=48
    for row in range(rows+1):
        t=.985*row/rows
        for col in range(segments):
            a=col/segments*math.tau;front=max(0,math.sin(a));back=max(0,-math.sin(a))
            bottom=165.65+.20*front-.30*back;lo=math.asin((bottom-162)/9.6);lat=lo+(math.pi/2-.04-lo)*t
            hit,n,uv=skull.project(a,lat)
            # Wider cloth shoulders, a broad flattened roof and a forward sloping crown.
            hem,hn,_=skull.project(a,lo)
            radial=max(0,math.cos(t*math.pi/2))**.60
            shoulder=1+.16*math.sin(math.pi*t)
            roof=171.15
            p=Vector(((hem.x+hn.x*.16)*radial*shoulder,
                      bottom+(roof-bottom)*math.sin(t*math.pi/2)**.85-.90*front*math.sin(math.pi*t),
                      -6.4+(hem.z+6.4+hn.z*.16)*radial+3.35*front*math.sin(math.pi*t)**.65))
            # Fit the sloped cloth crown to the actual skull along its ray.
            direction=(p-skull.center).normalized()
            surface,sn,_,_=skull.tree.ray_cast(skull.center,direction,30)
            if surface is not None and (p-surface).dot(sn)<.16:
                p+=sn*(.16-(p-surface).dot(sn))
            verts.append(p);flow.append((col/segments,t));uvs.append(uv)
            v=.027+.003*math.sin(a*6)**2;colors.append((v,v*1.03,v*.92,0))
    for row in range(rows):
        for col in range(segments):
            n=(col+1)%segments;faces.append(((row+1)*segments+col,(row+1)*segments+n,row*segments+n,row*segments+col))
    top=len(verts);verts.append(sum(verts[-segments:],Vector())/segments);flow.append((.5,1));uvs.append((.34,.62));colors.append((.027,.028,.025,0))
    for col in range(segments):faces.append((top,rows*segments+(col+1)%segments,rows*segments+col))
    inner=len(verts)
    for col in range(segments):
        a=col/segments*math.tau;b=165.65+.20*max(0,math.sin(a))-.30*max(0,-math.sin(a))
        hit,n,uv=skull.project(a,math.asin((b-.20-162)/9.6));verts.append(hit+n*.10);flow.append((col/segments,0));uvs.append(uv);colors.append((.020,.021,.019,0))
    for col in range(segments):
        n=(col+1)%segments;faces.append((col,n,inner+n,inner+col))
    cloth=part('P0_Elder_FittedCap',verts,faces,flow,uvs,colors,arm)
    verts=[];faces=[];flow=[];uvs=[];colors=[];samples=24
    for edge in (0,1):
        for col in range(samples+1):
            a=.48+col/samples*(math.pi-.96);b=165.65+.20*math.sin(a)-.10
            hit,n,uv=skull.project(a,math.asin((b-162)/9.6));extension=3.50*math.sin(math.pi*col/samples)**.65
            p=hit+n*.15+Vector((0,-.32*edge,extension*edge));verts.append(p);flow.append((col/samples,edge));uvs.append(uv);colors.append((.022,.023,.020,0))
    for col in range(samples):faces.append((col,col+1,samples+2+col,samples+1+col))
    peak=part('P0_Elder_ContactPeak',verts,faces,flow,uvs,colors,arm);bpy.context.view_layer.objects.active=peak
    mod=peak.modifiers.new('ClosedClothPeak','SOLIDIFY');mod.thickness=.16;mod.offset=-1;bpy.ops.object.modifier_apply(modifier=mod.name)
    return [cloth,peak],{'design':'broad flattened driver-cap crown sloping toward a visible 3.50cm curved peak; skull-fitted closed hem','peak_extension_cm':3.50,'roof_y_cm':171.15,'cap_width_cm':max(v.co.x for v in cloth.data.vertices)-min(v.co.x for v in cloth.data.vertices)}
