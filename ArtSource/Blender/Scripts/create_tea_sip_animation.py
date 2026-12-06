"""Seated "sip tea while waiting" clip per identity on the FinalMax 101-bone seated rig.

The right hand reaches the drink that DominoTableProps::Placement() puts at this seat (the
sitter's right, 32 cm lateral), grips it, lifts it to the lips, sips and puts it back on the
exact spot. The clip starts and ends on the identity idle's frame 0, the legs are never touched,
and every frame is checked against the table rim (76 cm).

Run:  blender -b --python ArtSource/Blender/Scripts/create_tea_sip_animation.py -- <project> [--renders]
Rig space (cm): x lateral (+x = character's left), y up, z forward. Floor y=53, table edge z=+32,
rim / drink base y=129 (UE 76 cm). TEA_GRAB / TEA_RELEASE are mirrored in
ADominoCharacterPresentation (TeaSipGrabSeconds / TeaSipReleaseSeconds); keep them identical.
"""
import bpy, sys, math, json
from pathlib import Path
from mathutils import Vector, Matrix, Quaternion

argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
ROOT = Path(argv[0]) if argv else Path.cwd()
RENDERS = '--renders' in argv
OUT = ROOT / 'ArtSource/Blender/Exports/Characters/FinalMax'
WORK = ROOT / 'ArtSource/Blender/Working/Characters/FinalMax'
SHOTS = ROOT / 'Saved/TeaSip/BlenderShots'
FURNITURE = ROOT / 'Saved/SitPlace'
GLASS_FBX = ROOT / 'ArtSource/Blender/Exports/ReferencePolish/SM_Ref_ArmuduTea.fbx'
FPS = 30

_src = (ROOT / 'ArtSource/Blender/Scripts/create_final_max_characters.py').read_text()
exec(compile(_src[_src.index('def rotation_about'):_src.index('def export_animation')], 'final_max_pose_helpers', 'exec'), globals())
_sit = (ROOT / 'ArtSource/Blender/Scripts/create_sit_place_animations.py').read_text()
exec(compile(_sit[_sit.index('def smooth'):_sit.index("report = {'source_reference'")], 'sit_place_helpers', 'exec'), globals())

# ---------------------------------------------------------------- timing (seconds)
TEA_SECONDS = 3.2
TEA_GRAB = 0.95      # hand closes on the glass; C++ attaches the prop here
TEA_RELEASE = 2.62   # glass is back on its spot; C++ detaches and restores it here
IDLE_SECONDS = {'Young': 6.7, 'Mature': 7.3, 'Elder': 8.1}

# ---------------------------------------------------------------- seat geometry (mirrors DominoTableProps::Placement)
SIZE = .96
TABLE_TOP = 76.0


def seat_geometry(kind):
    """Across (Mature) sits on a short side; Left (Young) and Right (Elder) on the long sides."""
    along_x = kind == 'Mature'
    half = 56 * SIZE if along_x else 56 * 1.3 * SIZE
    inset = 15 if along_x else 22
    seat = half + 32
    forward = seat - (half - inset)
    lateral_half = 56 * 1.3 * SIZE if along_x else 56 * SIZE
    return {'glass': Vector((-32.0, TABLE_TOP + 53, forward)), 'table_half_depth': half, 'lateral_half': lateral_half}


# Grip: palm faces the glass from the outer-back side, fingers wrap forward/medially, thumb up.
PALM_N = Vector((.8, 0, -.6)).normalized()
FINGERS = Vector((.6, -.35, .8)).normalized()  # reach over the rim and down onto the waist
GRIP_HEIGHT = 5.0
PALM_OFFSET = 4.3
WRIST_BACK = 4.8
RIM_HEIGHT = 7.2
RIM_RADIUS = 2.5


def grip_matrix(glass_base):
    x = -PALM_N
    y = FINGERS
    z = x.cross(y).normalized()
    m = Matrix((x, y, z)).transposed().to_4x4()
    centre = glass_base + Vector((0, GRIP_HEIGHT, 0))
    m.translation = centre - PALM_N * PALM_OFFSET - FINGERS * WRIST_BACK
    return m


