# GAME-002B test results

Date: 2026-10-16. Engine: installed Unreal Engine 5.8.3. Target: DominonlineEditor / Win64 / Development.

## Windows Editor build — PASS

Final build completed successfully in 31.99 seconds after the last source changes, including repeated-open scroll resets. Evidence: `Saved/Logs/GAME002B_Build_Acceptance.log` (`Result: Succeeded`). The build used the installed VS 2022 14.44 toolchain and Windows 10.0.26100 SDK.

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat' DominonlineEditor Win64 Development '-Project=C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=1
```

Earlier incremental failures caused by an accessor declaration/recompile mismatch were repaired before this final build. They are not reported as successful builds.

## Unreal regression — PASS, 45/45

Evidence: `Saved/Logs/GAME002B_Regression_Acceptance.log`, rerun after the final scroll-reset fixes. The log contains 45 `Test Completed. Result={Success}` records, zero failed test records and zero `LogAutomationController: Error` records. The queue reports 45 tests performed.

- GAME-001 reward protocol, retries/logout, trusted alternatives/errors: 3.
- Victory/defeat/level-up preview persistent-profile protection: 1.
- GAME-002 responsive layout across 11 logical presets: 1.
- Main-menu action contract and HUD/HUD interaction contracts: 3.
- QA-001 safety gates, including network/Shipping/account exclusions: 1 (16 gate assertions).
- Hand-end summary, authority flow and UI: 3.
- Domino 101 flow, hand/start/outcome/normal finish, scoring/carry, timer, auto actions, match state and versus-computer: 14.
- Offline bot decision rules: 1.
- Full-match batch: 1 (10 completed simulated matches).
- Isolated actual GameMode completion: 1.
- Transport protocol, public/private view lifecycle and local mock: 3.
- Camera/view mode: 1.
- Mocked account protocol, OAuth/OTP/password, persistence/recovery, progression and protected-store fixtures: 12.

Tests used NullRHI for logic. This result does not establish rendered visual acceptance. Live account/admin/reward tests were excluded. `-Game002BVisual` suppresses normal account restoration in this Editor-only test process; account test fixtures install their own memory transports/stores.

The exact combined test filter is saved in `Saved/GAME002B/RegressionFilter.txt`. Re-run from the project directory:

```powershell
$game002bFilter = (Get-Content -LiteralPath 'Saved\GAME002B\RegressionFilter.txt' -Raw).Trim()
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' "$PWD\Dominonline.uproject" -NullRHI -unattended -nop4 -nosplash -Game002BVisual "-ExecCmds=Automation RunTests $game002bFilter" '-TestExit=Automation Test Queue Empty' "-abslog=$PWD\Saved\Logs\GAME002B_Regression_Recheck.log"
```

## Backend — PASS

In `Backend/CloudflareMultiplayerPoC`:

- `npm run check`: exit 0 (`tsc --noEmit`). Evidence: `.verification/game002b-backend-check.log`.
- `npm test`: 81 tests, 81 passed, zero failed/skipped. Evidence: `.verification/game002b-backend-test.log`.
- The native differential pretest used a new `game002b-native-<GUID>` output directory; existing outputs were preserved.

No Cloudflare deployment or secret change was performed. Production pilot configuration was not enabled. The normal checked-in worker config has no true pilot flag; policy fails closed unless `PILOT_ENABLED` equals `true`. Existing local test configs containing true remain local fixtures and were not changed.

## Rendered test

The separate `Dominonline.GAME002B.Rendered.Review` test uses real D3D11 rendering, actual widgets and original viewport screenshots. It verifies viewport dimensions, settings footer bounds, hand confirmation bounds, turn-panel containment, Escape, continuing offline clock/deadline, unchanged profile XP/Coins, unchanged mock session-store writes and unchanged mock network-send count. See `GAME002B_RENDERED_QA.md` for final result and inspected screenshot evidence.

## Limits and unrelated startup diagnostics

- Physical Android/mobile, gamepad hardware and live online timer behavior: NOT VERIFIED.
- Android packaging and live backend/account tests: NOT EXECUTED, per scope.
- Fullscreen review uses native borderless/windowed fullscreen; exclusive fullscreen: NOT VERIFIED.
- The installed Engine's ToolsetRegistry Python startup reports missing `unreal.PythonTestRunner`; a local HTTP listener may report port 8000 already bound. These are outside the test event results. They are retained in logs and are not described as clean startup output.
