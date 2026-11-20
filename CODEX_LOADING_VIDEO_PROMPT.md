# Codex task: placeholder loading/intro videos + conversion script (2026-11-19)

Owner wants a video on the loading screen and at game start instead of the static "Loading..." logo screen.
Claude already wrote and compiles the game code (see `LOADING_VIDEO_PLAN.md`, read it first). The code plays two optional raw files:

- `Content/Movies/Intro.mp4` — engine startup movie, plays once when the app starts, tap skips it.
- `Content/Movies/Loading.mp4` — loops silently in the in-game loading overlay (`UDominoBrandTransitionSubsystem`).

Both files are missing today, so the game shows the old logo screen. Your job: create the two files and a repeatable script.
The real videos will come later from the owner (own footage or AI video); the placeholders only prove the pipeline.

## Hard rules
- Do NOT build or run Unreal (no UnrealBuildTool, no UnrealEditor, no automation tests). Claude builds and tests. A Claude build of
  `DominonlineEditor` may be running right now.
- Do NOT edit anything under `Source/` or `Config/`, and do not edit `LOADING_VIDEO_PLAN.md`. Do not commit.
- You may create/change only: `Content/Movies/Intro.mp4`, `Content/Movies/Loading.mp4`, `tools/make_loading_videos.ps1`,
  `CODEX_LOADING_VIDEO_RESULT.md`, and preview images under `Saved/LoadingVideoPreview/`.

## Required output format (the phone decodes these with hardware H.264)
- MP4, H.264 `libx264`, `-profile:v main`, `-pix_fmt yuv420p`, 1280x720, exactly 30 fps, `-movflags +faststart`. No HEVC/VP9/AV1.
- `Loading.mp4`: 4 seconds, **no audio track** (`-an`), must loop seamlessly (last frame flows into the first), under 3 MB.
- `Intro.mp4`: 3 seconds, no audio track for the placeholder, under 3 MB. Fades in from black, holds, no fade-out needed.

## Tooling
ffmpeg is NOT installed on this PC. Either `winget install Gyan.FFmpeg` (then reopen the shell), or `pip install imageio-ffmpeg`
and use `imageio_ffmpeg.get_ffmpeg_exe()`. ffprobe is needed for validation (the winget build has it).

## Placeholder content
Source logo: `ArtSource/UI/V2/Branding/T_Official_Dominonline.png` (1024x1024, has alpha — keep it). Use this exact logo, do not redraw it.
- Background: near-black `#030303` full frame (the loading screen background is `0.010` linear grey).
- `Loading.mp4`: logo about 460 px tall in the middle, slow breathing pulse (scale about +-4%) with a full period of exactly 4 s so it loops
  seamlessly; optional faint warm glow behind it (`#A66E33`-ish, low opacity). Hint: `scale=w='...sin(2*PI*t/4)...':eval=frame` then `overlay`
  centred with `x=(W-w)/2:y=(H-h)/2`.
- `Intro.mp4`: same logo, fades in from black over about 1 s while growing from 92% to 100%, then holds.
- Keep the important picture in the middle: phones are wider than 16:9, so the video is scaled to fill and loses a strip at top and bottom.

## Script `tools/make_loading_videos.ps1`
Repeatable, PowerShell 5.1 compatible, idempotent. Parameters:
- no arguments: generate both placeholders from the logo as above.
- `-LoadingSource <file>` and/or `-IntroSource <file>`: convert the owner's real footage to the exact format above
  (scale to fill 1280x720 then centre-crop, 30 fps, H.264 main yuv420p, faststart; Loading: strip audio; Intro: keep audio as AAC 128k if the
  source has audio). For `Loading` print a warning if the clip is shorter than 3 s or longer than 8 s, and an error if the output exceeds 12 MB.
- It must find ffmpeg on PATH or fail with a clear message telling how to install it. It writes into `Content/Movies/`.

## Validate (put the results in the result file)
For each output run `ffprobe -v error -show_entries stream=codec_name,profile,pix_fmt,width,height,r_frame_rate,nb_frames -show_entries format=duration,size -of default=nw=1`
and confirm: h264, Main, yuv420p, 1280x720, 30/1, duration 4.0 (Loading) / 3.0 (Intro), no audio stream, size limits.
Extract 5 evenly spaced frames of each to `Saved/LoadingVideoPreview/<name>_<n>.png` so Claude can look at them.
For `Loading.mp4` also compare the first and last frame (e.g. ffmpeg `ssim` or `psnr`); they should be nearly identical.

## Done when
- `Content/Movies/Intro.mp4` and `Content/Movies/Loading.mp4` exist and pass the checks above.
- `tools/make_loading_videos.ps1` runs from a clean shell and was tested in both modes (placeholder mode, and with `-LoadingSource` pointing at your own
  generated `Loading.mp4` as a stand-in "real" clip).
- `CODEX_LOADING_VIDEO_RESULT.md` lists: files created, the ffprobe output, the first/last-frame comparison number, preview image paths,
  how ffmpeg was installed, and anything you could not verify. Do not claim the videos play in the game: you did not run Unreal.
