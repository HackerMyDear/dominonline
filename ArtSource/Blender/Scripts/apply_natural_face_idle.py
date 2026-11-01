"""Add restrained head/gaze presence to the three current identity idle clips.

Run only in a fully initialized Unreal Editor Python session. No Blender, mesh,
skeleton, gameplay, material or PlayDomino/Shuffle mutation is performed here.
Only rotations on CC_Base_Head / L_Eye / R_Eye are changed. Every other track,
translation, scale, frame rate, clip length and existing seat phase is preserved.
The first invocation writes immutable original tracks into the task temp folder;
subsequent invocations derive from that original, never accumulating offsets.
"""
from pathlib import Path
import hashlib
import json
import math
import os
import tempfile
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
EVIDENCE = ROOT / 'Saved/Validation/NaturalFacePresence'
TASK_TEMP = Path(os.environ.get('DOMINONLINE_FACE_PRESENCE_TEMP',
                    str(Path(tempfile.gettempdir()) / 'Dominonline_NaturalFacePresence_20261006')))
BASELINE = TASK_TEMP / 'idle_original_tracks.json'
CHAR = '/Game/Art/V2/Characters/MainOpponents'
HEAD = 'CC_Base_Head'
EYES = ('CC_Base_L_Eye', 'CC_Base_R_Eye')
CHANGED_BONES = (HEAD,) + EYES
SETTINGS = {
    'Young': dict(head_yaw=.8, head_down=.45, head_amp=.50,
                  eye_yaw=2.4, eye_down=1.2, eye_amp=.55, shift=.00),
    'Mature': dict(head_yaw=5.2, head_down=1.0, head_amp=.65,
                   eye_yaw=4.0, eye_down=1.8, eye_amp=.60, shift=.11),
    'Elder': dict(head_yaw=-1.1, head_down=.6, head_amp=.40,
                  eye_yaw=-2.4, eye_down=1.45, eye_amp=.45, shift=.23),
}


def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True,
                         separators=(',', ':')).encode()).hexdigest()


def xyz(v):
    return [float(v.x), float(v.y), float(v.z)]


def xyzw(v):
    return [float(v.x), float(v.y), float(v.z), float(v.w)]


def normal(q):
    length = math.sqrt(sum(v*v for v in q))
    assert length > .5 and math.isfinite(length), ('Invalid quaternion', q)
    return [v/length for v in q]


def inverse(q):
    x, y, z, w = normal(q)
    return [-x, -y, -z, w]


def mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return normal([aw*bx+ax*bw+ay*bz-az*by,
                   aw*by-ax*bz+ay*bw+az*bx,
                   aw*bz+ax*by-ay*bx+az*bw,
                   aw*bw-ax*bx-ay*by-az*bz])


def axis_angle(axis, degrees):
    half = math.radians(degrees)*.5
    return [v*math.sin(half) for v in axis] + [math.cos(half)]


def component_delta(yaw, down):
    # Runtime imported mesh faces +Y, with +Z up. +X pitch raises that face;
    # a small negative X rotation therefore directs the gaze toward the table.
    return mul(axis_angle((0, 0, 1), yaw), axis_angle((1, 0, 0), -down))


def delta_angle(a, b):
    dot = min(1., abs(sum(x*y for x, y in zip(normal(a), normal(b)))))
    return math.degrees(2*math.acos(dot))


