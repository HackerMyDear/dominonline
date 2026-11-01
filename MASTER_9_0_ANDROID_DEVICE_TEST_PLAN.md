# MASTER 9.0 — Android first-device test plan

Date: 2026-10-19, Asia/Baku. Primary device: **HONOR MAGIC5 PRO**.

**NOT TESTED — physical Android acceptance.** ADB currently lists no connected device. Every physical scenario below starts as NOT TESTED. Use only PASS / FAIL / BLOCKED / NOT TESTED / UNRESOLVED. Windows layout, mouse, NullRHI and loopback results are separate evidence.

## HONOR MAGIC5 PRO baseline

User-supplied hardware: Snapdragon 8 Gen 2, Adreno 740, ARM64, 2848 × 1312 panel, up to 120 Hz. Landscape ratio is 89:41, approximately 2.1707:1 or 19.54:9. Do not assume the active Android surface uses the full panel resolution or runs at 120 Hz.

Before installation, record Settings > About phone: model/variant, **actual Android version, API level and MagicOS version**, security patch and build number. Record RAM, available storage, navigation mode, screen resolution mode, refresh mode, battery saver/Game Manager settings, battery level, brightness, case, charging state and ambient temperature. Vendor properties may show an internal compatibility version; About phone is the MagicOS source of truth.

Read-only collector, from the project root:

```powershell
& './tools/collect_master9_android.ps1'
# With multiple authorized devices:
& './tools/collect_master9_android.ps1' -Serial 'ACTUAL_ADB_SERIAL'
```

The collector saves identity, wm size/density, display modes, battery and thermal diagnostics under `Saved/Master9/HonorDevice-<id>/`. It never installs, builds, changes display settings or rates gameplay PASS. Enable USB debugging and approve this computer on the phone manually. No device was available during preparation.

## Installation and launch — after separate APK authorization

**BLOCKED — APK creation pending separate authorization.** Preview the proposed build without executing it:

```powershell
& './tools/prepare_master9_android.ps1'
```

Planned build: UE 5.8.3, Android ARM64 only, Development, ASTC, Vulkan mobile with OpenGL ES fallback, min API 26 / target and compile API 36, NDK API 26, embedded APK data, distribution disabled. Output archive: `Saved/Master9/AndroidDevelopment/`. The actual APK filename and merged manifest must be read from the future successful build, not assumed from older APKs.

Only after explicit APK authorization, execute the helper's `-ExecuteAuthorizedBuild` switch. That future step includes ordinary Development debug signing; production keystores must remain untouched. No Shipping/AAB/store upload is involved. Existing APKs in this workspace predate MASTER 9 and are not evidence for these changes.

After that authorized build:

1. Save APK SHA-256, file size, engine changelist, source/config snapshot and build log. Inspect the APK with installed Build Tools 36.0.0 `aapt2 dump badging <actual.apk>` and `aapt2 dump xmltree <actual.apk> --file AndroidManifest.xml`. Confirm only arm64-v8a, min/target API, package, network permissions, debuggable Development, cutout metadata and OAuth callback. Inspect split/OBB expectations and embedded data. Signing identity must be the intended test identity.
2. Check existing installed package `com.YourCompany.Dominonline` before an update. Use `adb -s <serial> install -r <actual.apk>` only when retaining that test app's data is intended. If signatures differ, stop; do not automatically uninstall or erase account/session data. Do not install a stale historical APK and describe it as MASTER 9.
3. Launch from the icon. Record cold-start time from launch to first usable menu, first offline match and warm restart. Verify branded launch, Azerbaijani characters, fonts, keyboard opening/closing and Android Back. Keep provider credentials out of screen recordings and public logs.
4. Confirm launch/auth/menu portrait is intentional. Choose landscape gameplay; confirm actual rotation before input, resume and return to portrait menu. Gameplay uses LandscapeSensor, allowing both landscape directions. Rotation must preserve turn, deadline, hand and scoreboard.

