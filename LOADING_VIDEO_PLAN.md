# Loading and intro video

Status 2026-11-19: code is in place and compiles. **No video files exist yet**, so the game still shows the logo loading screen. Dropping the files below into `Content/Movies/` switches the videos on. Nothing needs to be re-cooked: they are raw files.

## The two videos

| File | Where it shows | Behaviour |
| --- | --- | --- |
| `Content/Movies/Intro.mp4` | Right after the app starts (engine startup movie, `MoviePlayerSettings` in `Config/DefaultGame.ini`) | Plays in full, a tap skips it. Audio plays if the file has audio. |
| `Content/Movies/Loading.mp4` | In-game loading overlay: opening a table, joining a friend room, returning to the menu | Loops silently until the destination is ready. The logo is shown first and fades out once the first video frame is playing. |

Both files are optional and independent. A missing file means "no video there", never an error.

## Video requirements (Android first)

- Landscape 16:9. 1280x720 is enough for phones; 1920x1080 only if the file stays small.
- MP4 container, H.264 video (Main profile), `yuv420p`, 30 fps. Do not use HEVC or VP9.
- `Loading.mp4`: 3 to 6 seconds, built so the last frame flows into the first (it loops), no audio track, under about 10 MB.
- `Intro.mp4`: 2 to 5 seconds. Long intros annoy returning players.

Convert any source video with ffmpeg:

```
ffmpeg -i source.mov -vf "scale=1280:720:force_original_aspect_ratio=increase,crop=1280:720,fps=30" -c:v libx264 -profile:v main -pix_fmt yuv420p -crf 23 -preset slow -movflags +faststart -an Loading.mp4
ffmpeg -i source.mov -vf "scale=1280:720:force_original_aspect_ratio=increase,crop=1280:720,fps=30" -c:v libx264 -profile:v main -pix_fmt yuv420p -crf 23 -preset slow -movflags +faststart -c:a aac -b:a 128k Intro.mp4
```

Keep the important part of the picture in the middle: the video is scaled to fill the screen. A 16:9 video on a wider phone screen (for example 20:9) is scaled to the screen width and loses a strip at the top and bottom.

## How it works

- `Intro.mp4`: `[/Script/MoviePlayer.MoviePlayerSettings]` in `DefaultGame.ini` (`+StartupMovies=Intro`, `bWaitForMoviesToComplete=True`, `bMoviesAreSkippable=True`). The engine ignores a startup movie whose file is missing. `UDominoBrandTransitionSubsystem::PreMap` no longer replaces the loading screen while the startup movie is still playing, otherwise the intro would be cut short when the first map finished loading.
- `Loading.mp4`: `UDominoBrandTransitionSubsystem` (`Source/Dominonline/DominoBranding.cpp`) creates a `UMediaPlayer` + `UMediaTexture` the first time a transition is still waiting for its destination. The video layer sits above the dark background and below the logo, caption and cancel button.
- Short transitions (the destination is ready within a fraction of a second) never start the video. That is intended: no forced delay.
- If the file is missing, cannot open, or errors while playing, the overlay stays the old logo screen.

## Switches

- Cut the intro when loading ends instead of always playing it fully: `bWaitForMoviesToComplete=False`.
- Disable the intro: remove `+StartupMovies=Intro` (or just do not add the file).
- Make `Loading.mp4` play with sound: set `NativeAudioOut=true` on the player in `EnsureVideo`. Off by default so it does not fight the game music.

## Known limits of the first version

- During a real map load (for example a client joining a friend room on another map) the game thread is blocked, so the video freezes and the loading-thread logo screen is shown. The video continues as soon as the map is loaded. Playing the video there too would need `FLoadingScreenAttributes::MoviePaths` plus a transparent widget; not done.
- Not yet verified on a phone. Packaging is on hold until requested (see `no-package-until-asked` memory). To test on Windows, copy a file to `Content/Movies/` and run the game with PIE or `-game`; the intro only plays in a packaged build or standalone game, not in PIE.

## Steps for you

1. Make the video(s) and convert with the commands above.
2. Put them in `Content/Movies/` named exactly `Intro.mp4` and `Loading.mp4`.
3. Tell me; I test on Windows, then we package one build for the phone when you say so.
