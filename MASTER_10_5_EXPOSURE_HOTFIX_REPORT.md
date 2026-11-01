# MASTER 10.5 — Mobile Exposure Hotfix

Date: 23 October 2026. Target: Unreal Engine 5.8.3, mobile forward / ES3.1.

Status: **KEÇİB (PASS) — implementation, Win64 ES3.1 mobile-rendering verification and fresh Android Development APK packaging/audit.** The corrected 3D world is visible independently of Slate/UMG. A retest of the corrected APK on the physical phone remains **HƏLƏ YOXLANMAYIB (UNTESTED)**.

## Symptom and regression

The four supplied physical Android screenshots show Slate/UMG while the 3D world is black in portrait, landscape, shuffle and result states. In `5393155808020864306.jpg`, the central world-only rectangle `(430,190)-(870,330)` has mean encoded luma `0.0/255`.

MASTER 10.4 selected `AEM_Manual` with equal `1/1` limits. The physical-camera exposure flag remained enabled by default. UE5.8's manual path uses the camera's f-stop, shutter and ISO (default f/4, 1/60, ISO100; approximately EV100 9.9), which severely attenuates the interior. UI is composited separately. This code path is consistent with the physical symptom; the previous source-only lock test did not establish visibility on a mobile RHI.

## Implemented correction

- **KEÇİB (PASS)** — `DominoCafeEnvironmentV2.cpp` now selects `AEM_Histogram` automatic metering, bias **+2.2 EV**, and distinct physical luminance bounds **0.03–4.0 cd/m²**. The rigid `1/1` clamp is removed. The 80th–98th percentile metering range reduces broad whiteout while retaining the requested compensation. Histogram is supported by this engine's ES3.1 HDR path with eye-adaptation quality 2.
- **KEÇİB (PASS)** — the project enables extended luminance range, so those luminance bounds are converted with Unreal's `LuminanceToEV100` and current lens attenuation. At the default lens attenuation `0.78`, the stored fields are approximately **−5.058894 / +2.0 EV100**. Literal `0.03/4` in extended-range fields would describe a different exposure range.
- **KEÇİB (PASS)** — physical-camera exposure is explicitly overridden off. Adaptation speed up/down is `3.0/1.5`.
- **KEÇİB (PASS)** — the exposure helper runs in the constructor and runtime lighting refresh. Saved map instances with stale Manual/1–1 settings are repaired on menu/gameplay presentation changes; no map resave is required.
- **KEÇİB (PASS)** — `MobileTableFill` is explicitly **2500 lumens** at **310 cm ceiling height**, movable, inverse-square, shadowless, channel 0. Runtime refresh restores its intensity, height and visibility. Mobile practical lights use explicit physical units (niche approximately 22.12 lm, background approximately 27.14 lm), converted from their previous unitless values. Desktop units/intensities are restored on the desktop path. ES3.1 on Windows automatically selects the Android point-light path, instead of relying on desktop rect lights.
- **KEÇİB (PASS)** — Android config explicitly enables `r.MobileHDR=True`, `r.Mobile.EyeAdaptation=1`, `r.EyeAdaptationQuality=2`, and `r.Mobile.Forward.EnableLocalLights=1`.
- **KEÇİB (PASS)** — joystick policy is retained: `bShowVirtualJoystick=False`, `DefaultTouchInterface=None`, `ActivateTouchInterface(nullptr)`.

Engine references used: `Renderer/Private/PostProcess/PostProcessEyeAdaptation.cpp` (mobile Basic support, physical-camera path, extended-range conversion), `RenderCore/Public/RenderUtils.h` (EV100 conversion), and `RHI/Private/Windows/WindowsDynamicRHI.cpp` (mobile-preview command flags).

## Win64 verification

- **KEÇİB (PASS)** — `DominonlineEditor Win64 Development` build succeeded. Final logs: `Saved/Master10_5_ExposureHotfix/editor-build-histogram.log` and `editor-build-verified.log`.
- **KEÇİB (PASS)** — **20 native regression tests, zero failed**. Includes replacement of stale Manual/1–1 settings through menu/gameplay transitions, decoded exposure bounds, point-light units/intensity, mobile input, guest guards and transport retry. Evidence: `Saved/Master10_5_ExposureHotfix/NativeValidation/summary.json` and `Automation/index.json`.
- **KEÇİB (PASS)** — **2 mobile-preview checks, zero failed**, with `-game -d3d11 -FeatureLevelES31 -RenderOffscreen` on `/Game/Maps/CafeGameplay_V2`. Runtime renderer metadata is `D3D11_ES31 / PCD3D_ES3_1`, and every captured world reports `ES3_1`; a desktop SM5/SM6 fallback is rejected.
- **KEÇİB (PASS)** — the fully blended camera/volume settings report Histogram, bias `2.2`, limits `−5.058894/2 EV100`, metering `80/98`, physical-camera exposure off. Runtime flags confirm MobileHDR `1`, mobile eye adaptation `1`, quality `2`, EyeAdaptation show flag on, and method override `−1` (no forced Basic/Manual fallback).
- **KEÇİB (PASS)** — menu, overhead and seated **1280×720 world-only screenshots** explicitly exclude Slate/UMG. They were visually inspected for the cafe, table, characters and domino pips. The gameplay world contains 86 cafe mesh components, 3 opponent character actors, 11 visible domino face meshes and a stable 4-tile board. The fixture renders the real game actor/material pipeline with a disposable offline board and no account RPCs; world time continues for exposure adaptation.
- **KEÇİB (PASS)** — pixels above encoded luma `0.04`: menu **95.68%**, overhead **97.27%**, seated **93.75%**. Pixels with any RGB channel at least 250: **2.53–3.83%**. These are encoded screenshot metrics, not measurements of Android panel brightness or a calibrated cross-device gain.
- **KEÇİB (PASS)** — black-frame guards require full-frame visible fraction above 25%, central fraction above 45% and mean above 0.035. Broad whiteout guards use full-frame mean below 0.80, central mean below 0.88 and channel-clipped pixels below 10%. The central bound accounts for an overhead image dominated by bright green felt; it is paired with the stricter clipping bound. Earlier washed-out candidates fail these scene-specific bounds.
- **KEÇİB (PASS)** — joystick configuration is false/None and the real player controller's active touch interface is null in all three camera stages.

