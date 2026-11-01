# Third-party asset credits — Premium Menu 3.1

This file records the assets newly downloaded and imported for ART-004 on
2026-10-17. All five assets below came from Poly Haven at 1K source resolution.
Poly Haven publishes its assets under [CC0](https://polyhaven.com/license),
which permits commercial game use and does not require attribution. Creator
names are retained here as voluntary credit. The project does not call the
Poly Haven API at runtime.

| Asset | Creator | Source | Source files | Unreal destination | Attribution |
| --- | --- | --- | --- | --- | --- |
| Walnut Veneer | Jenelle van Heerden | [Poly Haven](https://polyhaven.com/a/walnut_veneer) | 1K PNG diffuse and DirectX normal; 1K JPG roughness | `/Game/Art/V2/Premium31/Materials/M_PM31_Walnut` and `Textures/T_PM31_Walnut_*` | None required (CC0) |
| Wooden Panels | Dimitrios Savva | [Poly Haven](https://polyhaven.com/a/wooden_panels) | 1K PNG diffuse and DirectX normal; 1K JPG roughness | `/Game/Art/V2/Premium31/Materials/M_PM31_WallPanel` and `Textures/T_PM31_WallPanel_*` | None required (CC0) |
| Rectangular Parquet | Jenelle van Heerden; Sergej Majboroda | [Poly Haven](https://polyhaven.com/a/rectangular_parquet) | 1K PNG diffuse and DirectX normal; 1K JPG roughness | `/Game/Art/V2/Premium31/Materials/M_PM31_Parquet` and `Textures/T_PM31_Parquet_*` | None required (CC0) |
| Modern Arm Chair 01 | Vibrant Nordic | [Poly Haven](https://polyhaven.com/a/modern_arm_chair_01) | 1K FBX; 1K PNG diffuse, DirectX normal and roughness for legs and pillow | `/Game/Art/V2/Premium31/Meshes/SM_PM31_LoungeChair`, two materials and six textures | None required (CC0) |
| Industrial Wall Sconce | Ulan Cabanilla | [Poly Haven](https://polyhaven.com/a/industrial_wall_sconce) | 1K FBX; 1K PNG diffuse, DirectX normal, roughness and bulb diffuse | `/Game/Art/V2/Premium31/Meshes/SM_PM31_WallSconce`, two materials and four textures | None required (CC0) |

The exact download URLs, file hashes, sizes, and source-file paths are in
[`ArtSource/ThirdParty/PolyHaven/provenance.json`](ArtSource/ThirdParty/PolyHaven/provenance.json).
The Unreal import manifest is in `Saved/PremiumMenu31/import_manifest.json`.
Previously present Fab and project-authored assets were not newly downloaded or
relicensed in this pass.

Poly Haven's [Dark Wood](https://polyhaven.com/a/dark_wood) was also downloaded
and evaluated (Dario Barresi, Dimitrios Savva and Rico Cilliers, CC0), then
replaced by the walnut veneer in the final Unreal materials. Its source files
remain in `ArtSource/ThirdParty/PolyHaven/dark_wood` for provenance; no final
3.1 material references them.

## Stitch menu typography

- Epilogue Bold and Plus Jakarta Sans Regular, from the official Google Fonts repository. Both are distributed under the SIL Open Font License 1.1.
- Sources, original variable fonts, static runtime instances and licenses: `ArtSource/Fonts/Stitch/`.
- Inline Unreal FontFace assets: `Content/UI/V2/Fonts/Stitch/`.
- The Stitch home background, carpet edge and menu symbols are resolution-independent project-native vector artwork; the existing Dominonline logo is reused.

## Cafe ambience — Freesound (CC BY 4.0, attribution required)

| Asset | Creator | Source | License | Used as |
| --- | --- | --- | --- | --- |
| AMBRest_Turkish Cafe Breakfast Ambience_R Najmeddine_TheFieldRecordist | TheFieldRecordist | [Freesound #789044](https://freesound.org/people/TheFieldRecordist/sounds/789044/) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | `/Game/Audio/V2/SW_V2_CafeAmbience` (gameplay ambience loop) |

Downloaded 2026-11-01 to `ArtSource/ThirdParty/Freesound/` (96 kHz 24-bit stereo WAV, 224 s). The 123 MB original is not committed (it is in `.gitignore`); re-download it from the link above. SHA-256: `cbbfc23b35d55f3d1455c9a17d1fa71efbf69c5e7f364ad56316319732297da1`.
`ArtSource/Audio/V2/prepare_cafe_ambience.py` made these changes:
- folded the stereo source to mono;
- resampled it to 32 kHz;
- cut seconds 96–159;
- crossfaded the cut into a 60 s loop;
- normalised its level.

The exact window and hashes are recorded in `ArtSource/Audio/V2/turn_ambience_manifest.json`.

**Required attribution text:** "Turkish Cafe Breakfast Ambience" by TheFieldRecordist (freesound.org/s/789044), licensed under CC BY 4.0, modified.
This line must appear in the shipped game's credits or store description before release. The game has no credits screen yet.
