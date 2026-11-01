# Codex Sprint 3 — portrait gameplay framing (A4 + U13)

Prompt to paste into Codex (2026-11-01). Context: `AUDIT_2026-11-01_POST_SPRINT.md` sections 6 and 6.3.

```
Dominonline (UE 5.8, C++). PARALLEL_VISUAL_SPRINT.md file boundaries and shared rules apply:
- Never render or launch Unreal while a build (cl.exe / UnrealBuildTool) is running; Unreal processes run one at a time.
- No git reset / checkout -- / clean / stash, no force push, no file deletion, no commits.
- No remote Worker / Supabase / billing / real Coin-XP changes.

Claude is working IN PARALLEL on the menu P2s (U8 Pass button, U9 play-mode cards, U10 GERİ buttons,
U12 online room list). Do NOT edit: DominoPrototypeHUDWidget.cpp, DominoCafeMenu.cpp, DominoMainMenuWidget.*,
DominonlineAccountWidget.cpp, DominoTextCatalog.inl, DominoMaster102Test.cpp.
Your files: Domino3DPrototype.*, DominoViewRig.*, DominoVisual3D*Test.cpp and — for U13 only —
the portrait seat panel block of DominoCafeHUD.cpp (SeatPanel positions/sizes, ~lines 115-145, 329-358, 571-572).

TASK A4 — whole chain visible in portrait SEATED view
Sprint 2's A0 "whole chain in viewport" fit only covers the top-down (Table) view. In narrow portrait
seated view the left end of a long chain leaves the screen:
Saved/Master10_2/Rendered-20261101T124322Z-120262d7589b4f60ae0c6c24ed6e3173/Screens/Gameplay_540x960_Seated.png
(720x1070 seated is fine).
1. First extend the WholeChainSafeViewport test to seated portrait 540x960, 540x1070, 720x1070 and show it RED.
2. Then fit the seated portrait camera in ViewRig to the chain AABB, keeping HUD-safe margins
   (top ~230, bottom ~200 design px). Landscape seated composition (A2) must not change — prove it with
   before/after 1280x720 and 854x480 seated renders.

TASK U13 — portrait seat panels are asymmetric
Portrait seat panels: Left (24,168) and Right (512,168) sit at the top, but the Partner panel (Relative 2)
is at (24,262), under Left. Move the partner panel to the top centre, above the opponent shelf / far side of
the table, so the three panels read Left · Partner · Right. Check against your A4 camera: no panel may cover
chain tiles or the partner's hand at 540x960, 540x1070, 720x1070. Panel size stays 188x54 unless text clips.

VERIFY
- Build DominonlineEditor Win64 Development (-MaxParallelActions=4).
- tools/validate_master102_ux.ps1 (39/39) and tools/validate_master108_theme.ps1 -Suite Regression (55/55).
- Your Visual3D tests + the new seated-portrait cases.
- tools/validate_master102_ux.ps1 -Capture, then attach Gameplay_*_Seated / *_Table before/after.

Write the report to VISUAL3D_SPRINT3_REPORT.md: before/after images, test logs with counts,
and mark physical phone checks as "HƏLƏ YOXLANMAYIB".
```
