# QA-001 Architecture

## Runtime boundary

`ADominoPlayerController::DominoQA()` is compiled only for non-Shipping Editor targets. It opens or closes the runtime UMG dashboard in a local Standalone PIE world. The shared pure checks in `DominonlineQASafety.h` fail closed unless the world is PIE, `NM_Standalone`, and controlled by the local player. The feature is not compiled into Shipping.

The dashboard is an overlay built with existing UMG controls, `DominoPresentationStyle`, and `DominoText`. It owns no GameMode, account, reward, or transport authority. It calls existing local presentation/test seams and a narrow automation whitelist. `DominoPreview` remains the separate GAME-001 result preview entry point.

## Feature inventory

| Module | Status | Existing seam exposed | Main limit |
|---|---|---|---|
| Match Control | PARTIALLY TESTABLE | Public GameState snapshot, guarded offline bot start, seeded batch, isolated GameMode completion test | No deterministic match setup controls, fast result fixtures are not reward integration, local match ID/playable-end inspection unavailable |
| Domino Rules | PARTIALLY TESTABLE | Game flow and hand-rule automation tests | No dashboard tile injection/visual inspector; no arbitrary state edits |
| Bot AI | PARTIALLY TESTABLE | Decision rules and seeded 10-match full-match simulation | No batch-size picker, async cancellation, or live decision trace panel |
| Rewards and Levels | PARTIALLY TESTABLE | Real GAME-001 result widget previews, no-write automation | No isolated QA reward SaveGame/transaction flow |
| Profile and SaveGame | NOT IMPLEMENTED | Read-only authenticated-session boolean and mocked account unit tests | No disposable profile or QA save slot; no profile values/tokens shown |
| UI and Animations | PARTIALLY TESTABLE | Real GAME-001 result previews and responsive-layout assertion test | Rendered D3D11 validation not run; no clipping/safe-zone diagnostics |
| Camera and Presentation | PARTIALLY TESTABLE | Existing local view toggle, fit/reset, view-mode test | No screenshot capture or rendered framing acceptance |
| Local Multiplayer | PARTIALLY TESTABLE | Existing in-process LocalMock fixture and protocol tests | Not four clients, UDP, or WebSocket E2E |
| Network Faults | PARTIALLY TESTABLE | LocalMock-only disconnect/recovery | Packet, duplication, reorder, delay, stale-sequence and auth fault injection are absent |
| Performance | PARTIALLY TESTABLE | One-shot FPS/frame-time/physical-memory/widget snapshot and `stat` toggles | Not a process-memory/GT/RT profiler; no continuous capture |
| Automated Test Runner | PARTIALLY TESTABLE | Explicit safe local automation whitelist | Shows QUEUED; final result is read in Unreal Automation/Output Log |
| Logs and Reports | PARTIALLY TESTABLE | Bounded in-memory action/error history and unique sanitized JSON/Markdown export | Does not collect screenshots, test durations, artifacts, or complete automation result history |

## Isolation guarantees

- No subsystem API used by the QA controls submits a production reward, updates XP/Coin, writes a SaveGame, or creates a transaction.
- GAME-001 previews use its existing presentation-only simulated reward data and real result widget.
- The authenticated-session indicator is a boolean only. An active session locks the real offline-match start and LocalMock startup. No identity, token, or profile data is exposed.
- LocalMock can start only in the safe PIE context, with no authenticated session and with the transport in disconnected UDP mode. Its controls require active LocalMock mode. UDP/WebSocket sessions are not replaced or disconnected.
- Reports are written under `Saved/QA001/` with a UTC timestamp and random suffix; profile data and credentials are excluded.
- The offline bot match button is intentionally available only from the idle main menu without an authenticated session.

## Data visible in the match inspector

The dashboard reads the current local public `ADominoGameState`: gameplay phase, team set score, match wins/target, current seat index, public played-tile count, public seat-hand-count array length, completion flag, and transport mode. It does not inspect server hands or private tile identity. The local match implementation does not expose a stable authoritative match ID or playable board ends to this panel.

## Commands

- `DominoQA` — toggle the QA Control Center in local Standalone PIE.
- `DominoPreview` — open the existing GAME-001 visual reward preview in its allowed main-menu context.

See [QA001_CONTROL_CENTER.md](QA001_CONTROL_CENTER.md) for the opening sequence and [QA001_TEST_RESULTS.md](QA001_TEST_RESULTS.md) for validation evidence.
