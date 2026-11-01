import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir());tools=unreal.AssetToolsHelpers.get_asset_tools();assets=[]
for name in ('SW_V2_ShuffleScrape','SW_V2_ShuffleSettle'):
    task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/Audio/ReferencePolish'/(name+'.wav'));task.destination_path='/Game/Audio/V2'
    task.destination_name=name;task.automated=True;task.replace_existing=True;task.save=True;tools.import_asset_tasks([task])
    sound=unreal.load_asset('/Game/Audio/V2/'+name);sound.set_editor_property('sound_class_object',unreal.load_asset('/Game/Audio/V2/SC_V2_Effects'))
    sound.set_editor_property('looping',False);sound.set_editor_property('loading_behavior',unreal.SoundWaveLoadingBehavior.FORCE_INLINE)
    unreal.EditorAssetLibrary.save_loaded_asset(sound);assets.append(sound.get_path_name())
(root/'Saved/Validation/FinalReferencePolish/shuffle_audio_assets.json').write_text(json.dumps({'assets':assets},indent=2))
unreal.log('SHUFFLE_AUDIO_IMPORT_PASS')