def sip_glass(lips, tilt, yaw=math.radians(40)):
    """Glass frame whose near rim touches the lower lip at the given tilt (radians toward the face)."""
    rot = Matrix.Rotation(-tilt, 4, 'X') @ Matrix.Rotation(yaw, 4, 'Y')
    axis = rot.to_3x3() @ Vector((0, 1, 0))
    near = Vector((0, -math.sin(tilt), -math.cos(tilt)))
    contact = lips + Vector((0, -.6, .5))
    base = contact - axis * RIM_HEIGHT - near * RIM_RADIUS
    m = rot.copy()
    m.translation = base
    return m


def interp_frames(keys, t):
    """keys: [(t, Matrix)] -> Catmull-Rom position, smoothstep slerp rotation."""
    if t <= keys[0][0]:
        return keys[0][1].copy()
    if t >= keys[-1][0]:
        return keys[-1][1].copy()
    i = max(j for j in range(len(keys) - 1) if keys[j][0] <= t)
    u = (t - keys[i][0]) / (keys[i + 1][0] - keys[i][0])
    p = [keys[max(i - 1, 0)][1].translation, keys[i][1].translation, keys[i + 1][1].translation, keys[min(i + 2, len(keys) - 1)][1].translation]
    pos = .5 * (2 * p[1] + (-p[0] + p[2]) * u + (2 * p[0] - 5 * p[1] + 4 * p[2] - p[3]) * u * u + (-p[0] + 3 * p[1] - 3 * p[2] + p[3]) * u ** 3)
    s = u * u * (3 - 2 * u)
    q = keys[i][1].to_quaternion().slerp(keys[i + 1][1].to_quaternion(), s)
    m = q.to_matrix().to_4x4()
    m.translation = pos
    return m


def lips_local(arm):
    """Front of the lower lip, in head-bone space, from the deformed body at idle frame 0."""
    deps = bpy.context.evaluated_depsgraph_get()
    body = bpy.data.objects['CC_Base_Body']
    e = body.evaluated_get(deps)
    mesh = e.to_mesh()
    t = arm.matrix_world.inverted() @ body.matrix_world
    best = None
    for v in mesh.vertices:
        p = t @ v.co
        if abs(p.x) < 1.2 and 151.0 < p.y < 154.5 and (best is None or p.z > best.z):
            best = p.copy()
    e.to_mesh_clear()
    head = arm.pose.bones['CC_Base_Head'].matrix
    return head.inverted() @ best, best


