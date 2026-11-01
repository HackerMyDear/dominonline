"""Small bone-space breathing/head layer on the current seated idle clips.

Only spine/head rotations change. Derive every run from an immutable SOURCE
pose snapshot, preserving existing poses, hands, feet, clip timing and rig.
"""
import copy
import importlib.util
import json
import math
import shutil
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
OUT = ROOT / 'Saved/Visual3D_Sprint'
OUT.mkdir(parents=True, exist_ok=True)
spec = importlib.util.spec_from_file_location('visual3d_idle_helpers',
    ROOT / 'ArtSource/Blender/Scripts/apply_natural_face_idle.py')
helper = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)
snapshot = OUT / 'idle-source-baseline.json'
baseline = json.loads(snapshot.read_text(encoding='utf-8')) if snapshot.exists() else {}
report = []


def axis_quat(axis, radians):
    v = math.sin(radians * .5)
    return [axis[0]*v, axis[1]*v, axis[2]*v, math.cos(radians * .5)]


for index, identity in enumerate(('Young', 'Mature', 'Elder')):
    path = '/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_Idle_' + identity
    anim = unreal.load_asset(path)
    assert anim, path
    model, controller = helper.model_controller(anim)
    current = helper.tracks(anim, model)
    metadata = helper.property_guard(anim, model)
    if identity not in baseline:
        baseline[identity] = dict(metadata=metadata, tracks=current)
        snapshot.write_text(json.dumps(baseline), encoding='utf-8')
        file = ROOT / 'Content' / (path.removeprefix('/Game/') + '.uasset')
        backup = OUT / 'ArtBaseline' / file.relative_to(ROOT / 'Content')
        if not backup.exists():
            backup.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(file, backup)
    source = baseline[identity]
    assert source['metadata'] == metadata, 'Idle metadata changed since snapshot'
    changed = copy.deepcopy(source['tracks'])
    bones = {str(n).lower(): str(n) for n in changed}
    count = metadata['keys']
    for bone, amplitude, axis in [('CC_Base_Spine02', .25, (1,0,0)),
                                  ('CC_Base_Head', .65, (0,1,0))]:
        name = bones[bone.lower()]
        for frame in range(count):
            u = frame / max(1, count-1)
            # Both ends have the same offset; playback stays seamlessly looped.
            wave = math.sin(u * math.tau + index*.7)
            changed[name]['rot'][frame] = helper.mul(changed[name]['rot'][frame],
                axis_quat(axis, math.radians(amplitude*wave)))
    controller.open_bracket('Visual3D restrained bone breathing and head presence', False)
    try:
        for bone in ('CC_Base_Spine02', 'CC_Base_Head'):
            name = bones[bone.lower()]
            helper.set_track(controller, name, changed[name])
    finally:
        controller.close_bracket(False)
    after = helper.tracks(anim, model)
    assert helper.property_guard(anim, model) == metadata
    unchanged = [n for n in current if n not in (bones['cc_base_spine02'], bones['cc_base_head'])]
    for name in unchanged:
        # Controller regeneration may introduce only float precision noise.
        for channel in ('pos', 'rot', 'scale'):
            assert helper.max_key_error(current[name][channel], after[name][channel]) < .0001, (identity, name, channel)
    assert unreal.EditorAssetLibrary.save_loaded_asset(anim, only_if_is_dirty=False)
    report.append(dict(identity=identity, metadata=metadata,
        spineAdditionalDegrees=.25, headAdditionalDegrees=.65,
        otherLocalTracksPreserved=True, rootAndPelvisTracksPreserved=True))

(OUT / 'idle-presence.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('VISUAL3D_IDLE_SAVED ' + json.dumps(report))
