"""Bounded LOD0 expression edit, derived from the validated CharacterFixOnly source.

No rest-bone, weight, topology, UV, material, texture, hair/cap or LOD1 edits.
Use --revision 2 only for the single corrective pass after native visual review.
"""
from pathlib import Path
import sys, json, hashlib, math
import bpy
from mathutils import Vector, Matrix

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent))
from create_character_fix_only import object_contract, rig_signature, export

ROOT = Path.cwd()
SOURCE = ROOT / 'ArtSource/Blender/Working/Characters/CharacterFixOnly'
WORK = ROOT / 'ArtSource/Blender/Working/Characters/FacialExpressionFinal'
OUT = ROOT / 'ArtSource/Blender/Exports/Characters/FacialExpressionFinal'
KINDS = ('Young', 'Mature', 'Elder')
LID = {'Young': 160.57, 'Mature': 160.36, 'Elder': 160.23}

def smooth(x):
    x = min(1, max(0, x))
    return x*x*(3-2*x)

def g(x, c, w): return math.exp(-((x-c)/w)**2)

def expression(p, kind, revision):
    x,y,z = p; d = abs(x); lid = LID[kind]
    if not (151.5 < y < 163.4 and d < 5.65 and z > .7):
        return Vector()
    front = smooth((z-.7)/.5)
    top = smooth((163.4-y)/.55)
    # Release the medial brow shelf and its low inner eyelid angle together.
    # The bridge below the inner canthus remains fixed.
    hood = g(d,1.85,1.25)*g(y,lid+.65,.78)*smooth((y-(lid-.05))/.35)*top*front
    ridge = g(d,.65,1.1)*g(y,lid+1.3,.75)*smooth((y-(lid+.4))/.4)*top*front
    rim = g(d,2.35,1.15)*g(y,lid,.24)*smooth((d-1.45)/.35)*smooth((5.1-d)/.5)*front
    lift = {'Young':.30,'Mature':.15,'Elder':.24}[kind]
    retract = {'Young':.24,'Mature':.15,'Elder':.20}[kind]
    lid_lift = {'Young':.18,'Mature':.10,'Elder':.13}[kind]
    if revision == 2:
        lift *= .58
        lid_lift *= .45
    dy = lift*hood + lid_lift*rim
    dz = -retract*hood - {'Young':.16,'Mature':.10,'Elder':.16}[kind]*ridge
    # Very small lower-lid release; avoid exposing additional sclera.
    lower = g(d,3.0,1.25)*g(y,lid-1.05,.30)*front
    dz -= {'Young':.045,'Mature':.035,'Elder':.025}[kind]*lower
    # Restrained left/right variation in Mature's lid and brow, not a squint.
    asym = math.tanh(x)*({'Young':.018,'Mature':.045,'Elder':.015}[kind])
    dy += asym*(.6*hood+.4*rim)
    corner = g(d,2.48,.72)*g(y,153.42,.5)*front
    dy += {'Young':.07,'Mature':.10,'Elder':.06}[kind]*corner
    dz += {'Young':.045,'Mature':.07,'Elder':.035}[kind]*corner
    cheek = g(d,4.15,.8)*g(y,154.9,1.0)*front
    dz -= {'Young':.025,'Mature':.055,'Elder':.015}[kind]*cheek
    if revision == 2:
        # Level the centre connection instead of raising the two brow sides.
        # This avoids the concerned/wide-eyed read in the first native pass.
        dy += {'Young':.11,'Mature':.065,'Elder':.09}[kind]*ridge
        dz -= {'Young':.055,'Mature':.045,'Elder':.055}[kind]*(hood+.5*ridge)
    change = Vector((0,dy,dz))
    limit = .50 if revision == 2 else .40
    return change if change.length <= limit else change.normalized()*limit

def soften_hood_depth(body, original, kind):
    """Compact depth-only fairing of the medial crease; rim and skull fixed."""
    mesh=body.data;lid=LID[kind];neighbours=[[] for _ in mesh.vertices]
    for edge in mesh.edges:
        a,b=edge.vertices;neighbours[a].append(b);neighbours[b].append(a)
    weights=[]
    for x,y,z in original:
        d=abs(x)
        support=(smooth((y-(lid+.28))/.55)*smooth((163.35-y)/.5)*
                 smooth((3.8-d)/.8)*smooth((z-1.2)/.7))
        if d<.85 and y<lid+.85:support=0
        weights.append(support)
    before=[v.co.copy() for v in mesh.vertices]
    for _ in range(6):
        positions=[v.co.copy() for v in mesh.vertices]
        for v,w in zip(mesh.vertices,weights):
            links=neighbours[v.index]
            if w>0 and links:
                average=sum(positions[i].z for i in links)/len(links)
                v.co.z+=(average-positions[v.index].z)*.18*w
    for v,p in zip(mesh.vertices,original):
        change=v.co-p
        if change.length>.5:v.co=p+change.normalized()*.5
    return {'passes':6,'depth_only':True,
            'max_added_delta_cm':max((v.co-p).length for v,p in zip(mesh.vertices,before))}

