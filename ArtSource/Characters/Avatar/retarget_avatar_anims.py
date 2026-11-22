import unreal

ROOT = '/Game/Art/V2/Characters'
AVATAR = ROOT + '/Avatar'
OUT = AVATAR + '/Animations'
RIGS = AVATAR + '/Retarget'
SOURCE = ROOT + '/MainOpponents'
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([ROOT], True)
assets = unreal.EditorAssetLibrary
factory = unreal.AssetToolsHelpers.get_asset_tools()

def require(path):
    result = assets.load_asset(path)
    if not result:
        raise RuntimeError('Missing asset: ' + path)
    return result

def make(name, cls, asset_factory):
    path = RIGS + '/' + name
    existing = assets.load_asset(path) if assets.does_asset_exist(path) else None
    return existing or factory.create_asset(name, RIGS, cls, asset_factory)

source = require(SOURCE + '/Meshes/SK_V2_Seated_Mature')
target = require(AVATAR + '/SK_Avatar')
rigs = []
for name, mesh in [('IK_V2_Opponent', source), ('IK_Avatar', target)]:
    rig = make(name, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    ctrl = unreal.IKRigController.get_controller(rig)
    if not ctrl.set_skeletal_mesh(mesh):
        raise RuntimeError('Could not set mesh on ' + name)
    for chain in list(ctrl.get_retarget_chains()):
        ctrl.remove_retarget_chain(chain.chain_name)
    if not ctrl.apply_auto_generated_retarget_definition():
        raise RuntimeError('Could not characterize ' + name)
    if not ctrl.set_retarget_root('CC_Base_Hip'):
        raise RuntimeError('Could not set pelvis on ' + name)
    unreal.log('Avatar retarget: %s has %d chains' % (name, len(ctrl.get_retarget_chains())))
    assets.save_loaded_asset(rig, False)
    rigs.append(rig)

retargeter = make('RTG_V2_To_Avatar', unreal.IKRetargeter, unreal.IKRetargetFactory())
ctrl = unreal.IKRetargeterController.get_controller(retargeter)
ctrl.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, rigs[0])
ctrl.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, rigs[1])
ctrl.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, source)
ctrl.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, target)
if ctrl.get_num_retarget_ops() == 0:
    ctrl.add_default_ops()
ctrl.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
ctrl.reset_retarget_pose(ctrl.get_current_retarget_pose_name(unreal.RetargetSourceOrTarget.TARGET), [], unreal.RetargetSourceOrTarget.TARGET)
ctrl.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
# Correct the avatar's head bind orientation without altering arm chains.
ctrl.set_rotation_offset_for_retarget_pose_bone('CC_Base_Head', unreal.Rotator(18.0, 0.0, -6.0).quaternion(), unreal.RetargetSourceOrTarget.TARGET)
assets.save_loaded_asset(retargeter, False)

names = ['Idle_Mature', 'PlayDomino', 'Shuffle']
inputs = unreal.IKRetargetBatchOperationInputs()
inputs.assets_to_retarget = [unreal.EditorAssetLibrary.find_asset_data(SOURCE + '/Animations/A_V2_' + n) for n in names]
inputs.source_mesh = source
inputs.target_mesh = target
inputs.ik_retarget_asset = retargeter
inputs.search = 'A_V2_'
inputs.replace = 'A_Avatar_V2_'
inputs.target_path = OUT
inputs.include_referenced_assets = False
inputs.overwrite_existing_files = True
results = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
if len(results) != len(names):
    raise RuntimeError('Expected 3 retargeted clips, got %d' % len(results))
for name in names:
    path = OUT + '/A_Avatar_V2_' + name
    clip = require(path)
    skeleton = clip.get_editor_property('skeleton')
    if skeleton.get_path_name() != require(AVATAR + '/SK_Avatar_Skeleton').get_path_name():
        raise RuntimeError('Wrong skeleton for ' + path)
    assets.save_loaded_asset(clip, False)
    unreal.log('AVATAR_VERIFY path=%s skeleton=%s length=%.3f frames=%d' % (path, skeleton.get_path_name(), clip.get_play_length(), unreal.AnimationLibrary.get_num_frames(clip)))