def tracks(anim, model, include_parents=False):
    # UE5.8's AnimationSequencerDataModel legacy raw-track getters return
    # empty stubs. Evaluate SOURCE local poses to recover the authoritative
    # current bone keys without relying on those obsolete interfaces.
    canonical = {bone.lower(): bone for bone in CHANGED_BONES}
    names = [canonical.get(str(n).lower(), str(n)) for n in model.get_bone_track_names()]
    assert names and set(CHANGED_BONES).issubset(names)
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property('evaluation_type', unreal.AnimDataEvalType.SOURCE)
    options.set_editor_property('should_retarget', False)
    result = {bone: dict(pos=[], rot=[], scale=[]) for bone in names}
    parents = {bone: [] for bone in CHANGED_BONES}
    api = unreal.AnimPoseExtensions
    for frame in range(model.get_number_of_keys()):
        pose = api.get_anim_pose_at_frame(anim, frame, options)
        assert api.is_valid(pose), ('Cannot evaluate source idle pose', anim.get_name(), frame)
        for bone in names:
            local = api.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
            result[bone]['pos'].append(xyz(local.translation))
            result[bone]['rot'].append(xyzw(local.rotation))
            result[bone]['scale'].append(xyz(local.scale3d))
            if include_parents and bone in CHANGED_BONES:
                world = xyzw(api.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).rotation)
                parents[bone].append(mul(world, inverse(xyzw(local.rotation))))
    return (result, parents) if include_parents else result


def sampled_signature(data):
    # SOURCE evaluation of untouched controls can differ at machine epsilon
    # after the editor regenerates cached FK data. This tolerance represents
    # nanometres for positions and <0.00001 degrees for unit quaternions.
    return digest({bone: {channel: [[round(v, 8) for v in key] for key in keys]
                         for channel, keys in channels.items()}
                   for bone, channels in data.items()})


def max_key_error(a, b):
    assert len(a) == len(b)
    return max(abs(x-y) for aa, bb in zip(a, b) for x, y in zip(aa, bb))


def model_controller(anim):
    try:
        model = anim.get_editor_property('data_model_interface')
    except Exception:
        model = anim.get_editor_property('data_model')
    assert model, 'Animation source data model unavailable: '+anim.get_name()
    controller = anim.get_editor_property('controller')
    if not controller:
        controller = unreal.AnimDataController(outer=anim)
        controller.set_model(model)
    return model, controller


def expand(values, count):
    assert len(values) in (1, count), ('Unexpected animation key count', len(values), count)
    return [list(values[0 if len(values) == 1 else i]) for i in range(count)]


def set_track(controller, bone, data):
    count = max(len(data[c]) for c in ('pos', 'rot', 'scale'))
    p, q, s = [expand(data[c], count) for c in ('pos', 'rot', 'scale')]
    ok = controller.set_bone_track_keys(bone, [unreal.Vector(*v) for v in p],
                                       [unreal.Quat(*v) for v in q],
                                       [unreal.Vector(*v) for v in s], False)
    assert ok, 'Cannot set existing bone track: '+bone


def smoother(t):
    return t*t*t*(t*(t*6-15)+10)


def envelope(u, shift=0.):
    # Unequal hold/transition lengths produce a small settling motion rather
    # than a constant sine scan. The wrap segment has zero endpoint velocity.
    knots = ((0., 0.), (.16, .12), (.29, .85), (.43, .58),
             (.52, -.10), (.73, -.75), (.91, -.10), (1., 0.))
    u = (u + shift) % 1.
    for (t0, v0), (t1, v1) in zip(knots, knots[1:]):
        if t0 <= u <= t1:
            return v0+(v1-v0)*smoother((u-t0)/(t1-t0))
    return 0.


def property_guard(anim, model):
    rate = model.get_frame_rate()
    return dict(skeleton=anim.get_editor_property('skeleton').get_path_name(),
                duration=anim.get_play_length(), frames=model.get_number_of_frames(),
                keys=model.get_number_of_keys(),
                rate=[int(rate.numerator), int(rate.denominator)])


def protected_hashes():
    paths = [CHAR+'/Animations/A_V2_'+name for name in ('PlayDomino', 'Shuffle')]
    paths += [CHAR+'/Skeletons/SKEL_V2_CartoonGameMan']
    paths += [CHAR+'/Meshes/SK_V2_Seated_'+kind for kind in SETTINGS]
    return {p: hashlib.sha256((ROOT/'Content'/
                    Path(p.removeprefix('/Game/')+'.uasset')).read_bytes()).hexdigest()
            for p in paths}


