"""Import the sit-down and tile-place variant clips onto the existing V2 skeleton (animation only)."""
import unreal
from pathlib import Path

project = Path(unreal.Paths.project_dir())
source = project / 'ArtSource/Blender/Exports/Characters/FinalMax'
destination = '/Game/Art/V2/Characters/MainOpponents/Animations'
skeleton = unreal.load_asset('/Game/Art/V2/Characters/MainOpponents/Skeletons/SKEL_V2_CartoonGameMan')
if not skeleton:
    raise RuntimeError('V2 skeleton missing')
tasks = []
for name in ('A_V2_SitDown_Young', 'A_V2_SitDown_Mature', 'A_V2_SitDown_Elder', 'A_V2_PlayDomino_B'):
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
for task in tasks:
    animation = unreal.load_asset(f'{destination}/{task.destination_name}')
    if not animation:
        raise RuntimeError('Animation import failed: ' + task.destination_name)
    unreal.log('SIT_PLACE_IMPORTED %s length=%.3f skeleton=%s' % (task.destination_name, animation.get_play_length(), animation.get_editor_property('skeleton').get_name()))
