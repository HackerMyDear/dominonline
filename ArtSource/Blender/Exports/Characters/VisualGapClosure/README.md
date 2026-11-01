# V2 seated identity derivatives

These assets are local derivatives of the existing legally supplied CartoonGameMan source. Original `ArtSource/Fab/**`, Stage5, the existing Detailed derivative, its 101-bone skeleton and the confirmed-play animation are preserved.

Run from the project root:

1. `C:/Python314/python.exe ArtSource/Blender/Scripts/create_visual_gap_character_textures.py`
2. Blender 5.2 `--background --python ArtSource/Blender/Scripts/create_visual_gap_characters.py`
3. Run `ArtSource/Blender/Scripts/import_visual_gap_characters.py` inside a full Unreal Editor Python session. Asset imports require Slate; a Python commandlet is not sufficient.

Three identities use the original 101 unchanged rest bones and five original material-slot names. No retargeting or authoritative game-state changes are required. The separate 6.6/7.4/8.2-second baked idles return after the existing confirmed-play animation. Geometry skinning and per-corner colors survive FBX round-trip; compatibility evidence is under `Saved/Validation/VisualGapClosure/character_derivative_roundtrip.json`.

- Elder: modest flat cap, broader cheek, grey short beard, open green cardigan.
- Mature: wider jaw, receding hair, short moustache, cream shirt and charcoal waistcoat.
- Young: narrower/longer face, solid short side-part hair, lighter stubble, teal shirt.

Oversized eye geometry/openings are reduced together. Opaque hair cards are replaced with low-cost closed hair/cap shapes. Skin roughness is matte, with a shared local 1K normal atlas. Clothing/accessories use vertex color plus one shared tiny weave texture. All five material slots remain opaque. Three new 1K skin maps provide face detail; the existing 256 eye map is reused. LOD1 is configured at 42% geometry, screen threshold 0.45.

Runtime identity selection is relative to the local seat, ensuring all three visible opponents differ for every local seat. In the normal local-seat-0 match, Seat1 is Elder, Seat2 is Mature and Seat3 is Young. This presentation-only selection does not add replicated identity data.

The source remains stylized. These derivatives improve visible diversity and eye proportions; they do not equal the realistic human reference images. Clothing/face topology and facial expression range remain limited by the existing source. Physical Android performance and animation contact must still be verified in the actual game.
