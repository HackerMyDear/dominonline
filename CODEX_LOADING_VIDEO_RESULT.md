# Loading and intro placeholders — 2026-11-19

The current intro uses Higgsfield Unlimited Seedance 2.5 with the game's 08 BrightCafe screenshot as the opening frame and a crop of the 07 LongChain screenshot as the domino reference (`Saved/LoadingVideoPreview/Domino_Reference.png`). The camera settles into a three-quarter view of the table. The game edit holds that shot for the final 1.2 seconds, with the official logo, creator credit and tap-to-skip hint. On standalone startup the game viewport displays the cinematic, then switches to the packaged `Content/Movies/IntroHold.png` and blinks the hint in Slate until input dismisses the overlay. Loading uses camera moves over actual screenshots. Retain the 08 BrightCafe, 02 Seat0 and 07 LongChain landscape 1280x720 PNGs in `Saved/PremiumGameplayTable1/Screens/` for placeholder generation, and the original logo in `ArtSource/UI/V2/Branding/T_Official_Dominonline.png`.

## Validation

Raw ffprobe output for Intro.mp4:

```text
codec_name=h264
profile=Main
width=1280
height=720
pix_fmt=yuv420p
r_frame_rate=30/1
nb_frames=90
duration=3.000000
size=1152973
```

Raw ffprobe output for Loading.mp4:

```text
codec_name=h264
profile=Main
width=1280
height=720
pix_fmt=yuv420p
r_frame_rate=30/1
nb_frames=120
duration=4.000000
size=1358040
```

Each probe enumerated all streams and returned one video stream. Both files are silent and under 3 MB. Both store the MP4 index before the media data (moov/mdat type offsets in bytes: Intro 36/1921, Loading 36/2297).

FFmpeg RGB SSIM on the decoded Loading frames 0 and 119 was **0.953531** (1.0 means identical). The opening and closing shots use the same cafe composition and logo position.

The final card flashes the tap-to-skip hint twice. Decoded frames 60 and 70 show the visible and hidden states in `Saved/LoadingVideoPreview/Intro_Blink_On.png` and `Saved/LoadingVideoPreview/Intro_Blink_Off.png`. The hint region measured 493 bright pixels when visible and zero when hidden.

## Previews

Paths relative to the project root, in playback order:

| Intro (frames 0, 22, 44, 67, 89) | Loading (frames 0, 30, 60, 89, 119) |
| --- | --- |
| Saved/LoadingVideoPreview/Intro_1.png | Saved/LoadingVideoPreview/Loading_1.png |
| Saved/LoadingVideoPreview/Intro_2.png | Saved/LoadingVideoPreview/Loading_2.png |
| Saved/LoadingVideoPreview/Intro_3.png | Saved/LoadingVideoPreview/Loading_3.png |
| Saved/LoadingVideoPreview/Intro_4.png | Saved/LoadingVideoPreview/Loading_4.png |
| Saved/LoadingVideoPreview/Intro_5.png | Saved/LoadingVideoPreview/Loading_5.png |

## Reproduction and scope

Installed Gyan.FFmpeg 9.0.2 (including ffprobe) via WinGet. Open a new PowerShell after installation. From the project root, the following commands were run under Windows PowerShell with no profile:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/make_loading_videos.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools/make_loading_videos.ps1 -LoadingSource Content/Movies/Loading.mp4
powershell -NoProfile -ExecutionPolicy Bypass -File tools/make_loading_videos.ps1
```

The commands above tested the screenshot placeholders and Loading self-conversion. Running without arguments restores the screenshot placeholders. To reproduce the current cinematic intro, run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/make_loading_videos.ps1 -HiggsfieldIntroSource 'https://d8j0ntlcm91z4.cloudfront.net/user_338wLWPQwIkZSBpRK5hi4WTC6iq/hf_20261119_105759_c7bff51d-6446-4db9-907d-0c34fff805bc.mp4'
```

The cinematic command also accepts a local copy of the original Higgsfield MP4. For regular footage use -IntroSource and/or -LoadingSource. Regular conversion keeps source duration subject to 30 fps frame rounding.

Validation covered the encoded files, the Loading conversion path and the extracted hold image. The runtime handoff, touch dismissal and phone hardware decoding still need verification in a game build. No Unreal build or editor was launched.