## Display, safe areas and touch

Capture menu, online panel, room code form, four-seat lobby, classic/immersive gameplay, settings, hand result, match result and return-to-menu in az/en. Test 1280×720 and 720×1280 layouts in desktop QA; test the actual phone surface separately. Include 2848×1312 and 1312×2848 when actually exposed, plus a 1563×720 approximately equivalent landscape ratio. Never resize the phone through ADB merely to manufacture a native-resolution result.

The existing UI uses USafeZone and ScaleToFit with a 1280×720 landscape design, retaining its proportions. Wide landscape can have side space; do not stretch domino faces. Android cutout handling is enabled and `RoundedEdgeSafeZone=Both` uses the engine's reported rounded-corner insets. On Android 15+ with target API 35+, edge-to-edge rules mean cutout avoidance cannot be assumed from manifest flags alone. See [Android cutout guidance](https://developer.android.com/develop/ui/views/layout/display-cutout).

For **both landscape orientations**, check the pill cutout at the corresponding left/right edge, curved glass, top/bottom corners, gesture navigation and three-button navigation. All buttons, private hand, endpoint targets, turn/score labels and modals must remain visible and reachable. Swipe system bars in/out, invoke Back and open keyboard. Record actual inset/bounds screenshots. Curved-glass touch rejection is OEM behavior: reported rounded corners do not prove edge touch reliability. If controls fall in a distorted/rejected strip, record measured needed inset before adjusting shared code. Do not guess a model-wide fixed notch width.

Run these touch cases with one finger, then with an accidental second finger, on near/central/far hand tiles:

1. Tap selects exactly the intended hand index. Horizontal hand reordering, one-finger camera orbit and two-finger pinch/pan must not submit moves. Double-tap PASS on empty table must obey the existing legal-pass rules.
2. Drag **0|0, 1|5, 2|6, 3|3, 6|6**, plus an asymmetric **0|6**, slowly and quickly. Visit both legal endpoints during one press and release at each end in separate attempts. Verify source tile identity, ordered pip orientation and preview/placed mesh equivalence. Blank 0|0 must remain blank; six pips must remain six distinct marks.
3. The 3D preview must keep the normal placed physical scale. Compare preview and immediately placed tile at the same board pose/camera; world-scale agreement must not be confused with screen-space size changes caused by perspective. No oversized Slate ghost. Check all camera modes and Fit Table/Reset Camera.
4. Release on legal, illegal, outside-table, HUD and ambiguous endpoint areas. Legal release sends exactly one action; invalid release sends none and restores selection appropriately. Rejecting a move must not consume a tile or advance a turn. A stale server revision must show recovery instead of a second optimistic move.
5. Start a drag, then rotate, open settings, press Home, lock screen, pull notifications, lose focus/capture, or receive a new authoritative hand. On return there must be no floating/stuck preview, stale selection, phantom placement, duplicate action or blocked input. Releasing the old finger must not place anything. Then perform a fresh legal drag.
6. Verify minimum 44 logical-unit controls remain usable at actual DPI, including hand overlaps and the distant endpoint. Keep a video with the touch indicator if needed; disable that overlay for timing measurements.

## Offline, presentation and match completion

Play a complete offline match. Verify four seats/team relationship, all seven private tiles, turn indication, PASS, initial 13-point rule, GAME-003 scoring, hand summary, extended target handling, final result and return-to-menu. Start a second match without restarting the app. Preserve the premium café, wooden table, green felt, chairs, existing camera compositions and Azerbaijani localization.

Check actual mobile Vulkan first, then a separate OpenGL ES fallback launch. Record selected RHI and feature level from logs. Inspect ivory/selected faces, adaptive six-pip material, wood, felt, skin/hair, glass/tea transparency and sky/background. Reject missing/checkerboard/black materials, invisible faces, flicker or unreadable pips. Shadows must not cover pips or produce broken table contact. Mobile point-fill light already exists in code; desktop rect lights/Lumen appearance is not proof of its mobile result. Substrate remains inherited: material translation and cook/shader compatibility are **NOT TESTED** until the separately authorized build and device run.

