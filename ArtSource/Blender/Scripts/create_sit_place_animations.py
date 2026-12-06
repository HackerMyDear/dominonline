"""Sit-down (per identity) and an alternative tile-place gesture on the FinalMax 101-bone seated rig.

Motion reference: ArtSource/DominoPlayer/DominoPlayer.fbx (SK_SuitedPlayer take: stand -> sit,
reach, pick a tile, place it). That take is a straight vertical drop with sliding feet on a
50-bone rig, so it is not retargeted bone-for-bone. Its beats are re-authored here on the
CC_Base rig with planted feet, a pulled-out chair, a scoot-in and a pick/lift/tap gesture.

Run:  blender -b --python ArtSource/Blender/Scripts/create_sit_place_animations.py -- <project> [--renders]
Rig space (cm): x lateral (+x = character's left), y up, z forward. Floor is y=53, the
table edge is z=+32 and the rim top y=129 (UE 76 cm). SitChairPullback() in
DominoCharacterPresentation.cpp mirrors chair_pullback() below; keep them identical.
"""
import bpy, sys, math, json
from pathlib import Path
from mathutils import Vector, Matrix, Quaternion

argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
ROOT = Path(argv[0]) if argv else Path.cwd()
RENDERS = '--renders' in argv
OUT = ROOT / 'ArtSource/Blender/Exports/Characters/FinalMax'
WORK = ROOT / 'ArtSource/Blender/Working/Characters/FinalMax'
SHOTS = ROOT / 'Saved/SitPlace/BlenderShots'
FURNITURE = ROOT / 'Saved/SitPlace'
FPS = 30

# Reuse the exact FinalMax pose helpers so the last sit frame equals idle frame 0.
_src = (ROOT / 'ArtSource/Blender/Scripts/create_final_max_characters.py').read_text()
_helpers = _src[_src.index('def rotation_about'):_src.index('def export_animation')]
exec(compile(_helpers, 'final_max_pose_helpers', 'exec'), globals())

# ---------------------------------------------------------------- shared timing
SIT_SECONDS = 3.2
PULLBACK_CM = 30.0
STEP_R = (1.50, 1.85)
STEP_L = (2.05, 2.40)


def smooth(a, b, t):
    return blend_smooth((t - a) / (b - a))


def chair_pullback(t):
    """Chair (and seated pelvis) distance behind the authored seat, cm. Mirrored in C++."""
    return PULLBACK_CM * (1 - .5 * smooth(1.45, 1.85, t) - .5 * smooth(2.00, 2.40, t))


def update():
    bpy.context.view_layer.update()


def set_translation(bone, position):
    m = bone.matrix.copy()
    m.translation = position
    bone.matrix = m
    update()


def two_bone(upper, lower, end, target, pole):
    """Aim a two-bone chain so end.head reaches target with the middle joint toward pole."""
    a, b, c = upper.head.copy(), lower.head.copy(), end.head.copy()
    l1, l2 = (b - a).length, (c - b).length
    axis = target - a
    d = min(axis.length, (l1 + l2) * .997)
    axis.normalize()
    p = (pole - axis * pole.dot(axis)).normalized()
    along = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
    mid = a + axis * along + p * math.sqrt(max(0, l1 * l1 - along * along))
    aim(upper, lower.head.copy(), mid)
    aim(lower, end.head.copy(), a + axis * d)


def orient(bone, forward, palm_x):
    forward = forward.normalized()
    x = (palm_x - forward * palm_x.dot(forward)).normalized()
    m = Matrix((x, forward, x.cross(forward))).transposed().to_4x4()
    m.translation = bone.head.copy()
    bone.matrix = m
    update()


def curl_fingers(arm, side, sign, amount):
    for finger in ('Index', 'Mid', 'Ring', 'Pinky', 'Thumb'):
        for segment in range(1, 4):
            bone = arm.pose.bones.get(f'CC_Base_{side}_{finger}{segment}')
            if not bone:
                continue
            c = (.10, .16, .10)[segment - 1] * (.70 if finger == 'Thumb' else 1) + amount * (.8 if finger == 'Thumb' else 1)
            bone.rotation_mode = 'QUATERNION'
            bone.rotation_quaternion = bone.rotation_quaternion @ Quaternion((0, 0, 1), -sign * c)
    update()