class Clip:
    def __init__(self, arm, kind, idle0, lips_head):
        self.arm, self.kind, self.idle0, self.lips_head = arm, kind, idle0, lips_head
        pb = arm.pose.bones
        apply(arm, idle0)
        self.geo = seat_geometry(kind)
        self.glass0 = Matrix.Translation(self.geo['glass'])
        self.grip = grip_matrix(self.geo['glass'])
        self.hand_in_glass = self.glass0.inverted() @ self.grip
        self.idle_hand = {s: pb[f'CC_Base_{s}_Hand'].matrix.copy() for s in 'LR'}
        self.ankles = {s: pb[f'CC_Base_{s}_Foot'].head.copy() for s in 'LR'}
        self.lean = self.find_lean()

    # Lean just far enough that the wrist reaches the grip without locking the elbow.
    def find_lean(self):
        pb = self.arm.pose.bones
        upper, fore, hand = [pb[f'CC_Base_R_{n}'] for n in ('Upperarm', 'Forearm', 'Hand')]
        reach = ((fore.head - upper.head).length + (hand.head - fore.head).length) * .955
        for step in range(0, 61):
            lean = step * .01
            apply(self.arm, self.idle0)
            self.bend_spine(lean, 0, 0)
            if (self.grip.translation - pb['CC_Base_R_Upperarm'].head).length <= reach:
                apply(self.arm, self.idle0)
                return lean
        raise RuntimeError(f'{self.kind}: glass out of reach')

    def bend_spine(self, lean, back, look_right):
        pb = self.arm.pose.bones
        twist = .55 * lean
        for name, share in (('CC_Base_Waist', .30), ('CC_Base_Spine01', .35), ('CC_Base_Spine02', .35)):
            rotation_about(pb[name], Matrix.Rotation((lean - back) * share, 4, 'X'))
        # Turn the chest so the right shoulder leads the reach.
        rotation_about(pb['CC_Base_Spine02'], Matrix.Rotation(twist * .6, 4, 'Y'))
        rotation_about(pb['CC_Base_Spine01'], Matrix.Rotation(twist * .4, 4, 'Y'))
        rotation_about(pb['CC_Base_Head'], Matrix.Rotation(-.40 * lean - .12 * back, 4, 'X') @ Matrix.Rotation(-twist - look_right, 4, 'Y'))

    def glass_at(self, t, lips):
        g0 = self.glass0
        up = lambda m, h: Matrix.Translation(Vector((0, h, 0))) @ m
        lifted = up(g0, 4.0)
        s1 = sip_glass(lips, math.radians(38))
        s2 = sip_glass(lips, math.radians(56))
        s3 = sip_glass(lips, math.radians(30))
        mid = interp_frames([(0, lifted), (1, s1)], .5)
        mid = up(mid, 5.0)
        mid2 = interp_frames([(0, s3), (1, lifted)], .5)
        mid2 = up(mid2, 3.0)
        keys = [(TEA_GRAB, g0), (1.12, lifted), (1.38, mid), (1.66, s1), (1.92, s2), (2.12, s3),
                (2.30, mid2), (2.46, up(g0, 2.0)), (TEA_RELEASE, g0)]
        return interp_frames(keys, t)

    def hand_target(self, t, glass):
        if TEA_GRAB <= t <= TEA_RELEASE:
            return glass @ self.hand_in_glass
        rest = self.idle_hand['R']
        pre = self.grip.copy()
        pre.translation = self.grip.translation + Vector((-2.5, 4.0, -6.0))
        lift = rest.copy()
        lift.translation = rest.translation + Vector((-1.0, 3.0, 1.0))
        if t < TEA_GRAB:
            return interp_frames([(0, rest), (.28, lift), (.72, pre), (TEA_GRAB, self.grip)], t)
        back = rest.copy()
        back.translation = rest.translation + Vector((-1.0, 2.5, 1.0))
        return interp_frames([(TEA_RELEASE, self.grip), (2.80, pre), (3.02, back), (3.15, rest)], t)

    def pose(self, t):
        arm, pb = self.arm, self.arm.pose.bones
        apply(arm, self.idle0)
        reach = smooth(.15, .85, t) * (1 - smooth(1.05, 1.55, t)) + smooth(2.08, 2.45, t) * (1 - smooth(2.62, 3.05, t))
        drink = smooth(1.30, 1.70, t) * (1 - smooth(2.05, 2.40, t))
        sip = math.sin(math.pi * smooth(1.66, 2.12, t))
        look = .16 * reach
        self.bend_spine(self.lean * reach, .035 * drink + .09 * sip, look)
        lips = pb['CC_Base_Head'].matrix @ self.lips_head
        glass = self.glass_at(t, lips)
        target = self.hand_target(t, glass)
        upper, fore, hand = [pb[f'CC_Base_R_{n}'] for n in ('Upperarm', 'Forearm', 'Hand')]
        pole = Vector((-1, -.35, -.15)).lerp(Vector((-.4, -1, .3)), drink)
        two_bone(upper, fore, hand, target.translation, pole)
        error = (hand.head - target.translation).length
        m = target.to_3x3().to_4x4()
        m.translation = hand.head.copy()
        hand.matrix = m
        update()
        grip = smooth(.80, TEA_GRAB, t) * (1 - smooth(TEA_RELEASE, 2.76, t))
        spread = math.sin(math.pi * smooth(.45, TEA_GRAB, t)) * (t < TEA_GRAB) + math.sin(math.pi * smooth(TEA_RELEASE, 2.9, t)) * (t > TEA_RELEASE)
        curl_fingers(arm, 'R', -1, .42 * grip - .12 * spread)
        # The left hand stays on the rail (it rides up a few millimetres as the torso leans over it).
        lu, lf, lh = [pb[f'CC_Base_L_{n}'] for n in ('Upperarm', 'Forearm', 'Hand')]
        two_bone(lu, lf, lh, self.idle_hand['L'].translation + Vector((0, .8 * reach, 0)), Vector((1, -.8, -.1)))
        lm = self.idle_hand['L'].to_3x3().to_4x4()
        lm.translation = lh.head.copy()
        lh.matrix = lm
        update()
        # Restore the idle finger curl on the left hand (children follow the hand matrix already).
        envelope = smooth(0, .26, t) * (1 - smooth(2.95, TEA_SECONDS, t))
        blend_to(arm, self.idle0, 1 - envelope)
        return glass, error if .2 < t < 3.0 else 0.0, lips


