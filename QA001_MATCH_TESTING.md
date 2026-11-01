# QA-001 Match Testing

## Match Control

The module has three different paths; they are not interchangeable:

1. **Inspect current match** — read-only public local GameState fields. No hidden server hands are read.
2. **Start offline bot match** — starts the existing real vs-computer Domino 101 match from an idle main menu, only in Standalone PIE and only when no authenticated account session exists. This is an actual playable local match, not a deterministic fixture.
3. **Run isolated fast-match completion test** — runs `Dominonline.FastMatch.Isolated.GameModeCompletion` in a transient `GamePreview` world. It drives actual GameMode rules to completion without GameInstance, PlayerController, or profile/reward persistence. The test explicitly reports that it verifies GameMode completion only.

The seeded full-match button runs the existing deterministic batch (10 by default). It does not alter the currently rendered match or profile.

## Inspector fields and gaps

Available: phase, team set scores, team match wins/target, current seat index, public played-tile count, public seat-hand-count array length, match-complete flag, and current transport mode. No match identifier, current playable ends, named active player, or private tile list is exposed by this local inspector. The panel avoids adding a new hidden-hand inspection path.

## Scenario status

| Scenario | Status | Method / boundary |
|---|---|---|
| QA_SCENARIO_001 Fresh Match | PARTIAL | Guarded offline bot match from idle main menu; no deterministic fresh-hand fixture control |
| QA_SCENARIO_002 Victory Result | SIMULATED | Real GAME-001 widget with test data, no match completion/reward transaction |
| QA_SCENARIO_003 Defeat Result | SIMULATED | Same real result widget with defeat test data |
| QA_SCENARIO_004 Level Up | SIMULATED | Real GAME-001 level-up animation with simulated progression |
| QA_SCENARIO_007 Blocked Hand | TESTED | Existing 10-match seeded simulation asserts a blocked round occurs |
| QA_SCENARIO_009 Bot Full Match | TESTED | Existing deterministic complete-match simulation |
| QA_SCENARIO_015 Local Regression | PARTIAL | Safe selected regression groups; not every project test or visual/live test |

Fast victory/defeat, arbitrary board fixtures, restart/reset of a real match, and integrated persistent reward completion are not implemented in this dashboard. See [QA001_REWARDS_AND_SAVEGAME.md](QA001_REWARDS_AND_SAVEGAME.md).
