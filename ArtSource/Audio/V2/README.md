# Original V2 presentation audio

Nine short mono 24 kHz, 16-bit feedback WAVs are authored procedurally for this project with Python standard library math, seeded noise and damped resonances. No downloaded/recorded samples, speech or copyrighted third-party audio are used. These are designed feedback, not authentic tea-house field recordings.

Run `generate_feedback.py` with Python, then run `import_feedback.py` through Unreal Editor Python. The deterministic manifest records exact hashes, duration, PCM payload, peak/RMS levels and source provenance. The nine clips total less than 100 KiB of source PCM. All are non-looping; edges are silent and peaks are below clipping.

`UDominoPresentationAudio::PlayCue` gates playback to a local, non-dedicated V2 game world. UI click/select/error are local widget hooks. A 20 Hz GameInstance observer reads only public board count, pass seat/timer and scores/match wins. It establishes a silent baseline, recognizes actual confirmed changes, and recognizes a set win when scores reset. No private hand contents or authoritative game logic are read/modified.

Default gain: master 0.8, UI 0.32, effects 0.7, optional ambience 0.12. All settings clamp to 0–1 and persist in the user's GameUserSettings.ini, across menu travel. Sound disable/master mute stops active feedback. At most eight short one-shots are retained, with a 45 ms debounce for repeated identical requests. Three placement variants rotate to avoid an identical repeated click. Separate category SoundClasses preserve future mixing/authoring control.

Cafe ambience is intentionally absent. `SetAmbience(WorldContext, AuthoredSound)` provides a low-volume optional hook for a later credible, licensed or original loop; null stops it. `HasAmbienceAsset` is false by default. No fake noise crowd or loud constant loop is generated. Headless `-nosound` runtime evidence cannot establish listening quality; audition in a sound-enabled client and physical Android testing remain necessary.