def place_glass(obj, arm, glass):
    obj.matrix_world = arm.matrix_world @ glass @ Matrix.Diagonal((100, 100, 100, 1)) @ Matrix.Rotation(-math.pi / 2, 4, 'X')


def import_glass():
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(GLASS_FBX))
    new = [o for o in set(bpy.data.objects) - before if o.type == 'MESH']
    for o in set(bpy.data.objects) - before:
        if o.type != 'MESH':
            bpy.data.objects.remove(o, do_unlink=True)
    for o in new:
        o.data.transform(o.matrix_world)
        o.parent = None
        o.matrix_world = Matrix.Identity(4)
    bpy.ops.object.select_all(action='DESELECT')
    for o in new:
        o.select_set(True)
    bpy.context.view_layer.objects.active = new[0]
    if len(new) > 1:
        bpy.ops.object.join()
    glass = bpy.context.view_layer.objects.active
    glass.name = 'TeaGlass'
    glass.color = (.8, .45, .15, 1)
    return glass


def setup_scene(kind, geo):
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'
    scene.display.shading.color_type = 'OBJECT'
    scene.render.resolution_x, scene.render.resolution_y = 560, 560
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(FURNITURE / 'table.fbx'))
    for o in set(bpy.data.objects) - before:
        if o.type != 'MESH' or o.name.startswith('UCX'):
            bpy.data.objects.remove(o, do_unlink=True)
        else:
            o.location = (0, -(32 + geo['table_half_depth']) / 100, .53)
            if kind == 'Mature':
                o.scale = (o.scale.x * 1.248, o.scale.y * .96, o.scale.z)
            else:
                o.scale = (o.scale.x * .96, o.scale.y * 1.248, o.scale.z)
            o.color = (.35, .2, .1, 1)
    cam = bpy.data.objects.new('TeaCam', bpy.data.cameras.new('TeaCam'))
    scene.collection.objects.link(cam)
    scene.camera = cam
    floor = bpy.data.meshes.new('Floor')
    floor.from_pydata([(-3, -3, .53), (3, -3, .53), (3, 3, .53), (-3, 3, .53)], [], [(0, 1, 2, 3)])
    scene.collection.objects.link(bpy.data.objects.new('Floor', floor))
    return cam