Evidence: `Saved/Master10_5_ExposureHotfix/Win64ES31/summary.json`, `Automation/index.json`, `runtime-settings.json`, and:

- [Menu world only](Saved/Master10_5_ExposureHotfix/Win64ES31/Screens/01_Menu_WorldOnly_ES31.png)
- [Overhead gameplay world only](Saved/Master10_5_ExposureHotfix/Win64ES31/Screens/02_Overhead_WorldOnly_ES31.png)
- [Seated gameplay world only](Saved/Master10_5_ExposureHotfix/Win64ES31/Screens/03_Seated_WorldOnly_ES31.png)

Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/validate_master105_exposure_hotfix.ps1` to repeat this render check. Initial diagnostic runs are retained in `Win64ES31_Attempt1`, `Attempt2` and `Attempt3`; the final PASS evidence is the unnumbered `Win64ES31` directory.

## Android artifact

- **KEÇİB (PASS)** — fresh Android ARM64 Development BuildCookRun completed successfully in 139.44 seconds after the final Win64 mobile-preview verification. The package retains the Stitch UI/fonts, staging Cloudflare/Supabase configuration, guest guards and Development-only QA panel. The original `042004Z` MASTER 10.5 APK contains the exposure regression and is superseded for device use.
- **KEÇİB (PASS)** — APK: [Dominonline-arm64.apk](Saved/Master10_5_ExposureHotfix/AndroidDevelopment_20261023T135756Z/Dominonline-arm64.apk), **210,565,098 bytes** (200.81 MiB). Package `com.YourCompany.Dominonline`, version `1.0` / code `1`, ARM64, minimum SDK 26, target SDK 36, Development/debuggable.
- **KEÇİB (PASS)** — SHA-256: `53BD7A2ECCB571A8E16226C8CD6162F462894B5BC7EE278C27B27EBBAAB5E5F8`. A matching `.apk.sha256` sidecar is included alongside the artifact.
- **KEÇİB (PASS)** — **21 APK audit checks**: signature, ZIP CRC and 16 KiB alignment, native ARM64 ELF alignment, embedded OBB and all five packaged container hashes against the fresh stage, cooked Stitch fonts/gameplay assets, packaged CA bundle, staging endpoints, TLS/network-security policy, mobile HDR/eye-adaptation configuration and disabled virtual joysticks. The APK's native GNU Build ID `A4BBA25115C047C57B50FEF13AEDB25F7FBD524F` matches the freshly built Android library.
- **KEÇİB (PASS)** — all **311 captured Config/Source file hashes** remained unchanged between final verification and packaging. The source exposure audit is explicitly separate from physical Android rendering proof.
- **KEÇİB (PASS)** — `tools/install_and_verify_android.ps1` now defaults to this exact artifact and requires its SHA-256. Its `-PreflightOnly` run passed package metadata, signature, hash and staging-source isolation checks. This preflight does not install or launch the app.

Build/audit evidence: `Saved/Master10_5_ExposureHotfix/AndroidBuild_20261023T135756Z/build.log`, `apk-verification.json`, `source-manifest-verification.json`; installer preflight: `Saved/Master10_5_ExposureHotfix/Android-20261023T140452Z-8490eb3c056a4a359e6bd983da5134bf/android-verification.json`.

## Remaining device verification

**HƏLƏ YOXLANMAYIB (UNTESTED)** — the corrected APK must still be observed on the physical Android device. Win64 ES3.1 is mobile renderer verification, not proof of the Android Vulkan/GLES driver, panel brightness or hardware performance. Some small face highlights remain bright at the requested +2.2 EV; this PASS establishes broad scene visibility rather than zero clipping in every face pixel. Existing online endpoint/session behavior remains covered separately by the MASTER 10.5 network tests.
