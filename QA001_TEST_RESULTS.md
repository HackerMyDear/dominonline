# QA-001 Test Results

Date: 2026-10-16 (UTC logs are stored with each run).

## Windows Editor build

**PASS** — UE 5.8.3 Windows Editor Development target compiled and linked after QA-001 changes.

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat' DominonlineEditor Win64 Development `
  '-Project=C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' `
  -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=1
```

The serialized worker setting avoids excessive memory pressure during this project’s non-unity C++ build.

## Unreal automation

All listed test queues completed with `Result={Success}` and process exit code 0 under `UnrealEditor-Cmd.exe -NullRHI -unattended`. These are headless functional tests, not rendered UI evidence.

| Group | Result | Log |
|---|---|---|
| `Dominonline.QA.ControlCenter.SafetyGates` | PASS — 16 safety assertions | `Saved/Logs/QA001_Dominonline_QA_ControlCenter_SafetyGates.log` |
| `Dominonline.RewardPreview.Unit.NoPersistentProfileMutation` | PASS | `Saved/Logs/QA001_Dominonline_RewardPreview_Unit_NoPersistentProfileMutation.log` |
| `Dominonline.Reward.Unit` | PASS — 3 tests | `Saved/Logs/QA001_Dominonline_Reward_Unit.log` |
| `Dominonline.AndroidHotfix.Unit.ResponsiveLayout` | PASS — logical preset assertions | `Saved/Logs/QA001_Dominonline_AndroidHotfix_Unit_ResponsiveLayout.log` |
| `Dominonline.DominoGameFlow` | PASS | `Saved/Logs/QA001_Dominonline_DominoGameFlow.log` |
| `Dominonline.DominoHandRules` | PASS | `Saved/Logs/QA001_Dominonline_DominoHandRules.log` |
| `Dominonline.OfflineBot.DecisionRules` | PASS | `Saved/Logs/QA001_Dominonline_OfflineBot_DecisionRules.log` |
| `Dominonline.Simulation.FullMatchBatch` | PASS — existing seeded 10-match assertions | `Saved/Logs/QA001_Dominonline_Simulation_FullMatchBatch.log` |
| `Dominonline.Transport.LocalMockProtocolFlow` | PASS | `Saved/Logs/QA001_Dominonline_Transport_LocalMockProtocolFlow.log` |
| `Dominonline.DominoViewMode` | PASS | `Saved/Logs/QA001_Dominonline_DominoViewMode.log` |
| `Dominonline.Account.Unit` | PASS — 12 mocked unit tests | `Saved/Logs/QA001_Dominonline_Account_Unit.log` |
| `Dominonline.FastMatch.Isolated.GameModeCompletion` | PASS — rerun after QA dashboard integration | `Saved/Logs/QA001_Dominonline_FastMatch_Isolated_GameModeCompletion.log` |

Unreal startup also logs an `HttpListener` bind warning for `127.0.0.1:8000`; the automation queue completed successfully. No live backend or external account was used by these tests.

## Backend local checks

- `npm run check` — PASS (`tsc --noEmit`). Log: `Backend/CloudflareMultiplayerPoC/.verification/qa001-backend-check.log`.
- `npm test` — PASS, 81 passed / 0 failed. Its existing `pretest` compiles the native C++ differential harness into a new unique `.verification/qa001-native-*` directory to avoid overwriting the pre-existing `.verification/native` fixture output. The package script does not execute that compiled harness. Log: `Backend/CloudflareMultiplayerPoC/.verification/qa001-backend-test.log`.
- These are the backend’s local test suite only. **Cloudflare deployment, secrets, pilot enablement, and production data were not touched.**

## Not run / not verified

- D3D11 rendered acceptance and screenshot capture — **NOT VERIFIED**; tests above used Null-RHI/headless execution.
- Four-client rendered multiplayer E2E — **NOT IMPLEMENTED / NOT RUN**.
- Persistent reward integration — **BLOCKED** by absence of a local disposable XP/Coin SaveGame pipeline.
- Android build/cook/package/sign — **SKIPPED** by request.
- Cloudflare deploy and live pilot — **SKIPPED** by request; `PILOT_ENABLED=false` is preserved.