report = {'grab_seconds': TEA_GRAB, 'release_seconds': TEA_RELEASE, 'seconds': TEA_SECONDS, 'clips': []}
SHOTS.mkdir(parents=True, exist_ok=True)
for kind in ('Young', 'Mature', 'Elder'):
    bpy.ops.wm.open_mainfile(filepath=str(WORK / f'SK_V2_Seated_{kind}.blend'))
    arm = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
    arm.animation_data_clear()
    baseline = snapshot(arm)
    author_pose(arm, baseline, 'Idle_' + kind, kind, 0, IDLE_SECONDS[kind])
    idle0 = snapshot(arm)
    lips_head, lips_rest = lips_local(arm)
    clip = Clip(arm, kind, idle0, lips_head)
    glass_obj = import_glass()
    chair = None
    cam = None
    if RENDERS:
        chair, _grip = chair_grip_local()
        chair.color = (.35, .22, .14, 1)
        chair.location = (0, .24, .53)
        cam = setup_scene(kind, clip.geo)
    scene = bpy.context.scene
    scene.render.fps, scene.render.fps_base = FPS, 1.0
    last = round(TEA_SECONDS * FPS)
    scene.frame_start, scene.frame_end = 0, last
    arm.animation_data_create()
    arm.animation_data.action = bpy.data.actions.new('A_V2_TeaSip_' + kind)
    surfaces = source_arm_surface_indices()
    lateral = clip.geo['lateral_half']
    arm_min, arm_at = 999, None
    body_min, body_at = 999, None
    max_error, err_at = 0, None
    ankle_drift = 0
    lip_min = 999
    for frame in range(last + 1):
        t = frame / FPS
        scene.frame_set(frame)
        glass, error, lips = clip.pose(t)
        if error > max_error:
            max_error, err_at = error, frame
        hand = arm.pose.bones['CC_Base_R_Hand'].head
        lip_min = min(lip_min, (hand - lips).length)
        for s in 'LR':
            ankle_drift = max(ankle_drift, (arm.pose.bones[f'CC_Base_{s}_Foot'].head - clip.ankles[s]).length)
        deps = bpy.context.evaluated_depsgraph_get()
        for name, indices in surfaces.items():
            obj = bpy.data.objects[name]
            e = obj.evaluated_get(deps)
            mesh = e.to_mesh()
            tr = arm.matrix_world.inverted() @ obj.matrix_world
            for index in indices:
                p = tr @ mesh.vertices[index].co
                if p.z > 32 and abs(p.x) < lateral and p.y - 53 < arm_min:
                    arm_min, arm_at = p.y - 53, (frame, tuple(round(v, 1) for v in p))
            e.to_mesh_clear()
        if frame % 3 == 0:
            for p in body_points(arm):
                if p.z > 32 and abs(p.x) < lateral and p.y > 110 and p.y - 53 < body_min:
                    body_min, body_at = p.y - 53, (frame, tuple(round(v, 1) for v in p))
        key_all(arm, frame)
        if RENDERS and frame in (0, 15, 28, 40, 52, 58, 66, 74, 79, 88, 96):
            place_glass(glass_obj, arm, glass)
            render(cam, SHOTS / f'{kind}_side_{frame:03d}.png', (2.2, -.55, 1.55), (0, -.3, 1.25))
            render(cam, SHOTS / f'{kind}_front_{frame:03d}.png', (-.25, -1.75, 1.75), (-.12, -.1, 1.35), 30)
            render(cam, SHOTS / f'{kind}_face_{frame:03d}.png', (-.85, -.75, 1.6), (-.05, 0, 1.5), 45)
    scene.frame_set(0)
    first = max((arm.pose.bones[n].matrix_basis.to_translation() - idle0[n].to_translation()).length + (arm.pose.bones[n].matrix_basis.to_quaternion().rotation_difference(idle0[n].to_quaternion()).angle) for n in idle0)
    scene.frame_set(last)
    end = max((arm.pose.bones[n].matrix_basis.to_translation() - idle0[n].to_translation()).length + (arm.pose.bones[n].matrix_basis.to_quaternion().rotation_difference(idle0[n].to_quaternion()).angle) for n in idle0)
    failures = []
    if arm_min < 76.15 or body_min < 76.15:
        failures.append(f'table clearance arm={arm_min} body={body_min}')
    if max_error > .5:
        failures.append(f'wrist missed its target by {max_error} cm at frame {err_at}')
    if ankle_drift > .05:
        failures.append(f'feet moved {ankle_drift} cm')
    if first > 1e-4 or end > 1e-4:
        failures.append(f'clip does not start/end on idle frame 0 ({first}, {end})')
    entry = {'clip': f'A_V2_TeaSip_{kind}', 'frames': last + 1, 'lean_rad': clip.lean,
             'glass_rest_rig_cm': list(clip.geo['glass']), 'glass_rest_ue_actor_cm': [clip.geo['glass'].z, 32.0, TABLE_TOP - 45],
             'lips_rest_rig_cm': list(lips_rest), 'min_arm_surface_cm': arm_min, 'arm_at': arm_at,
             'min_body_beyond_table_edge_cm': body_min, 'body_at': body_at, 'max_wrist_error_cm': max_error,
             'max_ankle_drift_cm': ankle_drift, 'first_frame_idle0_error': first, 'final_frame_idle0_error': end,
             'min_wrist_to_lips_cm': lip_min}
    report['clips'].append(entry)
    print(('TEA_SIP_FAIL ' + '; '.join(failures) + ' ' if failures else 'TEA_SIP_PASS ') + json.dumps(entry, default=str))
    if failures and '--keep-going' not in argv:
        raise RuntimeError(kind + ': ' + '; '.join(failures))
    if not failures:
        export(arm, f'A_V2_TeaSip_{kind}')
(OUT / 'tea_sip_manifest.json').write_text(json.dumps(report, indent=2, default=str))
print('TEA_SIP_DONE')