## 30 FPS and 60 FPS measurement profiles

**NOT TESTED — measured device performance.** Opt-in profiles in `Config/DefaultDeviceProfiles.ini`:

- `Android_Dominonline_Magic5Pro_30`: Vulkan Adreno7xx base; medium view/effects/post-process, one 1024 shadow cascade cap, texture/AA quality 2, content scale 1.0, Swappy enabled, `t.MaxFPS=30`.
- `Android_Dominonline_Magic5Pro_60`: identical graphics, `t.MaxFPS=60`. Keeping graphics identical makes the frame-rate/thermal comparison interpretable. No automatic HONOR model match was invented, and Windows profiles are unchanged.

Select the profile at process startup using `-DeviceProfile=<profile>`. After future install, UE reads a Development command-line override from `/sdcard/UnrealGame/Dominonline/UECommandLine.txt` with the current `bUseExternalFilesDir=false`. Verify the actual path/permissions and active profile in logs; newer Android storage policies can prevent the override. If unavailable, use the Development console `dp.Override <profile>` before a fresh warm-up; log the resulting CVars. Do not grant broad storage permissions to force this method. Example file contents for a later 30 FPS device run:

```text
-DeviceProfile=Android_Dominonline_Magic5Pro_30 -ExecCmds="r.SetFramePace 30"
```

