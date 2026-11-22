# Codex task 3: make the three venues look good on a phone (2026-11-20)

Owner's words: the venues work, but in Blender you saw the outdoors (lake, sky) and in the game the outside is **black**.
The owner gives you **creative freedom** on the look. Make each venue feel like a real, warm, believable place.
The owner will judge the result on a phone (test APK built by Claude), so phone look and performance matter most.

## What exists (read first)
- `Source/Dominonline/DominoVenues.h/.cpp`: venue list (`All()`), `ADominoVenueBackdrop` (spawns `SM_Venue_<Name>`, hides café props
  farther than `KeepRadius` = 180 cm from the hero table; the hero table and 4 chairs always stay), `Apply` / `RestoreCafe`.
- Assets: `Content/Venues/<Name>/` = `SM_Venue_<Name>`, `Materials/`, `Textures/`, `PAL_Venue_<Name>` (label → own pak chunk 101/102/103).
- Pipeline: `ArtSource/{AtelyeCafe,GolSahili,NarHeyeti}/*.blend` → `ArtSource/Venues/export_venues.py` (Blender 5.2,
  `C:\Program Files\Blender Foundation\Blender 5.2\blender.exe`) → FBX → `ArtSource/Venues/import_venues.py` (UE Python, header has the
  command) → `ArtSource/Venues/verify_venues.py`. Import paths already point at `/Game/Venues/<Name>`.
- Why it is black: the Blender "outside" is only the **World background colour** (Atelye/Göl Sahili: light blue day sky,
  Nar Həyəti: blue-hour sky). FBX does not carry the World, and the café level has no sky. Today: 130–170k tris, 13–19 materials per venue.

## Goals (your design choices inside these)
1. **Sky / outdoors** for every venue: no black anywhere the camera can see. E.g. a sky dome (inverted sphere, unlit/emissive gradient
   in the venue's Blender sky colours, horizon haze) plus whatever distant scenery sells the place (lake and ridges for Göl Sahili,
   old-town roofline for Nar Həyəti, winter street for Atelye). Your call how.
2. **Lighting**: venues currently read too dark. Warm, readable, the dominoes and table must stay clearly visible.
   Prefer baked/emissive looks over many dynamic lights (mobile). Any light you add must belong to the venue and disappear on `RestoreCafe`.
3. **Materials**: fix obviously wrong ones (Atelye's parquet reads grey). Merge materials where it does not hurt the look.
4. **Phone budget per venue**: ≈ ≤ 60k triangles visible, ≤ 8–10 materials, textures ≤ 1024², downloaded pak ≤ ~12 MB.
   Remove or simplify what the camera never sees.

## Hard rules
- The classic café (default venue) must look exactly as today. Game rules, camera, table, chairs, dominoes: unchanged.
- Every venue asset stays under `/Game/Venues/<Name>/` (otherwise it lands in the base game or the wrong chunk). Keep the
  `PAL_Venue_*` labels and chunk ids, and keep `SM_Venue_<Name>` object paths (or update `DominoVenues.cpp` if you must add assets).
- Do NOT edit: `DominoVenueContent*`, the main menu / settings UI files, `Config/`, `Backend/`, `tools/`, any non-venue file.
  You may edit `DominoVenues.h/.cpp` (backdrop: sky, lights, extra venue components), the venue tests, `ArtSource/Venues/*`,
  the three venue `.blend` sources or copies of them, and `Content/Venues/**`.
- Other sessions have uncommitted changes in this repo. Touch only the files above. **Do not commit, package, deploy or upload.**
- Run at most one Unreal process at a time (D: is an HDD). Build C++ with PowerShell:
  `& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" DominonlineEditor Win64 Development "-Project=D:\Games\Unreal Projects\Dominonline\Dominonline.uproject" -NoXGE -NoUBA -MaxParallelActions=2 -WaitMutex`
  (if `cl.exe` stalls, read the big `.pch` files once, e.g. `cat` them, to warm the disk cache).

## Done when
- `tools/run_automation_filter.ps1 -Filter 'StartsWith:Dominonline.Venues+StartsWith:Dominonline.MainMenu' -Name VenuesVisual` passes.
- `tools/run_automation_filter.ps1 -Filter 'Dominonline.Venues.Rendered.Review' -Rendered -Name VenuesRendered` passes and the new
  screenshots in `Saved/Venues/Rendered_*` show no black outdoors; compare with `Saved/Venues/Rendered_20261119_175232/` (before).
- Write `CODEX_VENUE_VISUAL_RESULT.md`: what you changed and why (short), per-venue tris / materials / texture sizes, screenshot paths.
  Claude then cooks, re-splits the paks and builds the test APK for the owner.