def run():
    assert '-game' not in unreal.SystemLibrary.get_command_line().lower(), 'Editor-only asset edit'
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    TASK_TEMP.mkdir(parents=True, exist_ok=True)
    guard = protected_hashes()
    assets = {}
    for kind in SETTINGS:
        anim = unreal.load_asset(CHAR+'/Animations/A_V2_Idle_'+kind)
        assert anim, 'Current identity idle asset missing: '+kind
        model, controller = model_controller(anim)
        current, parents = tracks(anim, model, include_parents=True)
        assert set(CHANGED_BONES).issubset(current), (kind, 'Existing eye/head tracks required')
        assets[kind] = (anim, model, controller, current, parents)
    if BASELINE.exists():
        baseline = json.loads(BASELINE.read_text(encoding='utf-8'))
        assert baseline['project'] == str(ROOT), 'Original idle baseline belongs to another project'
    else:
        baseline = dict(project=str(ROOT), assets={})
        for kind, (anim, model, controller, current, parents) in assets.items():
            metadata = property_guard(anim, model)
            baseline['assets'][kind] = dict(metadata=metadata,
                changed_tracks={bone: current[bone] for bone in CHANGED_BONES},
                unaffected_hash=sampled_signature({b: d for b, d in current.items() if b not in CHANGED_BONES}),
                parent_rotations=parents)
        BASELINE.write_text(json.dumps(baseline, indent=2), encoding='utf-8')
    report = dict(strategy='existing identity idle head/eye rotations only',
                  original_tracks=str(BASELINE), rollback='restore changed_tracks from original_tracks',
                  mesh_component_axes=dict(face='+Y', up='+Z', downward_pitch='-X'),
                  new_bones=0, skeleton_changed=False, meshes_changed=False,
                  play_domino_shuffle_changed=False, variants=[])
    try:
        for kind, (anim, model, controller, current, parents) in assets.items():
            base = baseline['assets'][kind]
            assert property_guard(anim, model) == base['metadata'], (kind, 'Idle metadata changed externally')
            assert sampled_signature({b: d for b, d in current.items() if b not in CHANGED_BONES}) == base['unaffected_hash'], (kind, 'Other source tracks changed externally')
            settings = SETTINGS[kind]
            count = base['metadata']['keys']
            originals = {b: {c: expand(d[c], count) for c in ('pos', 'rot', 'scale')}
                         for b, d in base['changed_tracks'].items()}
            new_tracks = {b: dict(pos=d['pos'], scale=d['scale'], rot=[])
                          for b, d in originals.items()}
            ranges = {key: [] for key in ('head_yaw', 'head_down', 'eye_yaw', 'eye_down')}
            for frame in range(count):
                u = frame/max(1, count-1)
                motion = envelope(u, settings['shift'])
                gaze = envelope(u, settings['shift']+.19)
                hy = settings['head_yaw']+settings['head_amp']*motion
                hd = settings['head_down']+.20*motion
                ey = settings['eye_yaw']+settings['eye_amp']*gaze
                ed = settings['eye_down']+.18*gaze
                for key, value in zip(ranges, (hy, hd, ey, ed)):
                    ranges[key].append(value)
                head_delta = component_delta(hy, hd)
                head_parent = base['parent_rotations'][HEAD][frame]
                head_local = mul(mul(mul(inverse(head_parent), head_delta), head_parent),
                                 originals[HEAD]['rot'][frame])
                new_tracks[HEAD]['rot'].append(head_local)
                for bone in EYES:
                    # The current eye-parent component pose includes the new
                    # head motion. Conjugating by it applies the same outward
                    # direction to both eyes despite their differing bone axes.
                    eye_parent = mul(head_delta, base['parent_rotations'][bone][frame])
                    eye_delta = component_delta(ey, ed)
                    eye_local = mul(mul(mul(inverse(eye_parent), eye_delta), eye_parent),
                                    originals[bone]['rot'][frame])
                    new_tracks[bone]['rot'].append(eye_local)
            for bone in CHANGED_BONES:
                # Enforce exact rotational loop closure, including original
                # floating-point endpoint noise; position/scale stay untouched.
                new_tracks[bone]['rot'][-1] = list(new_tracks[bone]['rot'][0])
            controller.open_bracket('Restrained natural head and gaze idle presence', False)
            try:
                for bone in CHANGED_BONES:
                    set_track(controller, bone, new_tracks[bone])
            finally:
                controller.close_bracket(False)
            readback = tracks(anim, model)
            assert property_guard(anim, model) == base['metadata']
            assert set(readback) == set(current), (kind, 'Bone track set changed')
            assert sampled_signature({b: d for b, d in readback.items() if b not in CHANGED_BONES}) == base['unaffected_hash'], (kind, 'Untouched SOURCE local pose changed')
            bone_audit = {}
            for bone in CHANGED_BONES:
                actual = readback[bone]
                channel_errors = {}
                for channel in ('pos', 'scale'):
                    error = max_key_error(expand(actual[channel], count), originals[bone][channel])
                    channel_errors[channel] = error
                    # AnimSequencerController converts double Vector/Quat input
                    # to FVector3f/FQuat4f before writing float curve channels.
                    # Preserve values within that native round-trip precision.
                    # FK hierarchy resampling also uses float transforms;
                    # 0.0001 cm is 0.001 mm, below visible skinning precision.
                    assert error < 1e-4, (kind, bone, channel, error)
                rotations = expand(actual['rot'], count)
                assert delta_angle(rotations[0], rotations[-1]) < .001
                max_error = max(delta_angle(a, b) for a, b in zip(rotations, new_tracks[bone]['rot']))
                assert max_error < .002, (kind, bone, 'Rotation readback mismatch', max_error)
                bone_audit[bone] = dict(keys=count, translation_scale_preserved=True,
                    max_translation_roundtrip_error_cm=channel_errors['pos'],
                    max_scale_roundtrip_error=channel_errors['scale'],
                    loop_endpoint_error_degrees=delta_angle(rotations[0], rotations[-1]),
                    max_rotation_readback_error_degrees=max_error,
                    max_added_rotation_degrees=max(delta_angle(a, b) for a, b in zip(rotations, originals[bone]['rot'])))
            assert unreal.EditorAssetLibrary.save_loaded_asset(anim, only_if_is_dirty=False)
            report['variants'].append(dict(identity=kind, asset=anim.get_path_name(),
                metadata=base['metadata'], existing_seat_phase_preserved=True,
                other_bone_tracks_exact=True, changed_bones=bone_audit,
                degrees={key: [min(values), max(values)] for key, values in ranges.items()}))
        assert protected_hashes() == guard, 'Protected mesh/skeleton/action animation package changed'
        report['status'] = 'PASS'
    except Exception:
        # Restore every identity source rotation from the immutable originals;
        # never leave a partially edited set of character idle assets.
        for kind, (anim, model, controller, current, parents) in assets.items():
            if kind not in baseline['assets']:
                continue
            controller.open_bracket('Restore original idle rotations after failed presence edit', False)
            try:
                for bone, data in baseline['assets'][kind]['changed_tracks'].items():
                    set_track(controller, bone, data)
            finally:
                controller.close_bracket(False)
            unreal.EditorAssetLibrary.save_loaded_asset(anim, only_if_is_dirty=False)
        raise
    (EVIDENCE/'idle_presence_asset_audit.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    unreal.log('NATURAL_FACE_IDLE_PRESENCE_PASS '+json.dumps(report))
    return report


if __name__ == '__main__':
    NATURAL_FACE_IDLE_REPORT = run()
