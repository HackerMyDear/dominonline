# DOMINONLINE Premium Menu 3.1 — ART-004 report

Date: 2026-10-17. Project: Unreal Engine 5.8.3, `Dominonline`.

## Result

The existing Premium Menu 3.0 sequence now presents a warmer private domino lounge. The room has framed walnut wall bays, cornices and pilasters, parquet, two visible wall sconces, six imported upholstered chairs, and a darker walnut hero table. The original emerald felt, domino layout, brass trim, Azerbaijani textile panels, shelf objects, patrons, menu UI and camera sequence remain in use. The first wide shot, close table composition, menu routes, and return path were captured in the running Windows D3D11 build.

This is a substantial improvement over the sparse 3.0 room, but the rendered scene remains stylized and does not match the photographic realism or spatial complexity of the supplied concept image.

## Asset research, downloads and licensing

Research and acquisition used official [Poly Haven asset pages](https://polyhaven.com/), its [license page](https://polyhaven.com/license) and [public API](https://polyhaven.com/our-api). Poly Haven states its assets are CC0 and may be used commercially without required attribution. All six candidates below were downloaded on 2026-10-17 through the offline acquisition script and verified against the API's reported MD5 and byte size. The five marked *imported* became Unreal assets; Dark Wood was evaluated and superseded by Walnut Veneer.

| Candidate | Creator | Decision and use |
| --- | --- | --- |
| [Walnut Veneer](https://polyhaven.com/a/walnut_veneer) | Jenelle van Heerden | Imported: hero table wood and architectural trim |
| [Wooden Panels](https://polyhaven.com/a/wooden_panels) | Dimitrios Savva | Imported: four rear wall bays |
| [Rectangular Parquet](https://polyhaven.com/a/rectangular_parquet) | Jenelle van Heerden; Sergej Majboroda | Imported: lounge floor |
| [Modern Arm Chair 01](https://polyhaven.com/a/modern_arm_chair_01) | Vibrant Nordic | Imported: four menu hero seats and two background lounge seats |
| [Industrial Wall Sconce](https://polyhaven.com/a/industrial_wall_sconce) | Ulan Cabanilla | Imported: two rear wall fixtures |
| [Dark Wood](https://polyhaven.com/a/dark_wood) | Dario Barresi; Dimitrios Savva; Rico Cilliers | Downloaded and evaluated; no final material reference |

All six are listed as CC0 by the source; none requires attribution. Voluntary creator credit, exact source URLs, formats, local source paths, hashes and sizes are in [THIRD_PARTY_ASSET_CREDITS.md](THIRD_PARTY_ASSET_CREDITS.md) and [provenance.json](ArtSource/ThirdParty/PolyHaven/provenance.json). The project does not call the asset API at runtime. Existing Fab and project-authored assets were reused where already present; no new Fab or Quixel license or download is claimed.

The five selected sets were imported to `/Game/Art/V2/Premium31`: 19 textures, seven PBR materials, two static meshes (28 `.uasset` files, 49,670,353 bytes on disk). Source files use 1K color, DirectX normal and roughness maps as applicable, plus FBX for the two props. [import_manifest.json](Saved/PremiumMenu31/import_manifest.json) lists every imported Unreal path, source file, material binding and mesh LOD count.

## Scene changes

- Added four shallow rear bays with panel textures, walnut framing and brass inlay; added rear and side cornices and side pilasters. The existing cultural wall textiles remain between bays.
- Bound the new parquet to the existing floor and walnut to the existing hero table wood slot, wainscot and architectural woodwork. The hero table felt, brass border and gameplay tiles remain intact.
- Placed imported lounge chairs in the background and at all four hero-table positions. The four imported hero chairs are visible for the front end; the original gameplay chairs return outside that presentation. Gameplay seat transforms were not changed.
- Placed two imported wall sconces with emissive bulb material. Menu-only, shadowless warm point glows augment them on desktop; those new glows are disabled on Android. Retuned the table key and background fills toward warmer color and controlled contrast.
- Preserved the existing wide-to-hero hybrid camera and input routes. The additional wall rhythm, lit bays, chairs and table material change what those established shots frame; no camera rig or authoritative domino logic was changed.
- Explicitly rebound new `Premium*` components after loading the existing placed actor. Its older serialized component arrays do not automatically include new C++ default components.

## Android-minded asset setup

Textures are capped at 1024 and use streaming. The two imported meshes each have LOD0 and a roughly 50% triangle LOD1 with a 0.25 screen-size threshold. Import generated collision was disabled, and the editor removed mesh collision. New sconces use opaque PBR materials and their added point glows are desktop menu only. The existing mobile table-fill path remains available.

This is an asset-budget pass, not an Android performance certification. Android frame time, texture residency, draw calls, thermal behavior and actual device appearance remain unmeasured. No Android package was built.

## Build and validation

| Check | Evidence | Result |
| --- | --- | --- |
| Windows Editor Development build | [ART004_Build_DetailCapture.log](Saved/Logs/ART004_Build_DetailCapture.log) | Succeeded, 0 failed |
| Import and mesh LODs | [ART004_Import_LOD.log](Saved/Logs/ART004_Import_LOD.log), [import_manifest.json](Saved/PremiumMenu31/import_manifest.json) | 28 assets; both meshes have two LODs |
| Map, materials, mesh references | [ART004_Validate_Final.log](Saved/Logs/ART004_Validate_Final.log), [asset_validation.json](Saved/PremiumMenu31/asset_validation.json) | Scene loaded; one environment actor, 42 inspected components; required assets and bindings present |
| Selected menu, input, gameplay and QA regressions | [PremiumMenu31Acceptance/index.json](Saved/Automation/PremiumMenu31Acceptance/index.json) | 15 passed, 0 failed |
| Actual Windows D3D11 visual/menu fixture | [PremiumMenu31VisualLOD/index.json](Saved/Automation/PremiumMenu31VisualLOD/index.json), [ART004_D3D11_LOD.log](Saved/Logs/ART004_D3D11_LOD.log) | 1 passed, 0 failed; D3D11 SM5; two local menu/game/menu cycles |

The D3D11 fixture uses mocked account transport and local memory storage. It captures the menu and routes without changing production services. The host was Windows 11 with Intel UHD Graphics 770. The constrained portrait request was rendered at 720×1070 by the available display rather than a true 720×1280 device capture.

## Actual Unreal captures and 3.0 comparison

All images below are direct captures from the final D3D11 run, not concept art. The existing 3.0 baseline is in [Saved/PremiumMenu3/Screens](Saved/PremiumMenu3/Screens).

| View | 3.1 capture | Visible change from 3.0 |
| --- | --- | --- |
| Wide portrait lounge | [00 wide lounge](Saved/PremiumMenu31/Screens/00_Wide_Lounge_Portrait_540x960.png) | Framed and lit rear bays, denser furniture, darker wood |
| Close hero table | [01 hero table](Saved/PremiumMenu31/Screens/01_Hero_Table_Portrait_540x960.png) | Upholstered seats, walnut frame, preserved emerald play surface |
| Portrait modes | [02 play modes](Saved/PremiumMenu31/Screens/02_PlayModes_Portrait_540x960.png) | Menu readability over the revised room |
| Landscape main menu | [04 landscape lounge](Saved/PremiumMenu31/Screens/04_Lounge_Landscape_1280x720.png) | Room depth and four-seat hero arrangement |
| Landscape modes | [05 landscape modes](Saved/PremiumMenu31/Screens/05_PlayModes_Landscape_1280x720.png) | Route and orientation check |
| Environment without UI | [10 environment details](Saved/PremiumMenu31/Screens/10_Environment_Details_Landscape_1280x720.png) | Panels, sconces, flooring and upholstery are directly visible |

Additional [settings](Saved/PremiumMenu31/Screens/03_Settings_Portrait_540x960.png), [account](Saved/PremiumMenu31/Screens/06_Account_Portrait_540x960.png), [tall portrait](Saved/PremiumMenu31/Screens/07_Lounge_TallPortrait_540x1070.png), [constrained orientation](Saved/PremiumMenu31/Screens/08_Lounge_Constrained_720x1070.png), and [return to menu](Saved/PremiumMenu31/Screens/09_Lounge_ReturnPortrait_540x960.png) captures complete the 11-image set.

## Project files changed for ART-004

- `Source/Dominonline/DominoCafeEnvironmentV2.cpp`: architectural components, imported furniture and fixtures, material binding and menu-only presentation lights and seats.
- `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp`: isolated 3.1 screenshot output and environment-detail capture in the existing visual fixture.
- `ArtSource/ThirdParty/download_art004.py`, `import_art004.py`, `validate_art004.py`: reproducible acquisition, Unreal import and scene verification.
- `ArtSource/ThirdParty/PolyHaven/`: downloaded sources and provenance record.
- `Content/Art/V2/Premium31/`: new textures, materials and meshes.
- `THIRD_PARTY_ASSET_CREDITS.md` and this report.

The existing map and unrelated working-tree changes were preserved. Nothing was staged or committed. Production accounts, services and the multiplayer pilot were not changed.

## Remaining visual limits

The established room scale and camera staging constrain how closely this can resemble the supplied panoramic, photographic concept. Background cafe tables, patrons and smaller decor remain simpler than the imported hero seating; some wall and floor texture repetition is still visible in the unobstructed environment capture. Further art passes would need bespoke architectural meshes and prop dressing plus device profiling before claiming commercial final quality or Android performance.
