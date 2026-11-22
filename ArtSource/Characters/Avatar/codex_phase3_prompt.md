You are working in the Unreal 5.8 project at D:\Games\Unreal Projects\Dominonline (Windows, PowerShell).
First read ArtSource/Characters/Avatar/AVATAR_INTEGRATION_TASKS.md fully (rules + commands). Phases 1-2 are done.
Do Phase 3 (parts A, B, C below). Do NOT commit/push/package/touch Android devices. Only one Unreal process at a time.
Do not touch unrelated files (Venues, Config/Android/AndroidEngine.ini, DominoVenues*, Dominonline.cpp, DominoSaveMigration* are someone else's work).
Do not delete or weaken existing tests. Write files as UTF-8 WITHOUT BOM. Keep code edits small and in the existing style.

Code: Source/Dominonline/DominoCharacterPresentation.cpp (cvars dom.AvatarTest / dom.AvatarTestZ / dom.AvatarTestYaw,
IsAvatarMesh, ApplyRoleStyle sets avatar scale 1 at ~line 529, tick at ~line 455-462 applies -98 + AvatarZ offset).
Tests: Source/Dominonline/DominoCharacterPresentationTest.cpp. Assets: /Game/Art/V2/Characters/Avatar/ (SK_Avatar, SK_Avatar_Skeleton,
Materials/M_Avatar, Textures/T_Avatar_{BaseColor,Normal,Roughness,Metallic}, Animations/A_Avatar_V2_{Idle_Mature,PlayDomino,Shuffle},
Retarget/{IK_Avatar,IK_V2_Opponent,RTG_V2_To_Avatar}; script ArtSource/Characters/Avatar/retarget_avatar_anims.py).

## A. Proportions (avatar only; other seats and the dom.AvatarTest 0 look must stay identical)
Measured on Gameplay_1280x720_Seated.png (full-frame pixel coords, 1280x720):
- Shipped Mature opponent (dom.AvatarTest 0): top of head y~200, chin y~285, shoulders y~300 spanning roughly x585-710, hands rest on table near y~345.
  Reference image: Saved/AvatarP3Verify/Base0/Screens/Gameplay_1280x720_Seated.png
- Avatar (dom.AvatarTest 1, Phase 2): top of head y~160 (touches the "Ortaq / 7 Kompüter" seat label whose bottom is y~165), chin y~240,
  much broader shoulders, arms stretched out. Reference: Saved/AvatarP2Verify/Screens/Gameplay_1280x720_Seated.png
Goal: avatar head top at y 195-205 and overall size close to the Mature opponent (head height ~80-90 px), still sitting on the chair
(hips on seat, not floating or sinking into it), hands near the table. Implement as avatar-only constants in code
(e.g. avatar mesh relative scale ~0.88-0.92 plus a Z offset compensation, applied where IsAvatarMesh is true; keep the
dom.AvatarTestZ / dom.AvatarTestYaw cvars as extra tweaks on top with default 0). Make sure the scale is restored to the normal
value if the Across seat switches back to the Mature mesh. Also the side views (Gameplay_*_LeftSeat / RightSeat) showed the avatar's head
tilted slightly back: fix only if a simple retarget setting (e.g. head/neck chain settings in RTG_V2_To_Avatar, then re-run the batch
retarget via retarget_avatar_anims.py) or a small idle-clip fix does it; otherwise leave it and say so.
Iterate with renders (command in the tasks file; use dom.AvatarTest 1; output under Saved/AvatarP3Verify/Codex_<n>/) and inspect
crop x480-800 y160-360 plus a wider crop x380-900 y0-400. Max ~4 renders.

## B. Mobile
- T_Avatar_*: Android max size 1024, PC stays 2048. Preferred: put the 4 textures in an unused project texture LOD group
  (e.g. TEXTUREGROUP_Project01 — grep Source/Config/Content scripts to verify it is unused) and add Android MaxLODSize=1024 for that group
  in Config/DefaultDeviceProfiles.ini (base `[Android DeviceProfile]` section) while Windows keeps 2048. Any equivalent per-platform
  approach is fine if verifiable. Do not touch textures other than T_Avatar_*.
- SK_Avatar: 2 extra LODs (LOD1 ~50% triangles, LOD2 ~25%) via Unreal Python (skeletal mesh reduction / LOD settings), save the asset.
  Put the asset scripting in a new script ArtSource/Characters/Avatar/avatar_mobile_setup.py (idempotent) and run it with UnrealEditor-Cmd.
- M_Avatar must compile for mobile (ES3_1 / Android): check it uses no unsupported nodes, has used_with_skeletal_mesh, and compiles
  for the ES3_1 shader platform (e.g. via a short -game -FeatureLevelES31 render with dom.AvatarTest 1, checking the log for
  material compile errors / default-material fallback for M_Avatar).

## C. Test
Add IMPLEMENT_SIMPLE_AUTOMATION_TEST Dominonline.CharacterPresentation.AvatarAssets (EditorContext|ProductFilter like the
neighbouring tests) to DominoCharacterPresentationTest.cpp checking: SK_Avatar loads; its slot material is M_Avatar (not WorldGridMaterial)
and M_Avatar has bUsedWithSkeletalMesh; A_Avatar_V2_{Idle_Mature,PlayDomino,Shuffle} load and their skeleton == SK_Avatar's skeleton;
SK_Avatar LOD count >= 3; the four T_Avatar_* textures use the mobile-capped LOD group (if part B used one); dom.AvatarTest default value is 0
(use the cvar's default, not its current value, since renders set it to 1).

## Build / verify (you must do this)
Build with the no-UBA command from the tasks file. Run tests:
`powershell -File tools/run_automation_filter.ps1 -Filter 'StartsWith:Dominonline.CharacterPresentation' -Name AvatarP3`
All must pass. Then do a final dom.AvatarTest 1 render (45 PNGs).
At the end print a short report: files changed, chosen scale/offset, LOD triangle counts, texture approach, head-tilt result,
test results, final render folder.
