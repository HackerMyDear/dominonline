"""Import only the five table-clearance clips onto the existing skeleton."""
import unreal, json
from pathlib import Path
root=Path(unreal.Paths.project_dir())
char='/Game/Art/V2/Characters/MainOpponents'
skeleton=unreal.load_asset(char+'/Skeletons/SKEL_V2_CartoonGameMan')
tools=unreal.AssetToolsHelpers.get_asset_tools()
report=[]
for clip in ('Idle_Young','Idle_Mature','Idle_Elder','PlayDomino','Shuffle'):
    name='A_V2_'+clip
    options=unreal.FbxImportUI()
    options.automated_import_should_detect_type=False
    options.mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION
    options.import_mesh=False
    options.import_animations=True
    options.import_materials=False
    options.import_textures=False
    options.skeleton=skeleton
    options.anim_sequence_import_data.set_editor_property('animation_length',unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    task=unreal.AssetImportTask()
    task.filename=str(root/f'ArtSource/Blender/Exports/Characters/TechnicalIntegration/{name}.fbx')
    task.destination_path=char+'/Animations'
    task.destination_name=name
    task.automated=True
    task.save=True
    task.replace_existing=True
    task.options=options
    tools.import_asset_tasks([task])
    anim=unreal.load_asset(char+'/Animations/'+name)
    assert anim and anim.get_editor_property('skeleton')==skeleton
    unreal.EditorAssetLibrary.save_loaded_asset(anim)
    report.append(anim.get_path_name())
(root/'Saved/Validation/TechnicalIntegration/imported_animations.json').write_text(json.dumps(report,indent=2))
