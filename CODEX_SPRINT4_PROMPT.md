# Codex Sprint 4 — first Google Play beta (task queue)

Owner model (2026-11-01): **Claude and Codex both write code, split by files; Claude also audits, decides and accepts.**
Codex works this queue in order and writes one report per task. Claude reviews each report, diff and render before the next task counts as done.
Run Sprint 3 (`CODEX_SPRINT3_PROMPT.md`, A4 + U13) first if it has not been run; Sprint 4 starts after it.

Prompt to paste into Codex:

```
Dominonline (UE 5.8, C++). Claude and you both write code; Claude also audits and accepts or rejects your work.
Stay inside the files named per task. Claude is working on other files in parallel.
Start from the latest commit. Read AUDIT_2026-11-01_POST_SPRINT.md (sections 6–6.5) and GOOGLE_PLAY_BETA_CHECKLIST.md.

SHARED RULES (unchanged)
- Never render or launch Unreal while cl.exe / UnrealBuildTool runs; one Unreal process at a time.
- No git reset / checkout -- / clean / stash, no force push, no file deletion, no commits.
- No remote Worker, real Supabase, Play Console, billing or real Coin/XP changes. Do not create a keystore and
  never write a password into any file.
- Red-first: add or extend the test, show it failing, then fix. No PASS without a log line or image.
- Physical phone checks are written as "HƏLƏ YOXLANMAYIB".

TASK 0 — Sprint 3 (A4 seated portrait chain fit + U13 partner panel), if not done yet: CODEX_SPRINT3_PROMPT.md.

TASK 1 — U10: one panel scale for menu sheets
Portrait account sheet ("HESAB", Menu_540x960_Account.png) draws its title and GERİ much larger than the menu sheets
(Menu_540x960_PlayModes.png, OnlineRooms, Settings), so GERİ looks like two different buttons.
Decision (Claude): the menu sheet is the reference. Bring the account/utility sheet header to the same title size and
GERİ size/font (BrandText 19, 120x96 min box in portrait) without shrinking its action buttons below a 44 px touch target.
Files: DominonlineAccountWidget.cpp (UpdateResponsiveLayout, utility header). Do not touch DominoCafeMenu.cpp.
Accept: in a fresh `tools/validate_master102_ux.ps1 -Capture`, the title cap height and the GERİ box differ by
≤ 2 px between Menu_540x960_Account and Menu_540x960_PlayModes, and the same at 1280x720. Add a test that
measures both headers' geometry.

TASK 2 — render coverage for the account deletion confirm screen
The in-game deletion flow (Account → HESABI SİL → HESABI HƏMİŞƏLİK SİL) has unit tests but no render.
Add a capture of the confirm screen to the Master10_2 capture set (or GAME002B) at 540x960 and 1280x720, using the
local fixture only (no network). Assert: warning text not clipped, destructive button visible and enabled, GERİ returns
to the HESAB sheet, Escape/Android back closes it. Update the expected screenshot count in validate_master102_ux.ps1.
Files (approved by Claude 2026-11-02): DominoAndroidHotfixVisualTest.cpp (capture) and DominonlineAccountWidget.cpp
(GERİ / Android back fix for the confirm screen), plus validate_master102_ux.ps1. Red test first for the back behaviour.

TASK 3 — Android Shipping beta package (AAB), unsigned
New script tools/package_android_beta.ps1 modelled on tools/prepare_master9_android.ps1:
- Shipping, ASTC, arm64, -distribution, AAB (bEnableBundle via command-line ini override, not by editing
  AndroidEngine.ini), package com.poslandika.dominonline, versionName 1.0.0-beta.1, versionCode from StoreVersion.
- Signing: read keystore path/alias from environment variables only; if absent, build without the upload key and
  say so in the summary. Never prompt for or store a password.
- Preview mode by default (prints command); -Execute runs it into a fresh Saved/Beta/<timestamp> folder.
Note (2026-11-02): Android now points at the production Supabase project and the production Worker
(commit a32d4d6). Claude owns DominoOnlineEndpoint.*, DominonlineAccountServices.cpp and Config/Android/AndroidGame.ini:
do not edit them. Shipping ignores the compiled pins and reads AndroidGame.ini Environment=Staging, which empties the
account config in Shipping. Report in the summary whether the Shipping AAB reaches the login screen with a valid
account config (log line "account readiness"); if it does not, stop at the report and Claude fixes it.
FIXED by Claude 2026-11-02 (evening): every Android build now uses the compiled production pins
(account config and Worker), and 34 test files are wrapped in WITH_DEV_AUTOMATION_TESTS; Android Shipping
arm64 compiles (Build.bat ... Shipping: Succeeded). What is left is packaging/signing with the owner's keystore.
Run it once with -Execute (no keystore). Accept: Shipping compiles, an .aab is produced, `bundletool dump manifest`
shows the package, versionName, targetSdk 36, debuggable absent/false, and the DominoDevQA module is not in the
Shipping binary (show the check). Record size and the build log path.

TASK 4 — report
Write CODEX_SPRINT4_REPORT.md: per task what changed (files), test logs with counts, before/after images, open issues,
and "HƏLƏ YOXLANMAYIB" for anything that needs the phone, the keystore or the Supabase dashboard.
```

## Owner-only (not for Codex)

- DONE 2026-11-02 (production): redirect `com.poslandika.dominonline.auth://oauth/callback/**` added; account
  deletion, Google profile and leaderboard migrations applied. See PRODUCTION_SWITCH_2026-11-02.md.
- Create the upload keystore; fill and publish `Web/privacy` and `Web/account-deletion`.
- Play Console: app, data safety, content rating, closed test with 12 testers / 14 days.
- Phone check of the Shipping AAB build (sounds, vibration, back key, small HUD text, deletion end-to-end).
