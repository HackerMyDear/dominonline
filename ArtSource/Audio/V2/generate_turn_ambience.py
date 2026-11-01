"""Turn signal and countdown tick, synthesized locally.

Builds on the primitives in generate_feedback.py, so the new clips share the
same seeded, standard-library-only provenance. The cafe ambience in the same
manifest comes from a real recording via prepare_cafe_ambience.py. A
synthesized room bed was tried first and sounded like surf. This script leaves
that entry untouched.
"""
from pathlib import Path
import json

from generate_feedback import impact, phrase, save

ROOT = Path(__file__).resolve().parent
SEED = 11012026


def main():
    sounds = [
        save('SW_V2_YourTurn', phrase(.34, [(0, 784, .55), (.11, 1175, .45)], SEED + 1), .30, 'Effects',
             'Soft rising two-note glass tone when the move passes to the local player.'),
        save('SW_V2_TimerTick', impact(.07, [(1500, .5, .010), (3400, .12, .005)], SEED + 2, soft=True), .20,
             'Effects', 'Quiet wooden tick for each of the last five seconds of the local turn.'),
    ]
    manifest_path = ROOT / 'turn_ambience_manifest.json'
    manifest = json.loads(manifest_path.read_text(encoding='utf-8')) if manifest_path.exists() else {}
    names = {sound['name'] for sound in sounds}
    manifest.update({'origin': 'Turn cues: original procedural synthesis authored for Dominonline. '
                               'Ambience: see its own origin block.',
                     'generator': 'generate_turn_ambience.py', 'random_seed': SEED})
    manifest['sounds'] = sounds + [sound for sound in manifest.get('sounds', []) if sound['name'] not in names]
    manifest_path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(json.dumps([{key: sound[key] for key in ('name', 'duration_seconds', 'peak_dbfs', 'rms_dbfs')}
                      for sound in sounds], indent=2))


if __name__ == '__main__':
    main()
