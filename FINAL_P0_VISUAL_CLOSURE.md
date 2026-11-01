**DOMİNO ONLİNE — FINAL P0 VISUAL CLOSURE**

2026-10-06. Project: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline`. **NOT READY FOR CHECKPOINT**. Nothing staged or committed.

1. **Starting HEAD.** `20a9c70644359365b1f4ef844046a0ede4cab3ca` (`20a9c70`, docs: complete v2 technical integration). HEAD, index SHA and staged diff remain unchanged.

2. **Recovered worktree.** Previous FinalMax visual edits and untracked sources were retained. A=valid current visual work, B=temporary diagnostics/bytecode, C=preexisting validated work, D=none unexpected. Phase 0 commands and classification: [recovered_worktree.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/recovered_worktree.json>). Snapshot preceded engine launch: 1,075 project files, 482 protected art files, 2,543 historical Saved files with an external verified backup.

3. **Seat1 face.** Root causes were golden atlas cast, high specular/normal response, painted dense eyebrows and tense medial brow. Cooler atlas, .16 specular, packed matte roughness, .10 normal strength, narrow softened fibres and bounded brow/jaw relaxation improve the skin. The final face still reads stern/mannequin-like and brows remain oversized; P0 naturalism is not closed.

4. **Seat1 hair.** A rigid shell and separately shaded skin-colour root lip caused helmet/headband appearance. Scalp-projected opaque geometry, 14 tapered clumps, varied edge and removed root-colour blending eliminate the pale forehead band. The large smooth helmet silhouette remains obvious in 01/04; P0 remains.

5. **Seat2 face/scalp.** Crown vertex-alpha beige override and inherited painted scalp produced the hard pale cap seam. Continuous scalp atlas and head-alpha cleanup remove that pale crown boundary. Stable eyes remain subdued; two dark neck marks persist and are documented rather than called fixed.

6. **Seat2 hair.** 8 fitted opaque clumps follow temples/sides/rear. The pale top lip is gone; the dark temporal boundary still resembles a pasted strip in 02/05. Further hairline authoring is needed.

7. **Seat3 face.** The artificial zigzag was painted in a known UV1 strip; the pale band came from crown alpha. Restored pre-wrinkle strip plus restrained curved age variation and consistent scalp remove both artifacts. Grey beard avoids the first cyan cast but remains cool; expression/brows are still artificial.

8. **Seat3 cap/hair.** Skull-projected 15.49 cm cap replaces the 18.8 cm source cap, hem clearance .10 cm, front crown flattening, 1.3 cm peak closed at 1 mm thickness. Temple hair is fitted under it and no obvious air gap is seen. The peak remains visually too flush and the cap reads skullcap/beanie, so flat-cap quality is not closed.

9. **Blender character changes.** Only isolated FinalP0 Closure derivatives were generated. Six editable blends, six clean mesh-only FBX exports and six PNG texture sources; source rest rig 101 bones, body weights and eye geometry/UV are unchanged. No clips, skeleton, clothes, background patrons or levels were authored by this task. [character_source_audit.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/Characters/character_source_audit.json>)

10. **Skin material system.** Seven new main-only material parents isolate this work from background parents. Three 1024 px albedos;512 px skin response; .16 skin specular, .10 normal strength and roughly .64–.76 authored roughness. No heavy subsurface, Groom or translucent skin. Head alpha reset is restricted above 151.8 cm to retain the neck region.

11. **Hair material system.** Five opaque slots are preserved. Hair uses one 256 px packed response, restrained .14 specular and vertex tonal variation; the skin-colour root sample/blend is removed. Elder cap uses cloth roughness .88 through vertex A, in the same named hair slot. No transparency or extra hair section.

12. **Eyes.** Original stable geometry, UV centers and pupil footprint remain.512 px iris texture is modestly lifted; roughness .26/specular .34. No floating pupils or blank white eyes in 11. Dark catchlights and limited lifeliness remain a visual limitation.

13. **Character identities.** Young dark hair/teal clothing, Mature bald crown/moustache/cream clothing and Elder grey beard/cap and retained pale clothing remain distinct. Existing posture and clothes are retained. Shared facial template similarity remains visible.

14. **Animation compatibility.** Real public runtime observation covers the three identity Idle clips and confirmed PlayDomino on seated meshes. Natural 28-tile shuffle/result/redeal is verified. The shared Shuffle clip also ran as an explicitly labelled transient component preview on all three main meshes, then restored to identity idle. Original five clip and skeleton SHA values are unchanged; finite head/hand poses and native screenshots show no detachment/explosion. [shuffle_component_validation.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/shuffle_component_validation.json>)

15. **LOD compatibility.** Both native LODs have five matching opaque slots. Forced LOD1 initially exposed skin triangles through hair/cap; accessory surfaces were retained and refit to the simplified head at .14 cm. UE5.8 shared LODSettings was overriding the custom source, so only the three mesh references were cleared before ImportLOD. Shared settings asset is unchanged. Final forced captures and native render counts are authoritative; Final forced portraits show no obvious skin triangles piercing the hair/cap. Hard temple strips and minor cap-edge/shading remain in the self-critique. [lod_native_validation.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/lod_native_validation.json>)

16. **Tea root cause.** Old liquid was an opaque insert with poor wall/bottom fit. First new DefaultLit translucent attempt became nearly black under this room's Rect lighting and absent environment reflection. Fresh 12/13 established the failure before correction; the first images/report are preserved underIteration 1.

17. **Glass material result.** One-sided DefaultLit forward translucency, vertex thickness plus Fresnel opacity .0298–.366, roughness .055, no refraction/scene reads/HQ reflection. Bounded authored ambient and one analytic light lobe make rim/wall/base visible. It is clear rather than milky or visibly glowing, but is an affordable authored approximation.

18. **Tea material result.** Amber depth gradient, body opacity .7344–.91, top .9004–.985, roughness sides/top .16/.065 and a wet meniscus/glint now read as tea. Sub-unit emissive input supplies authored ambient/reflection, not room light.12 has a broad slightly creamy top highlight;13 still transmits ornament too sharply. Those remaining material limitations prevent claiming complete liquid realism.

19. **Glass/liquid Blender geometry.** Closed 1 mm glass wall and 3 mm bottom, .25 mm continuous wall clearance and .55 mm bottom clearance. Fill center 5.34 cm, edge 5.40 cm creates .60 mm meniscus.3 named slots; actual sections Brass→Tea→Glass in both LODs.4,080/2,448 triangles, +160/+96 (+4.1%) over prior; no obvious clipping/z-fighting in final native views.

20. **Tea at gameplay distance.** Final Classic and Immersive use shipped camera composition; tea's amber fill and rim are visible but small. Background placement is inspected separately. Macro improvement is material, while full physical reflections/transmission are not claimed.

21. **Distant pip root cause.** Pips/divider are geometry with constant-color ink, so texture mips/filtering were not the failure. Dense sixes' subpixel row gaps and oblique pixel coverage were limiting. Raw desktop AA/screen settings were inspected without global changes. Geometry measurements use the two projected local-axis diameters, not a true ellipse singular-value minor axis.

22. **Domino Blender changes.** Reproducible 24-sided/92-triangle disc retains the previous mesh budget. Sixes now use .58×.70 cm ellipses, .86 cm row pitch and half centers±1.29 cm; other values retain .75 cm marks and previous centers. Six dark area +62.4% over .50 circle; gap .28 cm, divider clearance .03 cm, outer margin .06 cm. Tile dimensions, board layout, logical values, V1 geometry and camera source are unchanged.

23. **Domino materials/mips.** Opaque unlit pip ink .0007 linear, ivory roughness .90/specular .055/detail strength 0; selected tone remains recognizable. Relevant parent texture/group/mip/filter settings were read: no sampled pip/divider texture, so no texture sharpening or global expensive filter fix was introduced. [material_sampling_audit.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/Domino/material_sampling_audit.json>)

24. **Near pips.** 1280×600 capture 16 shows legible HUD owner tiles and countable physical rack pips; oblique rack aliasing remains visible. Its close inspection camera is explicitly diagnostic and does not alter shipped composition.

25. **Mid pips.** 1280×600 capture 17 shows distinct board marks and divider in an inspection view; local hand spacing, selection/deselection, touch placement and illegal-tile rejection pass. Product-camera evidence is 18/19.

26. **Far pips.** Final 1280×600 immersive view uses unchanged shipped camera. Marks materially darken/enlarge, but dense far rows still require effort and robust phone recognition is not established. Snapshot has 20 board tiles; minimum measured local-axis span 1.690 px. Orientation/chain differences mean this is not a controlled before/after metric.

27. **Long board.** Real runtime reached 25 tiles across 5 completed hands; 15+ and 20+ turns/chain path/separation and target mapping pass. Classic 19 is substantially easier to count than oblique 18. 25 tiles were observed naturally in the final regression. No fabricated board was injected. The two views show different natural board states; far rotated sixes remain the visual limit.

28. **Android performance impact.** Native render triangles LOD0/LOD1: Elder 34,821/16,085; Mature 33,809/15,073; Young 34,421/15,685; five sections each. Native LOD0/LOD1 deltas versus the recovered baseline: Elder +308/+1591; Mature +304/+1001; Young -300/+1103. DCC opaque hair LOD0 triangles (delta): Young 1,684 (-300); Mature 1,072 (+304); Elder 1,072 (+304); Elder cap separately 816 plus 196 contact-peak triangles = 1,012 total. Deliberate LOD1 remains under 17 k. Hair is opaque, no Groom. Tea adds one translucent section and up to roughly 3 overlapping fill/wall layers, 0 texture/scene reads, plus analytic-lobe ALU. Pip triangle delta 0. This is an audited budget, not Android GPU/FPS/memory/thermal validation; device profiling remains unverified.

29. **Gameplay regression.** PASS: ordinary VS COMPUTER initial 28-tile shuffle/deal, own-hand select/deselect, direct left/right/both table targets, both side choices, duplicate/illegal taps, bot turns, natural PASS/30 s timer, stale-target rejection, hand end/result preservation, losing-side shuffler and redeal. Authority/rules/scoring/network/bots/destination/result/HUD/menu source remain unchanged relative to recovery.

30. **Three-hand runtime.** PASS: 5 consecutive completed hands, 31 accepted human placements, maximum 25 board tiles, 219.12 s final regression, three menu reentries and 0 failures. Original public game events/own hand only; no time acceleration or board/remote-hand injection. [runtime_validation.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/runtime_validation.json>)

31. **V1 regression.** PASS: separate rendered `/Game/Maps/GAME` test at 1280×600, 1 passed/0 failed. V1 map SHA remains unchanged; V1 pip branch and camera source are unchanged. The initial 1600×900 startup stayed around 9 FPS before tests and was retained under V1 Startup 1600 x900; the same test passed at the phone-sized viewport without quality changes.

32. **Build.** PASS: `DominonlineEditor Win64 Development`, Result:Succeeded, 15.54 s final source build. Existing nonpreferred VisualStudio 14.51 toolchain warning is retained in build.log; no failed build is accepted.

33. **Automation.** Exact final count: 69 PASSED / 0 FAILED / 0 test WARNINGS. No mirror tests were added. Existing UE experimental Python ToolsetDefinition/PythonTestRunner startup diagnostics are retained in the logs and are separate from automation test warnings. [index.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/Automation/index.json>)

34. **Fresh captures.** All 19 required PNGs exist, unique SHA values and post-final-import timestamps;16–19 are 1280×600,01–15 are 1600×900. Additional forced LOD1, ShuffleCompatibility, background tea and placement/result evidence are retained. [evidence_summary.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/evidence_summary.json>)

35. **Visual self-critique.** Every final required capture was viewed individually. Young helmet form and brow painting remain; Mature pale crown seam is gone but hard dark hairline/neck marks remain; Elder headband/zigzag is gone but cap form and temple strips remain. Tea/glass visibly improve with the noted top/body transmission limitations. Near/mid and Classic chain are readable; robust oblique far phone readability is not proven. Tests do not close these P0 s. [visual_self_critique.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/visual_self_critique.json>)

36. **Corrective iteration.** One focused native corrective art iteration followed the first failed renders: removed pale hair root colour blend, restored neck-mask region, softened/narrowed brows, closed cap peak/cloth response, compensated underlit tea/glass and enlarged dense sixes. LOD integration repair and capture-tool camera restore/look fixes followed during validation. First attempts/errors are retained; no open-ended general redesign was performed.

37. **Remaining P0/P1.** P0: Young helmet silhouette; broad artificial brows/tense template faces; Mature/Elder pasted temple hair and weak flat-cap silhouette; reliable far rotated sixes on a phone. Tea's creamy broad top glint/sharp ornament transmission remains a realism gap. P1: dark neck marks, cool beard/subdued eye highlight, possible minor LOD scalp/edge shading, stale preexisting HUD portraits and unmeasured Android GPU cost.

38. **Git diff check.** PASS: git diff --check return 0. HEAD/index/staged-diff unchanged; no stage, commit, clean or original deletion. Final commands are retained inpass_delta.json.

39. **Exact changed tracked files.** Current-task tracked delta (distinguished from all retained previous edits):

    - [BLENDER_PIPELINE.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/BLENDER_PIPELINE.md>)
    - [MI_V2_DominoIvory.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Materials/Instances/MI_V2_DominoIvory.uasset>)
    - [MI_V2_DominoSelected.uasset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Content/Art/V2/Materials/Instances/MI_V2_DominoSelected.uasset>)
    - [ROADMAP.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ROADMAP.md>)
    - [Domino3DPrototype.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/Domino3DPrototype.cpp>)

40. **Exact generated Blender assets.** Generated/exported source paths:

    - [SK_V2_Seated_Elder.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/SK_V2_Seated_Elder.fbx>)
    - [SK_V2_Seated_Elder_LOD1.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/SK_V2_Seated_Elder_LOD1.fbx>)
    - [SK_V2_Seated_Mature.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/SK_V2_Seated_Mature.fbx>)
    - [SK_V2_Seated_Mature_LOD1.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/SK_V2_Seated_Mature_LOD1.fbx>)
    - [SK_V2_Seated_Young.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/SK_V2_Seated_Young.fbx>)
    - [SK_V2_Seated_Young_LOD1.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/SK_V2_Seated_Young_LOD1.fbx>)
    - [T_P0_Elder_Skin.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/T_P0_Elder_Skin.png>)
    - [T_P0_Eyes.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/T_P0_Eyes.png>)
    - [T_P0_HairResponse.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/T_P0_HairResponse.png>)
    - [T_P0_Mature_Skin.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/T_P0_Mature_Skin.png>)
    - [T_P0_SkinResponse.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/T_P0_SkinResponse.png>)
    - [T_P0_Young_Skin.png](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/T_P0_Young_Skin.png>)
    - [final_p0_character_manifest.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/Characters/FinalP0Closure/final_p0_character_manifest.json>)
    - [SM_V2_ReadablePipDisc.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/FinalP0Closure/Domino/SM_V2_ReadablePipDisc.fbx>)
    - [manifest.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/FinalP0Closure/Domino/manifest.json>)
    - [SM_Ref_ArmuduTea.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/FinalP0Closure/Tea/SM_Ref_ArmuduTea.fbx>)
    - [SM_Ref_ArmuduTea_LOD1.fbx](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/FinalP0Closure/Tea/SM_Ref_ArmuduTea_LOD1.fbx>)
    - [manifest.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Exports/FinalP0Closure/Tea/manifest.json>)
    - [SK_V2_Seated_Elder.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/FinalP0Closure/SK_V2_Seated_Elder.blend>)
    - [SK_V2_Seated_Elder_LOD1.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/FinalP0Closure/SK_V2_Seated_Elder_LOD1.blend>)
    - [SK_V2_Seated_Mature.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/FinalP0Closure/SK_V2_Seated_Mature.blend>)
    - [SK_V2_Seated_Mature_LOD1.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/FinalP0Closure/SK_V2_Seated_Mature_LOD1.blend>)
    - [SK_V2_Seated_Young.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/FinalP0Closure/SK_V2_Seated_Young.blend>)
    - [SK_V2_Seated_Young_LOD1.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/Characters/FinalP0Closure/SK_V2_Seated_Young_LOD1.blend>)
    - [SM_V2_ReadablePipDisc.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/FinalP0Closure/Domino/SM_V2_ReadablePipDisc.blend>)
    - [SM_Ref_ArmuduTea.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/FinalP0Closure/Tea/SM_Ref_ArmuduTea.blend>)
    - [SM_Ref_ArmuduTea_LOD1.blend](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Working/FinalP0Closure/Tea/SM_Ref_ArmuduTea_LOD1.blend>)

   Source/import scripts:

    - [create_final_p0_characters.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/create_final_p0_characters.py>)
    - [create_final_p0_readability.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/create_final_p0_readability.py>)
    - [create_final_p0_tea.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/create_final_p0_tea.py>)
    - [import_final_p0_characters.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_final_p0_characters.py>)
    - [import_final_p0_readability.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_final_p0_readability.py>)
    - [import_final_p0_tea.py](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/ArtSource/Blender/Scripts/import_final_p0_tea.py>)

41. **Exact imported Unreal assets.** Object/package inventories and SHA records: [FINAL_P0_VISUAL_FILES.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/FINAL_P0_VISUAL_FILES.json>). Exactly these object paths:

    - `/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Elder.SK_V2_Seated_Elder`
    - `/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Mature.SK_V2_Seated_Mature`
    - `/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Young.SK_V2_Seated_Young`
    - `/Game/Art/V2/Domino/SM_V2_ReadablePipDisc.SM_V2_ReadablePipDisc`
    - `/Game/Art/V2/FinalP0Closure/Characters/Materials/M_P0_Elder_Hair.M_P0_Elder_Hair`
    - `/Game/Art/V2/FinalP0Closure/Characters/Materials/M_P0_Elder_Skin.M_P0_Elder_Skin`
    - `/Game/Art/V2/FinalP0Closure/Characters/Materials/M_P0_Eyes.M_P0_Eyes`
    - `/Game/Art/V2/FinalP0Closure/Characters/Materials/M_P0_Mature_Hair.M_P0_Mature_Hair`
    - `/Game/Art/V2/FinalP0Closure/Characters/Materials/M_P0_Mature_Skin.M_P0_Mature_Skin`
    - `/Game/Art/V2/FinalP0Closure/Characters/Materials/M_P0_Young_Hair.M_P0_Young_Hair`
    - `/Game/Art/V2/FinalP0Closure/Characters/Materials/M_P0_Young_Skin.M_P0_Young_Skin`
    - `/Game/Art/V2/FinalP0Closure/Characters/Textures/T_P0_Elder_Skin.T_P0_Elder_Skin`
    - `/Game/Art/V2/FinalP0Closure/Characters/Textures/T_P0_Eyes.T_P0_Eyes`
    - `/Game/Art/V2/FinalP0Closure/Characters/Textures/T_P0_HairResponse.T_P0_HairResponse`
    - `/Game/Art/V2/FinalP0Closure/Characters/Textures/T_P0_Mature_Skin.T_P0_Mature_Skin`
    - `/Game/Art/V2/FinalP0Closure/Characters/Textures/T_P0_SkinResponse.T_P0_SkinResponse`
    - `/Game/Art/V2/FinalP0Closure/Characters/Textures/T_P0_Young_Skin.T_P0_Young_Skin`
    - `/Game/Art/V2/Materials/Instances/MI_V2_DominoIvory.MI_V2_DominoIvory`
    - `/Game/Art/V2/Materials/Instances/MI_V2_DominoSelected.MI_V2_DominoSelected`
    - `/Game/Art/V2/Materials/M_V2_PipInk.M_V2_PipInk`
    - `/Game/Art/V2/ReferencePolish/Materials/M_Ref_AmberTea.M_Ref_AmberTea`
    - `/Game/Art/V2/ReferencePolish/Materials/M_Ref_Glass.M_Ref_Glass`
    - `/Game/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.SM_Ref_ArmuduTea`

42. **Protected/untracked paths.** All 878 retained untracked paths are enumerated exactly in the file manifest, including valid previous visual work and diagnostic bytecode.482 original protected art hashes and 2,543 historical Saved hashes pass; 23 historical Saved files restored from the pre-engine backup. Fab/Polyphoria/c1/c2,47 selected authority files, background source/art, five animation packages, shared skeleton/parents, V1 map and shared LOD settings remain unchanged relative to recovery. Zero original project deletions. [pass_delta.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Validation/FinalP0Closure/pass_delta.json>)

43. **Checkpoint verdict.** **NOT READY FOR CHECKPOINT.** Technical validation passes and tea/contrast/root-band work materially improve. The final native images still show major face/hair/cap and far phone-readability limitations, so the requested commercial visual bar is not met.
