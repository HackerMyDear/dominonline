Unreal 5.8 project at D:\Games\Unreal Projects\Dominonline (Windows, PowerShell). Read ArtSource/Characters/Avatar/AVATAR_INTEGRATION_TASKS.md (rules + commands) first.
No commit/push/package/Android devices. One Unreal process at a time. Do NOT edit anything under Source/ or Config/ this run.

Task: fix the avatar's head pose only. With dom.AvatarTest 1 the avatar SK_Avatar (Across seat) plays the IK-retargeted idle
/Game/Art/V2/Characters/Avatar/Animations/A_Avatar_V2_Idle_Mature (retargeter Retarget/RTG_V2_To_Avatar, script
ArtSource/Characters/Avatar/retarget_avatar_anims.py). In renders its head is tilted back (chin up) and rolled to its left
compared with the source opponent SK_V2_Seated_Mature playing A_V2_Idle_Mature, which looks straight at the table.
Evidence: Saved/AvatarP3Verify/Codex_3/Screens/Gameplay_1280x720_Seated.png (crop x480-800 y160-360) and
Gameplay_1280x720_LeftSeat.png / RightSeat.png; compare Saved/AvatarP3Verify/Base0/Screens/ (shipped Mature).

Likely causes: the target retarget pose (auto_align_all_bones) or neck/head chain settings (FK rotation mode, chain mapping of
neck/head, or the head chain not mapped). Fix it in retarget_avatar_anims.py (keep it idempotent; e.g. set head/neck chain FK
settings, map neck/head chains, or adjust the target retarget pose for CC_Base_NeckTwist*/CC_Base_Head so the head is level), then
re-run the script via UnrealEditor-Cmd so all three A_Avatar_V2_* clips are regenerated (same names/paths/skeleton).
Measure objectively if you can (e.g. compare head bone world rotation of avatar vs source at a few frames in Python) and
verify with one or two renders (render command in the tasks file, dom.AvatarTest 1, output Saved/AvatarP3Verify/Codex_head_<n>/).
Hands must still reach the table and PlayDomino/Shuffle must still work. If no simple fix works within ~3 renders, revert the
script and clips to the current state (keep a backup of the .uasset files before changing them) and report.
At the end print: what you changed, measured head angles before/after, render folder.
