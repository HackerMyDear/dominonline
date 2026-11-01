# MASTER 10.7 — Translucent menu report

Date: 30 October 2026. Project: `D:/Games/Unreal Projects/Dominonline`.

## Outcome

- **PASS** — The opaque full-viewport black border and black cafe canvas introduced in the prior menu revision were removed. The existing live `DominoViewRig` camera displays the cafe, table and dominoes through a warm, 0.30-opacity tint with gentle top/bottom gradient scrims.
- **PASS** — Main menu secondary cards use a translucent emerald surface (alpha 0.75) and a thin warm gold rim. The primary OYNA button is a high-contrast amber/gold surface with dark text. The previously removed duplicate bottom navigation remains removed, as requested earlier.
- **PASS** — Login is no longer backed by opaque black: its gate uses a 0.50 black dimmer and a translucent card. Login and menu subpanels use `UBackgroundBlur` strength 2.5 while active. Settings and room browser share the menu modal dimmer.
- **LIMITATION** — The OYNA button currently uses a solid gold brush with hover/pressed shades, rather than a continuous gradient. The translucent cards use a tint and outline; background blur is reserved for modal backdrops, not applied per card. Android GPU rendering and performance of the modal blur require device testing.

## Verification

- **PASS** — Win64 Development Editor build after the last UI changes.
- **PASS** — 54 regression tests, 0 failed (`Saved/Master10_7_TranslucentMenu/RegressionFinal/index.json`; 48 clean successes, 6 successes with warnings). Includes account, guest, transport, menu, camera/input and cafe tests. These are isolated native tests, not live multiplayer validation.
- **PASS** — 10 Stitch UI tests, 0 failed (`Saved/StitchUI/Automation/index.json`). The offscreen UMG renders use fixture data and do not alone demonstrate a 3D background.
- **PASS** — 2 Win64 ES3.1 mobile forward preview tests, 0 failed; menu camera and scene settings are checked on the real map. Six world-only captures and a separate UI-inclusive screenshot were produced. The UI screenshot was visually inspected: the lit table and cafe are visible behind the menu.
- **PASS** — The original test-first menu checks failed on the previous opaque/transparent-only version, and the corresponding new menu checks passed in the final regression run.
- **UNTESTED** — Physical Android screen, modal blur performance, actual device Vulkan/GLES output, authentication and online gameplay.

Evidence:
- [UI-inclusive mobile-preview menu](Saved/Master10_7_TranslucentMenu/Win64ES31Final/Screens/07_Menu_WithUI_ES31.png)
- [World-only mobile-preview menu](Saved/Master10_7_TranslucentMenu/Win64ES31Final/Screens/01_Menu_WorldOnly_ES31.png)
- `Saved/Master10_7_TranslucentMenu/Win64ES31Final/summary.json` and `runtime-settings.json`
- `Saved/Master10_7_TranslucentMenu/RedTest/index.json`

## Android artifact

- **PASS** — Android ARM64 Development build and archive completed. [Dominonline-arm64.apk](Saved/Master10_7_TranslucentMenu/AndroidDevelopment_20261030/Dominonline-arm64.apk), 210,612,222 bytes.
- **PASS** — SHA-256 `0515C699B47F332B0CB5AA9027AC5468BA888AF9577CA57038F42ACC500F1593`; a `.sha256` sidecar is alongside the APK.
- **PASS** — 23 package checks including signature, CRC, 16 KiB alignment, packaged containers, native build ID, staging configuration, mobile rendering configuration and joystick policy. Evidence: `Saved/Master10_7_TranslucentMenu/AndroidVerification/apk-verification.json`.
- **PASS** — `tools/install_and_verify_android.ps1` now pins the new artifact and its preflight passed. This did not install or launch on a phone.
- **UNTESTED** — Installation, visual appearance, blur quality/performance and runtime network on a physical Android device.
