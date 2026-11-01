# Domino Pack Rev 1 integration

Project: `Dominonline.uproject` in the Documents/Unreal Projects checkout.

## Imported content

- Original downloaded files are preserved in `ArtSource/Fab/DominoPackRev1`.
- Normalized FBX exports and their pip-count manifest are in
  `ArtSource/Blender/Exports/Domino/PackRev1`.
- Blender working files are in `ArtSource/Blender/Working/Domino/PackRev1`.
- Unreal content is in `/Game/Art/V2/Domino/PackRev1`: 28 double-six meshes,
  the supplied palette texture, one material and two tint instances (32 assets).
- Meshes retain the authored recessed pips and UVs. The source's upright axes
  are normalized to X=length, Y=width, +Z=front, with centered pivots and
  dimensions 5 x 2.5 x 0.9 cm. All 28 source pip counts were validated.
- Unreal LOD build settings explicitly recompute normals after normalization;
  Interchange initially retained imported normals despite legacy FBX defaults.

## Runtime presentation

`Domino3DPrototype.cpp/.h` selects canonical authored faces for all 49 ordered
value pairs. A child face rotates 180 degrees for reversed values without
rotating the layout/collision root. Selection changes tint without replacing
the palette or accumulating lift. Old procedural marks are hidden in V2;
the legacy V1 presentation and V2 fallback remain intact.

`DominoCharacterPresentation.cpp` and `DominoShufflePresentation.cpp` use the
blank 00 mesh for public backs and face-down pools, never hidden hand values.
The existing 2D hand widget, gameplay rules, network state and maps are unchanged.

## Verification (2026-10-07)

- DominonlineEditor Win64 Development: succeeded.
- Eight targeted automation tests passed, including the new
  `Dominonline.CafeV2.DominoPackPresentation` test, layout, placement,
  shuffle, confirmed-tile presentation, prototype and view-mode tests.
- The additional existing `Dominonline.ClassicRenderedRuntime` test fails on
  pre-existing expectations: V2 yaw is limited to 30 degrees but the test expects
  40/65; ClassicTable intentionally hides skeletal bodies but the test expects
  them visible. These runtime/test policies were not changed for this pack.
- Full game renders and an isolated all-28 capture were inspected. Validation
  logs/reports are under `Saved/Validation/DominoPackRev1`; the all-28 image is
  `Saved/Screenshots/WindowsEditor/DominoPackRev1_All28.png`.
- Close-up faces are intact. At the distant 1280x720 table view, dense 5/6 pip
  recesses and bevel shadows have jagged small-pixel outlines. The original pip
  geometry was preserved rather than redesigned for that view.
- `git diff --check` and whitespace checks of the new text files passed.
- No Android/APK build was started for this integration, as requested by the user.
- No commit was created.

## Reproduction scripts

Run `prepare_domino_pack_rev1.py` with installed Blender, then
`import_domino_pack_rev1.py` using the full Unreal Editor Python environment.
`capture_domino_pack_rev1.py` creates a temporary review gallery without saving
a map. Its optional `-ReimportDominoPack` command-line flag also refreshes the
import first. It does not package an APK.
