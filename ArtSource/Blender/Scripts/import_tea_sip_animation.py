"""Import the per-identity tea-sip clips onto the V2 skeleton and retarget the Mature one to the selfie avatar.

Run: UnrealEditor-Cmd Dominonline.uproject -run=pythonscript -script=<this file>
"""
import unreal
from pathlib import Path

project = Path(unreal.Paths.project_dir())
source = project / 'ArtSource/Blender/Exports/Characters/FinalMax'
destination = '/Game/Art/V2/Characters/MainOpponents/Animations'
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(['/Game/Art/V2/Characters'], True)
skeleton = unreal.load_asset('/Game/Art/V2/Characters/MainOpponents/Skeletons/SKEL_V2_CartoonGameMan')
if not skeleton:
    raise RuntimeError('V2 skeleton missing')
names = ['A_V2_TeaSip_Young', 'A_V2_TeaSip_Mature', 'A_V2_TeaSip_Elder']
tasks = []
for name in names:
    options = unreal.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    options.import_mesh = False
    options.import_animations = True
    options.import_materials = False
    options.import_textures = False
    options.skeleton = skeleton
    options.anim_sequence_import_data.set_editor_property('animation_length', unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    options.anim_sequence_import_data.set_editor_property('remove_redundant_keys', True)
    task = unreal.AssetImportTask()
    task.filename = str(source / f'{name}.fbx')
    task.destination_path = destination
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    task.options = options
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for name in names:
    animation = unreal.load_asset(f'{destination}/{name}')
    if not animation:
        raise RuntimeError('Animation import failed: ' + name)
    unreal.log('TEA_SIP_IMPORTED %s length=%.3f skeleton=%s' % (name, animation.get_play_length(), animation.get_editor_property('skeleton').get_name()))


# The shipped idles were refined inside Unreal after export (apply_natural_face_idle.py moves the head and
# eyes, and the finger curl differs from the Blender idle), so frame 0 of the Blender idle is not frame 0 of
# A_V2_Idle_*. Right-multiply every differing local rotation by inverse(tea0) * idle0: the first and last
# frames then equal the shipped idle exactly and the gesture in between keeps its shape.
def xyzw(q):
    return [q.x, q.y, q.z, q.w]


def mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz]


def inverse(q):
    return [-q[0], -q[1], -q[2], q[3]]


def angle(a, b):
    d = abs(sum(x * y for x, y in zip(a, b)))
    return 2 * __import__('math').acos(min(1.0, d))


def source_tracks(anim):
    model = anim.get_editor_property('data_model_interface')
    names = [str(n) for n in model.get_bone_track_names()]
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property('evaluation_type', unreal.AnimDataEvalType.SOURCE)
    options.set_editor_property('should_retarget', False)
    api = unreal.AnimPoseExtensions
    frames = model.get_number_of_keys()
    out = {n: dict(pos=[], rot=[], scale=[]) for n in names}
    for frame in range(frames):
        pose = api.get_anim_pose_at_frame(anim, frame, options)
        for n in names:
            local = api.get_bone_pose(pose, n, unreal.AnimPoseSpaces.LOCAL)
            out[n]['pos'].append(local.translation)
            out[n]['rot'].append(xyzw(local.rotation))
            out[n]['scale'].append(local.scale3d)
    return model, out


for kind in ('Young', 'Mature', 'Elder'):
    tea = unreal.load_asset(f'{destination}/A_V2_TeaSip_{kind}')
    idle = unreal.load_asset(f'{destination}/A_V2_Idle_{kind}')
    model, data = source_tracks(tea)
    _, idle_data = source_tracks(idle)
    controller = tea.get_editor_property('controller')
    controller.open_bracket('Match tea sip ends to the shipped idle frame 0', False)
    changed = []
    for bone, channels in data.items():
        if bone not in idle_data:
            continue
        idle0 = idle_data[bone]['rot'][0]
        tea0 = channels['rot'][0]
        if angle(tea0, idle0) < 1e-4:
            continue
        delta = mul(inverse(tea0), idle0)
        rot = [mul(q, delta) for q in channels['rot']]
        ok = controller.set_bone_track_keys(bone, channels['pos'], [unreal.Quat(*q) for q in rot], channels['scale'], False)
        if not ok:
            raise RuntimeError('Cannot set track ' + bone)
        changed.append(bone)
    controller.close_bracket(False)
    unreal.EditorAssetLibrary.save_loaded_asset(tea, False)
    _, check = source_tracks(tea)
    worst = max(max(angle(check[b]['rot'][0], idle_data[b]['rot'][0]), angle(check[b]['rot'][-1], idle_data[b]['rot'][0]))
                for b in check if b in idle_data)
    unreal.log('TEA_SIP_MATCHED %s bones=%d worst_end_vs_idle0_rad=%.6f' % (kind, len(changed), worst))
    if worst > 1e-3:
        raise RuntimeError(kind + ': tea sip ends still differ from the idle')

# The avatar sits in the Across seat and idles on a retarget of A_V2_Idle_Mature, so it gets the Mature clip
# through the same retargeter that made A_Avatar_V2_Idle_Mature (ArtSource/Characters/Avatar/retarget_avatar_anims.py).
avatar = '/Game/Art/V2/Characters/Avatar'
retargeter = unreal.load_asset(avatar + '/Retarget/RTG_V2_To_Avatar')
source_mesh = unreal.load_asset('/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Mature')
target_mesh = unreal.load_asset(avatar + '/SK_Avatar')
if retargeter and source_mesh and target_mesh:
    inputs = unreal.IKRetargetBatchOperationInputs()
    inputs.assets_to_retarget = [unreal.EditorAssetLibrary.find_asset_data(destination + '/A_V2_TeaSip_Mature')]
    inputs.source_mesh = source_mesh
    inputs.target_mesh = target_mesh
    inputs.ik_retarget_asset = retargeter
    inputs.search = 'A_V2_TeaSip_Mature'
    inputs.replace = 'A_Avatar_V2_TeaSip'
    inputs.target_path = avatar + '/Animations'
    inputs.include_referenced_assets = False
    inputs.overwrite_existing_files = True
    unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
    clip = unreal.load_asset(avatar + '/Animations/A_Avatar_V2_TeaSip')
    if not clip:
        raise RuntimeError('Avatar tea-sip retarget failed')
    unreal.EditorAssetLibrary.save_loaded_asset(clip, False)
    unreal.log('TEA_SIP_AVATAR length=%.3f skeleton=%s' % (clip.get_play_length(), clip.get_editor_property('skeleton').get_name()))
else:
    unreal.log_warning('TEA_SIP_AVATAR skipped: retarget assets missing')