def snapshot(arm):
    return {b.name: b.matrix_basis.copy() for b in arm.pose.bones}


def apply(arm, pose):
    for b in arm.pose.bones:
        b.matrix_basis = pose[b.name]
    update()


def blend_to(arm, pose, w):
    if w <= 0:
        return
    for b in arm.pose.bones:
        a = b.matrix_basis
        t = pose[b.name]
        la, ra, sa = a.decompose()
        lt, rt, st = t.decompose()
        b.matrix_basis = Matrix.LocRotScale(la.lerp(lt, w), ra.slerp(rt, w), sa.lerp(st, w))
    update()


def key_all(arm, frame):
    for bone in arm.pose.bones:
        bone.rotation_mode = 'QUATERNION'
        for channel in ('location', 'rotation_quaternion', 'scale'):
            bone.keyframe_insert(data_path=channel, frame=frame)


# ---------------------------------------------------------------- furniture probe
def chair_grip_local():
    """Armrest top-front grip from the live SM_PM31_LoungeChair export (UE cm, chair space)."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(FURNITURE / 'chair.fbx'))
    new = [o for o in set(bpy.data.objects) - before]
    lod0 = next(o for o in new if o.type == 'MESH' and o.name.endswith('LOD0'))
    pts = [lod0.matrix_world @ v.co for v in lod0.data.vertices]
    world = lod0.matrix_world.copy()
    lod0.parent = None
    lod0.matrix_world = world
    for o in new:
        if o is not lod0:
            bpy.data.objects.remove(o, do_unlink=True)
    for c in list(lod0.users_collection):
        c.objects.unlink(lod0)
    bpy.context.scene.collection.objects.link(lod0)
    arm_pts = [p for p in pts if p.z > .62 and abs(p.x) > .26]
    front = min(p.y for p in arm_pts)  # Blender -Y is the chair's front (UE +Y)
    near = [p for p in arm_pts if p.y < front + .07]
    x = sum(abs(p.x) for p in near) / len(near)
    top = max(p.z for p in near)
    return lod0, {'x': x * 100, 'top': top * 100, 'front': -front * 100 - 11}


# ---------------------------------------------------------------- sit-down
def author_sit(arm, baseline, idle0, kind, t, grip, rest):
    apply(arm, baseline)
    pb = arm.pose.bones
    hip = pb['CC_Base_Hip']
    rest_hip = rest['hip']
    l1, l2 = rest['l1'], rest['l2']
    pull = chair_pullback(t)
    # Standing: feet slightly apart just in front of the pulled-out seat.
    stand_feet = {'L': Vector((9.5, rest['ankle_y'], 6.0)), 'R': Vector((-9.5, rest['ankle_y'], 6.0))}
    hip_drop = rest_hip.y - rest['thigh_y']
    stand = Vector((0, rest['ankle_y'] + .975 * (l1 + l2) + hip_drop - 1.0, 2.0))
    seated = rest_hip + Vector((0, 0, -pull))
    s = smooth(.30, 1.30, t)
    pos = Vector((0, stand.y + (seated.y - stand.y) * s, stand.z + (seated.z - stand.z) * (1 - (1 - s) ** 1.6)))
    # Settle on the cushion with a small rebound; scoot pushes add a slight lift.
    pos.y -= 1.2 * math.sin(math.pi * smooth(1.18, 1.45, t)) * (t > 1.18)
    feet = {}
    for side, (a, b) in (('R', STEP_R), ('L', STEP_L)):
        u = smooth(a, b, t)
        f = stand_feet[side].lerp(rest['ankle'][side], u)
        f.y += 7.0 * math.sin(math.pi * u)
        feet[side] = f
    # Keep legs reachable: lower the pelvis rather than stretching a knee.
    for side in ('L', 'R'):
        joint = pos + rest['thigh_off'][side]
        span = (feet[side] - joint).length
        limit = (l1 + l2) * .985
        if span > limit:
            dz = feet[side].z - joint.z
            dx = feet[side].x - joint.x
            dy = math.sqrt(max(0, limit * limit - dz * dz - dx * dx))
            pos.y = min(pos.y, feet[side].y + dy - rest['thigh_off'][side].y)
    set_translation(hip, pos)
    # Forward lean peaks as the hips travel back over the seat edge.
    lean = .46 * math.sin(math.pi * smooth(.22, 1.40, t)) ** 1.2
    lean += .07 * math.sin(math.pi * smooth(1.45, 1.85, t)) + .07 * math.sin(math.pi * smooth(2.00, 2.40, t))
    stand_up = .06 * (1 - s)
    for name, share in (('CC_Base_Waist', .30), ('CC_Base_Spine01', .35), ('CC_Base_Spine02', .35)):
        rotation_about(pb[name], Matrix.Rotation(lean * share - stand_up * share, 4, 'X'))
    rotation_about(pb['CC_Base_Head'], Matrix.Rotation(-.55 * lean + .10 * (1 - s), 4, 'X'))
    for side, sign in (('L', 1), ('R', -1)):
        thigh, calf, foot = [pb[f'CC_Base_{side}_{n}'] for n in ('Thigh', 'Calf', 'Foot')]
        two_bone(thigh, calf, foot, feet[side], Vector((sign * .12, .25, 1)))
        m = rest['foot_rot'][side].copy()
        m.translation = foot.head.copy()
        foot.matrix = m
        update()
    for side, sign in (('L', 1), ('R', -1)):
        upper, fore, hand = [pb[f'CC_Base_{side}_{n}'] for n in ('Upperarm', 'Forearm', 'Hand')]
        shoulder = upper.head.copy()
        hang = shoulder + Vector((sign * 4.5, -50.0, 5.0))
        armrest = Vector((sign * grip['x'], grip['top'] + 53 + 4.0, grip['front'] - 24 - pull))
        g = smooth(.70, 1.20, t)
        target = hang.lerp(armrest, g)
        target.y += 6.0 * math.sin(math.pi * g)
        # Release the armrests and arc the hands over the rim onto the table.
        u = smooth(2.40, 2.95, t)
        idle_head, idle_rot = rest['idle_hand'][side]
        over = Vector((armrest.x + (idle_head.x - armrest.x) * .6, 147.0, 20.0))
        arc = armrest * (1 - u) ** 2 + over * 2 * u * (1 - u) + idle_head * u * u
        target = target.lerp(arc, min(1, u * 4)) if u > 0 else target
        two_bone(upper, fore, hand, target, Vector((sign * .8, -.15, -1)).lerp(Vector((sign, -.8, -.1)), u))
        hang_fwd = Vector((sign * .05, -1, .18))
        rest_fwd = Vector((sign * .10, -.25, 1))
        fwd = hang_fwd.lerp(rest_fwd, g)
        palm_hang = Vector((-1, 0, 0))
        palm_rest = Vector((0, -sign, 0))
        orient(hand, fwd, palm_hang.lerp(palm_rest, g))
        if u > 0:
            m = hand.matrix.to_quaternion().slerp(idle_rot, u).to_matrix().to_4x4()
            m.translation = hand.head.copy()
            hand.matrix = m
            update()
        curl_fingers(arm, side, sign, .05 + .18 * g * (1 - u))
    blend_to(arm, idle0, smooth(2.80, 3.12, t))


def rest_metrics(arm):
    pb = arm.pose.bones
    r = {'hip': pb['CC_Base_Hip'].head.copy(), 'ankle': {}, 'foot_rot': {}, 'thigh_off': {}}
    for side in ('L', 'R'):
        thigh, calf, foot = [pb[f'CC_Base_{side}_{n}'] for n in ('Thigh', 'Calf', 'Foot')]
        r['l1'] = (calf.head - thigh.head).length
        r['l2'] = (foot.head - calf.head).length
        r['ankle'][side] = foot.head.copy()
        r['foot_rot'][side] = foot.matrix.to_3x3().to_4x4()
        r['thigh_off'][side] = thigh.head - r['hip']
        r['ankle_y'] = foot.head.y
        r['thigh_y'] = thigh.head.y
    return r


# ---------------------------------------------------------------- place-tile variant
PLAY_B_SECONDS = 1.0
# (seconds, x, height, forward, curl). The .42 s key is the shared tile release.
PLAY_B_KEYS = [(0.00, -15.8, 135.8, 29.8, 0.00), (0.14, -13.6, 138.6, 33.6, .22), (0.30, -9.0, 151.5, 41.0, .22),
               (0.42, -5.5, 139.2, 46.8, .22), (0.50, -5.6, 139.8, 46.4, .04), (0.70, -11.0, 140.6, 38.0, 0.0),
               (1.00, -15.8, 135.8, 29.8, 0.00)]


def catmull(keys, t):
    for i in range(len(keys) - 1):
        if keys[i][0] <= t <= keys[i + 1][0]:
            break
    p0, p1, p2, p3 = keys[max(i - 1, 0)], keys[i], keys[i + 1], keys[min(i + 2, len(keys) - 1)]
    u = (t - p1[0]) / (p2[0] - p1[0])
    out = []
    for k in range(1, len(p1)):
        a, b, c, d = p0[k], p1[k], p2[k], p3[k]
        out.append(.5 * (2 * b + (-a + c) * u + (2 * a - 5 * b + 4 * c - d) * u * u + (-a + 3 * b - 3 * c + d) * u ** 3))
    return out


def author_play_b(arm, baseline, seconds):
    """Same seated base as A_V2_PlayDomino (Mature); right hand picks, lifts and taps."""
    apply(arm, baseline)
    pb = arm.pose.bones
    t = seconds / PLAY_B_SECONDS
    breath = math.sin(t * math.tau)
    reach = math.sin(math.pi * min(1, seconds / .84)) ** 2 if seconds < .84 else 0
    rotation_about(pb['CC_Base_Spine01'], Matrix.Rotation(.030 * reach, 4, 'X'))
    rotation_about(pb['CC_Base_Spine02'], Matrix.Rotation(.0025 * breath + .055 * reach, 4, 'X') @ Matrix.Rotation(.045 * reach, 4, 'Y'))
    look = math.sin(math.pi * min(1, seconds / .7)) ** 2 if seconds < .7 else 0
    rotation_about(pb['CC_Base_Head'], Matrix.Rotation(.006 * breath + .09 * look, 4, 'X'))
    for side, sign in (('L', 1), ('R', -1)):
        upper, fore, hand = [pb[f'CC_Base_{side}_{n}'] for n in ('Upperarm', 'Forearm', 'Hand')]
        shoulder, elbow, wrist = upper.head.copy(), fore.head.copy(), hand.head.copy()
        if side == 'R':
            x, y, z, curl = catmull(PLAY_B_KEYS, min(seconds, PLAY_B_SECONDS))
            target = Vector((x, y + .45 * breath, z))
        else:
            curl = 0
            target = Vector((15.8, 135.8 + .45 * breath, 31.5))
        l1, l2 = (elbow - shoulder).length, (wrist - elbow).length
        axis = (target - shoulder).normalized()
        distance = min((target - shoulder).length, (l1 + l2) * .975)
        target = shoulder + axis * distance
        pole = Vector((sign, -.80, -.10))
        pole = (pole - axis * pole.dot(axis)).normalized()
        along = (l1 * l1 - l2 * l2 + distance * distance) / (2 * distance)
        desired_elbow = shoulder + axis * along + pole * math.sqrt(max(0, l1 * l1 - along * along))
        aim(upper, fore.head.copy(), desired_elbow)
        aim(fore, hand.head.copy(), target)
        # Wrist pitches fingers up on the lift and down into the tap.
        pitch = 0
        if side == 'R':
            pitch = .42 * math.sin(math.pi * smooth(.12, .36, seconds)) - .22 * math.sin(math.pi * smooth(.33, .56, seconds))
        forward = Vector((-sign * .15, pitch, 1)).normalized()
        palm_x = Vector((0, -sign, 0))
        across = palm_x.cross(forward).normalized()
        palm_x = forward.cross(across).normalized()
        m = Matrix((palm_x, forward, across)).transposed().to_4x4()
        m.translation = hand.head.copy()
        hand.matrix = m
        update()
        for finger in ('Index', 'Mid', 'Ring', 'Pinky', 'Thumb'):
            for segment in range(1, 4):
                bone = pb.get(f'CC_Base_{side}_{finger}{segment}')
                if not bone:
                    continue
                c = (.10, .16, .10)[segment - 1] * (.70 if finger == 'Thumb' else 1) + curl * (.8 if finger == 'Thumb' else 1)
                bone.rotation_mode = 'QUATERNION'
                bone.rotation_quaternion = bone.rotation_quaternion @ Quaternion((0, 0, 1), -sign * c)
        update()


# ---------------------------------------------------------------- checks and export
def arm_surface(arm):
    return source_arm_surface_indices()


def body_points(arm, groups_filter=None):
    deps = bpy.context.evaluated_depsgraph_get()
    pts = []
    for obj in [o for o in bpy.context.scene.objects if o.type == 'MESH' and o.parent == arm]:
        e = obj.evaluated_get(deps)
        mesh = e.to_mesh()
        transform = arm.matrix_world.inverted() @ obj.matrix_world
        step = 3
        pts.extend(transform @ mesh.vertices[i].co for i in range(0, len(mesh.vertices), step))
        e.to_mesh_clear()
    return pts


def export(arm, name):
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=str(OUT / f'{name}.fbx'), use_selection=True, object_types={'ARMATURE'},
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', axis_forward='-Y', axis_up='Z',
        add_leaf_bones=False, use_armature_deform_only=True, bake_anim=True, bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0, bake_anim_step=1)


def setup_render(arm, chair, kind):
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
            o.location = (0, -(32 + 53.76) / 100, .53)
            o.scale = (o.scale.x * 1.248, o.scale.y * .96, o.scale.z)
    cam_data = bpy.data.cameras.new('SitCam')
    cam = bpy.data.objects.new('SitCam', cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    floor = bpy.data.meshes.new('Floor')
    floor.from_pydata([(-3, -3, .53), (3, -3, .53), (3, 3, .53), (-3, 3, .53)], [], [(0, 1, 2, 3)])
    scene.collection.objects.link(bpy.data.objects.new('Floor', floor))
    return cam


def render(cam, path, loc, at, lens=35):
    cam.location = loc
    cam.rotation_euler = (Vector(at) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = lens
    bpy.context.scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


report = {'source_reference': 'ArtSource/DominoPlayer/DominoPlayer.fbx (SK_SuitedPlayer take, beats only)',
          'pullback_cm': PULLBACK_CM, 'sit_seconds': SIT_SECONDS, 'play_b_seconds': PLAY_B_SECONDS, 'clips': []}
SHOTS.mkdir(parents=True, exist_ok=True)
for kind in ('Young', 'Mature', 'Elder'):
    bpy.ops.wm.open_mainfile(filepath=str(WORK / f'SK_V2_Seated_{kind}.blend'))
    arm = next(o for o in bpy.context.scene.objects if o.type == 'ARMATURE')
    arm.animation_data_clear()
    baseline = snapshot(arm)
    rest = rest_metrics(arm)
    author_pose(arm, baseline, 'Idle_' + kind, kind, 0, {'Young': 6.7, 'Mature': 7.3, 'Elder': 8.1}[kind])
    idle0 = snapshot(arm)
    rest['idle_hand'] = {sd: (arm.pose.bones[f'CC_Base_{sd}_Hand'].head.copy(), arm.pose.bones[f'CC_Base_{sd}_Hand'].matrix.to_quaternion()) for sd in 'LR'}
    apply(arm, baseline)
    chair, grip = chair_grip_local()
    chair.hide_render = not RENDERS
    chair.color = (.35, .22, .14, 1)
    scene = bpy.context.scene
    cam = setup_render(arm, chair, kind) if RENDERS else None
    # FBX imports above adopt the file's frame rate; author and export at 30 fps.
    scene.render.fps, scene.render.fps_base = FPS, 1.0
    last = round(SIT_SECONDS * FPS)
    scene.frame_start, scene.frame_end = 0, last
    arm.animation_data_create()
    arm.animation_data.action = bpy.data.actions.new('A_V2_SitDown_' + kind)
    rim_min, rim_at = 999, None
    floor_min, floor_at = 999, None
    for frame in range(last + 1):
        t = frame / FPS
        scene.frame_set(frame)
        author_sit(arm, baseline, idle0, kind, t, grip, rest)
        key_all(arm, frame)
        if frame % 2 == 0:
            for p in body_points(arm):
                if p.z > 32 and abs(p.x) < 69.9 and p.y > 110 and p.y - 53 < rim_min:
                    rim_min, rim_at = p.y - 53, (frame, tuple(round(v, 1) for v in p))
            foot_y = min(arm.pose.bones[f'CC_Base_{s}_Foot'].head.y for s in 'LR') - rest['ankle_y']
            if foot_y < floor_min:
                floor_min, floor_at = foot_y, frame
        if RENDERS and frame in (0, 15, 27, 36, 45, 54, 63, 75, 96):
            chair.location = (0, (24 + chair_pullback(t)) / 100, .53)
            render(cam, SHOTS / f'{kind}_sit_side_{frame:03d}.png', (2.6, -.45, 1.45), (0, -.15, 1.05))
            render(cam, SHOTS / f'{kind}_sit_view_{frame:03d}.png', (1.9, 1.5, 1.75), (0, -.1, .95), 30)
    end_error = max((arm.pose.bones[n].matrix_basis.to_translation() - idle0[n].to_translation()).length for n in idle0)
    export(arm, f'A_V2_SitDown_{kind}')
    report['clips'].append({'clip': f'A_V2_SitDown_{kind}', 'frames': last + 1, 'grip': grip,
                            'min_body_height_beyond_table_edge_cm': rim_min, 'at': rim_at, 'final_frame_idle0_error': end_error,
                            'lowest_ankle_vs_rest_cm': floor_min, 'lowest_ankle_frame': floor_at})
    print('SIT_PASS ' + json.dumps(report['clips'][-1]))
    if kind == 'Mature':
        arm.animation_data_clear()
        apply(arm, baseline)
        last = round(PLAY_B_SECONDS * FPS)
        scene.frame_start, scene.frame_end = 0, last
        arm.animation_data_create()
        arm.animation_data.action = bpy.data.actions.new('A_V2_PlayDomino_B')
        surfaces = source_arm_surface_indices()
        surface_min = 999
        release = None
        for frame in range(last + 1):
            scene.frame_set(frame)
            author_play_b(arm, baseline, frame / FPS)
            deps = bpy.context.evaluated_depsgraph_get()
            for name, indices in surfaces.items():
                obj = bpy.data.objects[name]
                e = obj.evaluated_get(deps)
                mesh = e.to_mesh()
                transform = arm.matrix_world.inverted() @ obj.matrix_world
                for index in indices:
                    point = transform @ mesh.vertices[index].co
                    if point.z > 32 and abs(point.x) < 53.76:
                        surface_min = min(surface_min, point.y - 53)
                e.to_mesh_clear()
            if frame == round(.42 * FPS):
                release = list(arm.pose.bones['CC_Base_R_Hand'].head)
            key_all(arm, frame)
            if RENDERS and frame in (0, 4, 9, 13, 15, 21, 30):
                chair.location = (0, .24, .53)
                render(cam, SHOTS / f'PlayB_side_{frame:03d}.png', (2.2, -.55, 1.55), (0, -.3, 1.25))
                render(cam, SHOTS / f'PlayB_view_{frame:03d}.png', (0, -1.75, 1.78), (0, -.25, 1.3), 28)
        if surface_min < 76.15:
            raise RuntimeError(f'PlayDomino_B rim clearance {surface_min}')
        # Reference: A_V2_PlayDomino's right hand at its .42 s release.
        arm.animation_data_clear()
        author_pose(arm, baseline, 'PlayDomino', 'Mature', .42, .9)
        release_a = list(arm.pose.bones['CC_Base_R_Hand'].head)
        if RENDERS:
            render(cam, SHOTS / 'PlayA_side_013.png', (2.2, -.55, 1.55), (0, -.3, 1.25))
            render(cam, SHOTS / 'PlayA_view_013.png', (0, -1.75, 1.78), (0, -.25, 1.3), 28)
        apply(arm, baseline)
        arm.animation_data_create()
        arm.animation_data.action = bpy.data.actions['A_V2_PlayDomino_B']
        export(arm, 'A_V2_PlayDomino_B')
        gap = (Vector(release) - Vector(release_a)).length
        report['clips'].append({'clip': 'A_V2_PlayDomino_B', 'frames': last + 1, 'min_arm_surface_cm': surface_min,
                                'release_hand_b': release, 'release_hand_a': release_a, 'release_gap_cm': gap})
        print('PLAYB_PASS ' + json.dumps(report['clips'][-1]))
(OUT / 'sit_place_manifest.json').write_text(json.dumps(report, indent=2, default=str))
print('SIT_PLACE_DONE')