For 60, change both occurrences to 60. `r.SetFramePace` is an engine console **command**, not a DeviceProfile CVar; verify its requested/set/current value in the log. Run `r.SetFramePace` without an argument to inspect it. A 120 Hz panel does not imply 120 game FPS. Thirty and sixty divide 120, but MagicOS may select another refresh mode or throttle the app. See [Android frame pacing](https://developer.android.com/games/sdk/frame-pacing/).

Use a separate launch for OpenGL fallback with `-opengl` and confirm that the RHI really changed. The existing Vulkan base-profile name alone is not RHI evidence.

For each profile/RHI under identical conditions:

1. Record actual output/render resolution, profile, screen percentage, dynamic resolution state, RHI, refresh rate, lighting mode and game scenario. Content scale 1.0 is a conservative engine scaling request, **not** a guarantee of 2848×1312 or 720p on this OS. Measure it. Do not lower resolution/texture quality until pips are checked again.
2. Start unplugged with battery saver off, fixed user brightness and stable room temperature; record baseline battery/thermal status. Use a separate controlled charging run if that is a real use case.
3. Warm shaders/assets for 2 minutes. Run the same menu → 7-tile hand → long chain → shuffle → result sequence for **20 minutes**, including online play after staging is authorized. Capture cold-start separately from warm steady-state. Cool the phone back to comparable baseline before changing profile.
4. Record Unreal `stat unit`, `stat fps`, `stat RHI`, `stat memory`; `stat gpu` only if supported. Capture representative CSV with `csvprofile start` / `csvprofile stop` and an Unreal Insights/Perfetto trace where available. Include frame-time median/p95/p99, CPU game/render and GPU times, >50 ms hitch count, draw calls/triangles, texture/streaming pool pressure, peak memory and startup times. `adb shell dumpsys gfxinfo ... framestats` can omit native Vulkan SurfaceView frames; do not use an empty report as PASS.
5. Targets to assess, not measured results: 33.33 ms budget for 30; 16.67 ms for 60. Report percent over budget and sustained rate in minutes 1–5 versus 15–20. Decide quality acceptance from frame-time distribution plus pip/readability and stability; average FPS alone cannot establish PASS.
6. Collect `adb shell dumpsys meminfo com.YourCompany.Dominonline`, `dumpsys thermalservice`, `dumpsys battery` before/after and at five-minute intervals. Battery temperature is not a substitute for GPU/SoC thermal sensors. Record exposed sensors/thermal status, battery delta, throttling and any discomfort/OS overheating prompt. Stop if the phone reports overheating. No 60 FPS promise is made from the chipset specification.

## Wi-Fi, mobile data and Cloudflare WebSocket

**BLOCKED — remote staging not deployed/authorized and client staging pin empty.** Offline/UI testing can proceed after APK authorization. A production connection or a public tunnel is not a substitute for staging.

When secure staging has been separately authorized and a matching Development build prepared:

1. Confirm exact HTTPS/WSS origin, certificate validation, staging issuer/audience, four isolated accounts and no production account rewards. The existing Editor-only cleartext loopback bypass is unavailable on Android. `127.0.0.1` on a phone is the phone, not this PC. No `CF-Connecting-IP` spoofing on remote clients.
2. Home Wi-Fi: login, create/join room, four seats, readiness, full match. Confirm ticket POST followed by 101 WSS upgrade, owner-only hand, increasing revisions, acknowledgments, PASS and consistent final result. Tickets are one-use and header-only; no credential URLs.
3. Disable Wi-Fi in the phone UI and verify traffic uses the carrier (not another Wi-Fi/hotspot or USB reverse route). Repeat on mobile data. Record carrier, connection type and IPv4/IPv6 where known without publishing personal addresses. Test a different Wi-Fi separately. Use the cross-network plan for four independent paths.
4. Switch Wi-Fi→mobile and mobile→Wi-Fi in lobby, own turn, other turn, immediately after release while acknowledgment is pending, hand end and match end. Record socket close, new upgrade, recovery duration, same match/seat and monotonically reconciled revision. Pending action identity must not produce duplicate placement or reward.
5. Interrupt connectivity for 5/15/45 seconds, then restore. Include airplane mode and a Wi-Fi association with no internet. Respect ticket/upgrade rate limits; do not disable them to make recovery pass. Check bounded failure UI after >90 seconds or six failed attempts. Test captive portal/TLS failure as a negative case; never disable certificate verification.

## Background/resume, restart and cleanup

For offline and online separately: Home/recents, screen lock and notifications for **5, 30 and 100 seconds**, during lobby, own turn, pending placement and result. Repeat on Wi-Fi and mobile data. Server deadlines continue while the app is suspended; reconcile the latest authoritative state before enabling play. Confirm gyro neutral reset, keyboard/focus, sound, clear drag state, reconnect banner and working menu.

Distinguish retained-process resume from Android process eviction, swipe-away and force-stop. Existing online reconnect state is memory-bound; automatic old-match recovery after process death is **BLOCKED** until a secure persisted/re-authenticated admission flow is implemented and validated. It is acceptable to return to authenticated menu with a clear explanation; never silently fabricate a recovered seat. LAN reconnect has its own signed proof/session lifetime and no host migration.

After each result or failed connection, return to menu, create a new offline/online match and verify no residual socket, private hand, lobby metadata, pending action, input capture, loading overlay or duplicate widget. Restart the app and check language/orientation preference without restoring stale gameplay commands.

## Logs and evidence record

Keep evidence private and redact bearer/refresh tokens, WebSocket tickets, emails and private hands before sharing. Capture live logs with `adb -s <serial> logcat -v threadtime > <local-run-log.txt>` while reproducing; stop capture normally. For a crash, save `adb logcat -b crash -d`, relevant AndroidRuntime/UE logs, timestamp, last action and symbol/build identity. Use `adb bugreport <local-output.zip>` only when broader diagnostic collection is needed; it contains unrelated device data. Do not clear logs or reset the app as the first diagnostic step.

Per scenario record: ID, allowed status, device/OS/MagicOS, APK hash, profile/RHI/resolution/refresh, network and account aliases, local+UTC time, steps, expected/observed result, before/after revision, action ID, durations, screenshot/video/log paths and issue reference. Leave untouched cells NOT TESTED. Device performance, touch, mobile materials, thermal, carrier WSS and lifecycle require physical evidence; none is currently PASS.
