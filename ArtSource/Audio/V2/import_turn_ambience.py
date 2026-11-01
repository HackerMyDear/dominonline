"""Import the turn signal, countdown tick and cafe loop through UE Editor Python; run after the generator."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir())
source = root / 'ArtSource/Audio/V2'
manifest = json.loads((source / 'turn_ambience_manifest.json').read_text(encoding='utf-8'))
folder = '/Game/Audio/V2'
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {'sounds': []}

for row in manifest['sounds']:
    sound_class = unreal.load_asset(folder + '/SC_V2_' + row['category'])
    if not isinstance(sound_class, unreal.SoundClass):
        raise RuntimeError('Missing SoundClass for ' + row['category'] + '; run import_feedback.py first.')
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
    looping = bool(row.get('looping', False))
    sound.set_editor_property('looping', looping)
    sound.set_editor_property('volume', 1.0)
    # The thirty-second loop compresses harder and loads normally; short cues stay inline like the others.
    sound.set_editor_property('compression_quality', 45 if looping else 70)
    if not looping:
        sound.set_editor_property('loading_behavior', unreal.SoundWaveLoadingBehavior.FORCE_INLINE)
    sound.set_editor_property('sound_class_object', sound_class)
    unreal.EditorAssetLibrary.save_loaded_asset(sound)
    report['sounds'].append({'asset': sound.get_path_name(), 'category': row['category'],
                             'duration': sound.get_editor_property('duration'),
                             'looping': sound.get_editor_property('looping')})

out = root / 'Saved/Validation/TurnAmbience'
out.mkdir(parents=True, exist_ok=True)
(out / 'audio_assets.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
unreal.log('V2_TURN_AMBIENCE_IMPORT_PASS: ' + ', '.join(row['name'] for row in manifest['sounds']))