def orient_eyes(obj, kind):
    original = [v.co.copy() for v in obj.data.vertices]
    down = {'Young':2.0,'Mature':2.8,'Elder':2.3}[kind]
    convergence = {'Young':1.1,'Mature':1.4,'Elder':1.0}[kind]
    for side in (-1,1):
        vertices = [v for v in obj.data.vertices if v.co.x*side > 0]
        centre = Vector([(min(v.co[i] for v in vertices)+max(v.co[i] for v in vertices))*.5 for i in range(3)])
        # Local +Y is up, +Z is face-forward. Positive X rotation looks down.
        rotation = Matrix.Rotation(math.radians(down),3,'X') @ Matrix.Rotation(math.radians(-side*convergence),3,'Y')
        for v in vertices: v.co = centre + rotation @ (v.co-centre)
    return {'down_degrees':down,'convergence_degrees_per_eye':convergence,
            'max_vertex_delta_cm':max((v.co-p).length for v,p in zip(obj.data.vertices,original))}

def main():
    args = sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    revision = int(args[args.index('--revision')+1]) if '--revision' in args else 1
    assert revision in (1,2)
    WORK.mkdir(parents=True,exist_ok=True);OUT.mkdir(parents=True,exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    report = {'source':str(SOURCE),'blender':bpy.app.version_string,'revision':revision,
              'lod1_changed':False,'textures_materials_animations_changed':False,'variants':[]}
    for kind in KINDS:
        name='SK_V2_Seated_'+kind;source=SOURCE/(name+'.blend')
        source_hash=hashlib.sha256(source.read_bytes()).hexdigest()
        bpy.ops.wm.open_mainfile(filepath=str(source))
        arm=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
        rig=rig_signature(arm)
        objects={o.name:o for o in bpy.context.scene.objects if o.type=='MESH'}
        before={n:object_contract(o) for n,o in objects.items()}
        body=objects['CC_Base_Body'];original=[v.co.copy() for v in body.data.vertices]
        for v,p in zip(body.data.vertices,original): v.co += expression(p,kind,revision)
        fairing=soften_hood_depth(body,original,kind) if revision==2 else None
        changed=[(v.co-p).length for v,p in zip(body.data.vertices,original) if (v.co-p).length > 1e-6]
        for v,p in zip(body.data.vertices,original):
            if p.y >= 163.4 or p.y <= 151.5 or abs(p.x)>=5.65 or p.z<=.7: assert v.co==p
        if body.data.has_custom_normals: body.data.normals_split_custom_set([(0,0,0)]*len(body.data.loops))
        gaze=orient_eyes(objects['CC_Base_Eye'],kind)
        if objects['CC_Base_Eye'].data.has_custom_normals:
            objects['CC_Base_Eye'].data.normals_split_custom_set([(0,0,0)]*len(objects['CC_Base_Eye'].data.loops))
        after={n:object_contract(o) for n,o in objects.items()}
        for n in objects:
            for key in before[n]:
                if key=='positions' and n in ('CC_Base_Body','CC_Base_Eye'):continue
                assert before[n][key]==after[n][key],(kind,n,key)
        assert rig_signature(arm)==rig
        fbx=OUT/(name+'.fbx');export(fbx,arm)
        bpy.ops.wm.save_as_mainfile(filepath=str(WORK/(name+'.blend')))
        assert hashlib.sha256(source.read_bytes()).hexdigest()==source_hash
        report['variants'].append({'identity':kind,'source_sha256':source_hash,'body_changed_vertices':len(changed),
            'body_max_delta_cm':max(changed),'eye_orientation':gaze,'bones':len(arm.data.bones),
            'corrective_depth_fairing':fairing,
            'rig_rest_sha256':rig,'contracts_exact_except_face_eye_positions':True,
            'all_hair_cap_clothing_exact':True,'upper_forehead_exact':True,'objects':after,
            'fbx_sha256':hashlib.sha256(fbx.read_bytes()).hexdigest()})
        print('FACIAL_EXPRESSION_VARIANT',kind,len(changed),max(changed),gaze)
    (OUT/'facial_expression_manifest.json').write_text(json.dumps(report,indent=2))
    print('FACIAL_EXPRESSION_DCC_PASS revision',revision)

if __name__=='__main__':main()
