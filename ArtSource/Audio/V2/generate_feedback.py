"""Original V2 feedback, synthesized locally with Python standard library only.

No recording, downloaded sample, speech, melody or third-party sound is used.
Short damped resonances and filtered noise evoke small ivory/wood contacts.
These are restrained designed feedback; they do not pretend to be a recorded cafe.
"""
from pathlib import Path
import hashlib
import json
import math
import random
import struct
import wave

ROOT = Path(__file__).resolve().parent
RATE = 24000
SEED = 5102026


def impact(duration, modes, seed, soft=False):
    """Damped inharmonic partials, felt-filtered transient, zero-click edge envelope."""
    rng = random.Random(seed)
    result = []
    low = 0.0
    for index in range(round(duration * RATE)):
        time = index / RATE
        white = rng.uniform(-1.0, 1.0)
        low += (0.075 if soft else 0.16) * (white - low)
        transient = low * math.exp(-time / (0.016 if soft else 0.009))
        partials = sum(gain * math.sin(2 * math.pi * frequency * time) * math.exp(-time / decay)
                       for frequency, gain, decay in modes)
        attack = min(1.0, time / 0.0012)
        tail = min(1.0, max(0.0, (duration - time) / 0.012))
        result.append((partials + transient * (0.7 if soft else 0.45)) * attack * tail)
    return result


def phrase(duration, notes, seed):
    result = [0.0] * round(duration * RATE)
    for number, (start, frequency, strength) in enumerate(notes):
        strike = impact(min(.18, duration - start),
                        [(frequency, strength, .045), (frequency * 2.41, strength * .18, .020)],
                        seed + number, soft=True)
        offset = round(start * RATE)
        for index, value in enumerate(strike):
            result[offset + index] += value
    return result


def save(name, samples, peak_target, category, description):
    mean = sum(samples) / len(samples)
    samples = [value - mean for value in samples]
    # Keep the file edges exactly silent after DC removal, preventing codec/restart clicks.
    for index in range(len(samples)):
        fade = min(1.0, index / 24, (len(samples) - 1 - index) / 96)
        samples[index] *= max(0.0, fade)
    peak = max(abs(value) for value in samples)
    samples = [value * peak_target / peak for value in samples]
    pcm = [round(value * 32767) for value in samples]
    file = ROOT / (name + '.wav')
    with wave.open(str(file), 'wb') as stream:
        stream.setnchannels(1)
        stream.setsampwidth(2)
        stream.setframerate(RATE)
        stream.writeframes(struct.pack('<' + 'h' * len(pcm), *pcm))
    peak = max(abs(value) for value in pcm) / 32767
    rms = math.sqrt(sum((value / 32767) ** 2 for value in pcm) / len(pcm))
    assert pcm[0] == pcm[-1] == 0
    assert max(abs(value) for value in pcm) < 32767
    return {'name': name, 'source': file.name, 'asset': '/Game/Audio/V2/' + name,
            'category': category, 'description': description, 'frames': len(pcm),
            'duration_seconds': len(pcm) / RATE, 'channels': 1, 'bits': 16,
            'sample_rate': RATE, 'peak_dbfs': round(20 * math.log10(peak), 2),
            'rms_dbfs': round(20 * math.log10(rms), 2), 'pcm_bytes': len(pcm) * 2,
            'file_bytes': file.stat().st_size, 'sha256': hashlib.sha256(file.read_bytes()).hexdigest()}


def main():
    sounds = []
    for number, variant in enumerate('ABC'):
        frequency = [465, 493, 442][number]
        samples = impact(.16, [(frequency, .66, .027), (frequency * 2.73, .29, .010),
                                  (frequency * 4.15, .13, .007)], SEED + number, soft=True)
        sounds.append(save('SW_V2_DominoPlaced_' + variant, samples, .48, 'Effects',
                           'Short ivory contact with soft felt damping; one of three variants.'))
    sounds.append(save('SW_V2_UIClick', impact(.075, [(735, .55, .012), (1791, .12, .006)],
                                            SEED + 10, soft=True), .26, 'UI', 'Soft interface contact.'))
    sounds.append(save('SW_V2_TileSelect', impact(.10, [(1060, .44, .023), (2507, .10, .007)],
                                               SEED + 11, soft=True), .30, 'UI', 'Light tile lift/selection tick.'))
    sounds.append(save('SW_V2_InvalidAction', phrase(.24, [(0, 285, .6), (.105, 255, .45)],
                                                   SEED + 12), .24, 'UI', 'Quiet two-part low contact; no alarm.'))
    sounds.append(save('SW_V2_Pass', impact(.19, [(330, .55, .035), (885, .12, .012)],
                                         SEED + 13, soft=True), .30, 'Effects', 'Subdued pass contact.'))
    sounds.append(save('SW_V2_HandWin', phrase(.40, [(0, 660, .55), (.09, 830, .48), (.18, 990, .40)],
                                             SEED + 14), .35, 'Effects', 'Restrained rising three-note result accent.'))
    sounds.append(save('SW_V2_HandLoss', phrase(.30, [(0, 440, .55), (.12, 330, .40)],
                                              SEED + 15), .28, 'Effects', 'Restrained falling two-note result accent.'))
    manifest = {'origin': 'Original procedural synthesis authored for Dominonline. No external samples.',
                'generator': 'generate_feedback.py', 'random_seed': SEED,
                'rights': 'Original project-owned generated sounds; no third-party audio license required.',
                'ambience': 'No believable licensed/original cafe recording available; hook only, silent by default.',
                'sounds': sounds, 'total_pcm_bytes': sum(sound['pcm_bytes'] for sound in sounds),
                'defaults': {'enabled': True, 'master': .8, 'ui': .32, 'effects': .7, 'ambience': .12},
                'verification': {'no_clipping': True, 'silent_file_edges': True, 'deterministic': True}}
    (ROOT / 'feedback_manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'sounds': len(sounds), 'total_pcm_bytes': manifest['total_pcm_bytes'],
                      'ambience': 'hook only; no loop generated'}, indent=2))


if __name__ == '__main__':
    main()
