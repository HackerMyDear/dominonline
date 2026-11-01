# Phase 9B — Automation recovery

**Status: PASS for the selected compatible suite.** A broad `Dominonline` prefix is not safe under null-RHI because it also selects viewport and live-service tests. The compatible tests were selected explicitly; skips were not counted as passes.

## Test matrix

| Class | Environment and evidence | Status |
|---|---|---|
| Headless rules, match flow, LocalMock transport, board math, bot, lobby and local service unit tests | `Saved/Phase9/UnrealSafeRegression_final.log`; 79 completed, 79 Success, zero Fail; null-RHI | PASS |
| Editor/content checks | Includes `Dominonline.CafeV2.AudioAssetIntegrity` under `UnrealEditor`; part of the 79-test run | PASS |
| Rendered viewport | `Dominonline.HandEnd.Visual.Panel` with `-RenderOffscreen -d3d11`; seven cases at two resolutions | PASS |
| Viewport under null-RHI | Same named visual test deliberately reports an incompatibility; separate log `HandEndPanel_nullrhi_guard.log` | FAIL by design; no crash or false pass |
| Credential-dependent account/live tests | `Dominonline.Account.Live.*` and credentialed UI flows were excluded | NOT EXECUTED |
| Live backend and production networking | Cloudflare pilot, production Supabase, and real online match tests were excluded | NOT EXECUTED |
| Android packaging/device tests | No cook, package, signing, APK/AAB/OBB or device run | NOT EXECUTED |
| Full manual visual/gameplay review | No human gameplay or physical-device session | NOT VERIFIED |

The 79 passing tests cover transport protocol, LocalMock action/view lifecycle, game flow, turn/pass/hand/set/match rules, 13 board-layout cases, 3D prototype state, view mode, hand-end summary/flow/UI, mobile usability, account and friend-room unit cases, bot rules, and the 10-match simulation. Additional UI, presentation-flow, and audio-asset checks are included in the same final log.

The focused `Dominonline.Branding.AssetAndLocalization` check also passed separately in `Saved/Phase9/UnrealLocalization.log`. The bilingual live language-persistence test is part of `Dominonline.MobileUsability` in the 79-test run.

## Isolation and diagnostics

- The null-RHI visual crash is now diagnosed before renderer setup and remains an explicit failure in that incompatible environment.
- Screenshot output is isolated under `Saved/Phase9/HandEndValidation/Screens`.
- The simulation creates a dedicated GamePreview world and destroys it after each bounded run; it checks match state during each action.
- The safe regression log contains a non-failing Unreal `HttpListener` bind warning for `127.0.0.1:8000`; all 79 selected tests still completed successfully and the editor shut down with `GIsCriticalError=0`.

The selected suite is not the entire registered automation catalog. Viewport-only, credentialed, live-service, Android, and manual checks remain outside its environment boundary.
