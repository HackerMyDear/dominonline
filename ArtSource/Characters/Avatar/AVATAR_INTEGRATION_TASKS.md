# Avatar integration tasks (Rodin selfie avatar -> Across seat)

Goal: the Rodin avatar `SK_Avatar` sits in the Across seat and behaves like the other V2 opponents
(textured, seated correctly, idle, plays tiles with a tile in hand, shuffles, mobile-ready, tested).
Enabled with the console variable `dom.AvatarTest 1`; default stays 0 so the shipped game is unchanged.

## Current state (2026-11-21)
- Source: `ArtSource/Characters/Avatar/Rigged/Avatar_Rigged_PBR.fbx` (CC_Base/ActorCore bones, 9 Rodin clips) + 4 PNG textures.
- Import: `import_avatar.py`, then `rename_avatar_anims.py` -> `/Game/Art/V2/Characters/Avatar/` (`SK_Avatar`, `SK_Avatar_Skeleton`,
  `Materials/M_Avatar`, `Textures/T_Avatar_*`, `Animations/A_Avatar_*`).
- Code hook: `Source/Dominonline/DominoCharacterPresentation.cpp` (cvars `dom.AvatarTest`, `dom.AvatarTestZ`, `dom.AvatarTestYaw`,
  helper `IsAvatarMesh`; avatar currently skips PlayDomino/Shuffle because those clips target the opponent skeleton).
- Opponents: `/Game/Art/V2/Characters/MainOpponents/` meshes `SK_V2_Seated_{Young,Mature,Elder}`, skeleton `SKEL_V2_CartoonGameMan`,
  clips `A_V2_Idle_*`, `A_V2_PlayDomino`, `A_V2_Shuffle` (+ any other `A_V2_*` referenced in Source). Opponent bones are also `CC_Base_*`.

## Known bugs
1. `SK_Avatar` material slot `model` is `WorldGridMaterial` (assignment in import_avatar.py did not persist) -> grey in game.
2. `M_Avatar.used_with_skeletal_mesh` is False.
3. Avatar sits ~25 cm too low with `dom.AvatarTestZ 0`; `dom.AvatarTestZ 25` looks right in `Gameplay_1280x720_Seated`.

## Phase 1 - Look and seat
- Fix import_avatar.py: set `used_with_skeletal_mesh` on M_Avatar; assign M_Avatar to the mesh slot so it persists
  (e.g. build a new `SkeletalMaterial` list / use `static_materials` correctly, then save). Re-run import + rename (idempotent).
- Bake the seat offset: avatar default Z offset 25 cm (cvar default 25 or a constant used only for SK_Avatar).
- Accept: in a `-game` render with `dom.AvatarTest 1` the Across avatar shows skin/shirt/trousers colours, sits like the others, faces the table.

## Phase 2 - Game animations
- Preferred: make the avatar use the opponent animations. Try re-importing SK_Avatar onto `SKEL_V2_CartoonGameMan` (same CC_Base names)
  if the hierarchy is compatible; otherwise create IK Rigs + an IK Retargeter and batch-retarget every `A_V2_*` clip the code uses
  into `/Game/Art/V2/Characters/Avatar/Animations/` (`A_Avatar_V2_*`).
- Remove the `IsAvatarMesh` skips in TriggerConfirmedTilePlay / TriggerShuffleReaction; avatar idles with the seated opponent idle,
  plays a tile with the tile attached to `CC_Base_R_Hand`, shuffles.
- Accept: render shows a natural seated idle; `Dominonline.CharacterPresentation.ConfirmedTile` style behaviour works for the avatar;
  no "incompatible skeleton" warnings in the log.

## Phase 3 - Mobile, tests, regression
- Textures: Android max size 1024 (LODGroup/MaxTextureSize), keep PC at 2048. Add 2 LODs to SK_Avatar (~50% / ~25%).
- Add automation test `Dominonline.CharacterPresentation.AvatarAssets` (assets load, material is M_Avatar and skeletal-usable,
  required clips exist and match the mesh skeleton, `dom.AvatarTest` default 0).
- Accept: new test passes; `tools/validate_master108_theme.ps1 -Suite Regression` passes; Master10 visual run with `dom.AvatarTest 1` gives 45 screenshots.

## Rules for every phase
- Do not commit, push, package, or touch Android devices. Do not edit unrelated files; other uncommitted changes in the tree (Venues, Config) are not ours.
- Run Unreal workflows one at a time (never two editors). HDD project: builds use the no-UBA command below.
- Codex: `codex exec -m gpt-6.1-terra -s danger-full-access` (the config default model fails with a ChatGPT account). A fresh `codex exec` per task.
  The user allows Codex to use everything it has: Blender (mesh/rig/LOD/weight fixes), Unreal, its skills and MCP connections.
  Still forbidden for Codex too: commit/push, packaging, Android devices, deleting or rewriting files outside this task.

## Commands (PowerShell)
Build editor:
`& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" DominonlineEditor Win64 Development "-Project=D:\Games\Unreal Projects\Dominonline\Dominonline.uproject" -WaitMutex -NoXGE -NoUBA -MaxParallelActions=2`
(if cl.exe stalls, first read `Intermediate\Build\Win64\x64\DominonlineEditor\Development\UnrealEd\SharedPCH*.pch` once sequentially.)

Python in Unreal (use forward slashes in -script):
`& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' 'D:\Games\Unreal Projects\Dominonline\Dominonline.uproject' -run=pythonscript -script="D:/.../script.py" -unattended -nosound -nop4 -nosplash`
Logs: `Saved\Logs\Dominonline.log`. Commandlets need `AssetRegistry.scan_paths_synchronous([...], True)` before looking assets up.

Render screenshots (45 PNGs, ~3 min; the Across seat is in `Gameplay_1280x720_Seated.png`, crop x480-800 y160-360):
start `UnrealEditor.exe` with
`"<proj>\Dominonline.uproject" /Game/Maps/CafeGameplay_V2 -game -d3d11 -Windowed -ForceRes -ResX=1280 -ResY=720 -RenderOffscreen -NoShaderWorker -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -DominoNetworkFixture -Master100Visual -Master100Screens="<dir>" -ExecCmds="dom.AvatarTest 1, Automation RunTests ^Dominonline.Master10.Visual.Runtime$" -TestExit="Automation Test Queue Empty" -ReportExportPath="<run>\Automation" -abslog="<run>\unreal.log"`
Tests: `tools/run_automation_filter.ps1 -Filter '<tests>'`.
