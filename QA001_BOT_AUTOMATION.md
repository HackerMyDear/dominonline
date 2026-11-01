# QA-001 Bot Automation

## Available controls

- **RUN BOT DECISION TEST** dispatches `Dominonline.OfflineBot.DecisionRules`.
- **RUN FULL-MATCH BATCH** dispatches `Dominonline.Simulation.FullMatchBatch` (10 matches by default; current automation accepts a clamped `Phase9Matches` command-line count when run directly).
- Match Control also exposes a guarded actual local vs-computer match from an idle main menu without an authenticated account.

The deterministic simulation uses a fixed seed sequence beginning at `900001`, creates one transient GameMode/GameState, and records aggregate completion, actions, PASS, double, blocked, rejected candidate, reconnect and decision-time metrics. Failure traces contain sanitized public state and are written by the existing simulation test under `Saved/Phase9/`.

## Availability limits

The dashboard has no batch preset picker, progress/cancel UI, background worker, failed-seed table, or crash counter. Running a selected Unreal Automation test is queued by the engine; the dashboard does not block on the batch or fabricate an interim result. The batch automation itself has a time budget and is validated with `NullRHI`; this is not hundreds of rendered instances.

## Result

`Dominonline.OfflineBot.DecisionRules` — PASS. `Dominonline.Simulation.FullMatchBatch` — PASS. Read detailed assertions in the matching files listed in [QA001_TEST_RESULTS.md](QA001_TEST_RESULTS.md).
