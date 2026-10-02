"""Import only an animation onto the existing V2 skeleton; never reimport mesh."""
import unreal
from pathlib import Path
project = Path(unreal.Paths.project_dir())
options = unreal.FbxImportUI()
options.automated_import_should_detect_type = False
options.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
options.import_mesh = False
options.import_animations = True
options.import_materials = False
options.import_textures = False
options.skeleton = unreal.load_asset('/Game/Art/V2/Characters/MainOpponents/Skeletons/SKEL_V2_CartoonGameMan')
options.anim_sequence_import_data.set_editor_property('animation_length', unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
task = unreal.AssetImportTask()
task.filename = str(project/'ArtSource/Blender/Exports/Characters/Stage6/A_V2_PlayDomino.fbx')
task.destination_path = '/Game/Art/V2/Characters/MainOpponents/Animations'
task.destination_name = 'A_V2_PlayDomino'
task.automated = True
task.save = True
task.replace_existing = False
task.options = options
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
animation = unreal.load_asset(task.destination_path + '/A_V2_PlayDomino')
if not animation:
    raise RuntimeError('Animation import failed: ' + str(task.imported_object_paths))
unreal.log('V2_PLAY_ANIMATION_IMPORTED ' + str(task.imported_object_paths))
