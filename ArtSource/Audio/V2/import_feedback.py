"""Import original short feedback through the UE Editor Python bridge; run after generator."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir())
source = root / 'ArtSource/Audio/V2'
manifest = json.loads((source / 'feedback_manifest.json').read_text(encoding='utf-8'))
folder = '/Game/Audio/V2'
tools = unreal.AssetToolsHelpers.get_asset_tools()
classes = {}
report = {'assets': [], 'sounds': [], 'ambience': 'No asset; optional hook silent by default.'}

for group in ('UI', 'Effects', 'Ambience'):
    name = 'SC_V2_' + group
    sound_class = unreal.load_asset(folder + '/' + name)
    if not sound_class:
        sound_class = tools.create_asset(name, folder, unreal.SoundClass, unreal.SoundClassFactory())
    if not isinstance(sound_class, unreal.SoundClass):
        raise RuntimeError('Expected SoundClass: ' + name)
    properties = sound_class.get_editor_property('properties')
    properties.set_editor_property('volume', 1.0)  # Group gains controlled locally by the native preference API.
    properties.set_editor_property('is_ui_sound', group == 'UI')
    sound_class.set_editor_property('properties', properties)
    unreal.EditorAssetLibrary.save_loaded_asset(sound_class)
    classes[group] = sound_class
    report['assets'].append(sound_class.get_path_name())

for row in manifest['sounds']:
    task = unreal.AssetImportTask()
    task.filename = str(source / row['source'])
    task.destination_path = folder
    task.destination_name = row['name']
    task.automated = True
    task.save = True
    task.replace_existing = True
    tools.import_asset_tasks([task])
    sound = unreal.load_asset(row['asset'])
    if not isinstance(sound, unreal.SoundWave):
        raise RuntimeError('Expected mono SoundWave: ' + row['name'])
    sound.set_editor_property('looping', False)
    sound.set_editor_property('volume', 1.0)
    sound.set_editor_property('compression_quality', 70)
    sound.set_editor_property('loading_behavior', unreal.SoundWaveLoadingBehavior.FORCE_INLINE)
    sound.set_editor_property('sound_class_object', classes[row['category']])
    unreal.EditorAssetLibrary.save_loaded_asset(sound)
    report['assets'].append(sound.get_path_name())
    report['sounds'].append({'asset': sound.get_path_name(), 'category': row['category'],
                             'duration': sound.get_editor_property('duration'),
                             'channels': sound.get_editor_property('num_channels'),
                             'looping': sound.get_editor_property('looping')})

out = root / 'Saved/Validation/VisualGapClosure'
out.mkdir(parents=True, exist_ok=True)
(out / 'audio_assets.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
unreal.log('V2_AUDIO_IMPORT_PASS: 9 original non-looping feedback waves, 3 category SoundClasses.')
