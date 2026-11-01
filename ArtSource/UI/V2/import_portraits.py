"""Import original portraits rendered from the three runtime V2 opponents."""
import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir());paths=[]
for seat in (1,2,3):
    name=f'T_V2_Seat{seat}'
    task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/UI/V2/Portraits'/(name+'.png'))
    task.destination_path='/Game/UI/V2/Portraits';task.destination_name=name
    task.automated=True;task.save=True;task.replace_existing=True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture=unreal.load_asset(task.destination_path+'/'+name)
    texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property('max_texture_size',256)
    texture.set_editor_property('srgb',True)
    unreal.EditorAssetLibrary.save_loaded_asset(texture);paths.append(texture.get_path_name())
(root/'Saved/Validation/VisualGapClosure/portrait_assets.json').write_text(json.dumps({'assets':paths,'original_capture_source':'ArtSource/UI/V2/Portraits','size':[256,256]},indent=2))
