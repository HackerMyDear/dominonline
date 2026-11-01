"""Turn the Freesound Turkish cafe recording into SW_V2_CafeAmbience.wav.

Source: "AMBRest_Turkish Cafe Breakfast Ambience" by TheFieldRecordist, CC BY 4.0
https://freesound.org/people/TheFieldRecordist/sounds/789044/ (96 kHz, 24-bit stereo).

Usage: python -I prepare_cafe_ambience.py <source.wav> analyze
       python -I prepare_cafe_ambience.py <source.wav> build <start_seconds>

The build folds a stereo source down to mono and decimates it to 32 kHz (triangular
anti-alias filter). It cuts a 60 s window and crossfades its tail over its head
with equal power, so the loop has no seam. It then normalises to a quiet,
headroom-safe level. Standard library only.
"""
from array import array
from operator import add
from pathlib import Path
import hashlib
import json
import math
import struct
import sys
import wave

ROOT = Path(__file__).resolve().parent
OUT_RATE = 32000
LOOP_SECONDS = 60.0
CROSSFADE_SECONDS = 3.0


def load_mono_32k(path):
    with wave.open(str(path), 'rb') as stream:
        channels, width, rate, frames = stream.getnchannels(), stream.getsampwidth(), stream.getframerate(), stream.getnframes()
        raw = stream.readframes(frames)
    if width != 3 or rate != 96000:
        raise SystemExit(f'Expected 24-bit 96 kHz source, got {width * 8}-bit {rate} Hz')
    # Widen 24-bit little-endian samples to 32-bit by placing them in the top three bytes.
    wide = bytearray(len(raw) // 3 * 4)
    wide[1::4] = raw[0::3]
    wide[2::4] = raw[1::3]
    wide[3::4] = raw[2::3]
    samples = array('i', bytes(wide))
    mono = list(map(add, samples[0::2], samples[1::2])) if channels == 2 else list(samples)
    # 3-tap box, then a 3-sample decimating box: a [1,2,3,2,1] triangle ahead of 96k -> 32k.
    boxed = list(map(add, map(add, mono[0:-2], mono[1:-1]), mono[2:]))
    decimated = list(map(add, map(add, boxed[0::3], boxed[1::3]), boxed[2::3]))
    scale = 1.0 / (2 ** 31 * channels * 9)
    return [value * scale for value in decimated]


def window_stats(samples, seconds=1.0):
    size = round(seconds * OUT_RATE)
    rows = []
    for start in range(0, len(samples) - size + 1, size):
        chunk = samples[start:start + size]
        energy = sum(value * value for value in chunk) / size
        diff = sum((chunk[index] - chunk[index - 1]) ** 2 for index in range(1, size)) / size
        peak = max(abs(value) for value in chunk)
        rows.append((start / OUT_RATE, 10 * math.log10(energy + 1e-12), 10 * math.log10(peak * peak + 1e-12),
                     10 * math.log10(diff / (energy + 1e-12) + 1e-12)))
    return rows


def analyze(samples):
    rows = window_stats(samples)
    print('sec  rms_db  peak_db  hf_ratio_db')
    for second, rms, peak, hf in rows:
        print(f'{second:5.0f} {rms:7.1f} {peak:7.1f} {hf:7.1f}')
    span = round(LOOP_SECONDS + CROSSFADE_SECONDS)
    best = []
    for first in range(0, len(rows) - span + 1):
        window = rows[first:first + span]
        rms = [row[1] for row in window]
        crest = max(row[2] - row[1] for row in window)
        hf = max(row[3] for row in window)
        best.append((max(rms) - min(rms) + .5 * max(0.0, crest - 18) + .3 * max(0.0, hf - sorted(r[3] for r in rows)[len(rows) // 2] - 3), first))
    best.sort()
    print('steadiest 63 s windows (score, start):', best[:6])


def build(samples, start):
    loop_frames = round(LOOP_SECONDS * OUT_RATE)
    fade_frames = round(CROSSFADE_SECONDS * OUT_RATE)
    first = round(start * OUT_RATE)
    piece = samples[first:first + loop_frames + fade_frames]
    if len(piece) < loop_frames + fade_frames:
        raise SystemExit('Window runs past the end of the source')
    loop = piece[:loop_frames]
    for index in range(fade_frames):
        mix = index / fade_frames
        loop[index] = loop[index] * math.sin(mix * math.pi / 2) + piece[loop_frames + index] * math.cos(mix * math.pi / 2)
    mean = sum(loop) / len(loop)
    loop = [value - mean for value in loop]
    rms = math.sqrt(sum(value * value for value in loop) / len(loop))
    peak = max(abs(value) for value in loop)
    # Aim for the same -25 dBFS RMS as the synthesized bed, but never above -3 dBFS peak.
    gain = min(10 ** (-25 / 20) / rms, .7 / peak)
    pcm = [max(-32767, min(32767, round(value * gain * 32767))) for value in loop]
    file = ROOT / 'SW_V2_CafeAmbience.wav'
    with wave.open(str(file), 'wb') as stream:
        stream.setnchannels(1)
        stream.setsampwidth(2)
        stream.setframerate(OUT_RATE)
        stream.writeframes(struct.pack('<' + 'h' * len(pcm), *pcm))
    out_peak = max(abs(value) for value in pcm) / 32767
    out_rms = math.sqrt(sum((value / 32767) ** 2 for value in pcm) / len(pcm))
    return {'name': 'SW_V2_CafeAmbience', 'source': file.name, 'asset': '/Game/Audio/V2/SW_V2_CafeAmbience',
            'category': 'Ambience', 'looping': True,
            'description': 'Real Turkish cafe breakfast ambience, 60 s mono loop cut from Freesound 789044.',
            'origin': {'title': 'AMBRest_Turkish Cafe Breakfast Ambience_R Najmeddine_TheFieldRecordist',
                       'author': 'TheFieldRecordist', 'url': 'https://freesound.org/people/TheFieldRecordist/sounds/789044/',
                       'license': 'CC BY 4.0', 'license_url': 'https://creativecommons.org/licenses/by/4.0/',
                       'source_window_seconds': [start, start + LOOP_SECONDS + CROSSFADE_SECONDS],
                       'changes': 'Stereo to mono, 96 kHz to 32 kHz, trimmed, crossfaded into a loop, level normalised.'},
            'frames': len(pcm), 'duration_seconds': len(pcm) / OUT_RATE, 'channels': 1, 'bits': 16,
            'sample_rate': OUT_RATE, 'peak_dbfs': round(20 * math.log10(out_peak), 2),
            'rms_dbfs': round(20 * math.log10(out_rms), 2), 'loop_seam_step': round(abs(pcm[-1] - pcm[0]) / 32767, 5),
            'pcm_bytes': len(pcm) * 2, 'file_bytes': file.stat().st_size,
            'sha256': hashlib.sha256(file.read_bytes()).hexdigest()}


def main():
    source, mode = Path(sys.argv[1]), sys.argv[2]
    samples = load_mono_32k(source)
    if mode == 'analyze':
        analyze(samples)
        return
    row = build(samples, float(sys.argv[3]))
    manifest_path = ROOT / 'turn_ambience_manifest.json'
    manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
    manifest['sounds'] = [sound for sound in manifest['sounds'] if sound['name'] != row['name']] + [row]
    manifest['ambience_source'] = 'prepare_cafe_ambience.py (CC BY 4.0 recording, see THIRD_PARTY_ASSET_CREDITS.md)'
    manifest_path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({key: row[key] for key in ('duration_seconds', 'peak_dbfs', 'rms_dbfs', 'loop_seam_step', 'file_bytes')}, indent=2))


if __name__ == '__main__':
    main()
