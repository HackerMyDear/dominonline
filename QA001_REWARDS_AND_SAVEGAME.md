# QA-001 Rewards and SaveGame

## GAME-001 visual preview

The Rewards page opens the existing GAME-001 reward result widget with explicitly simulated test data. Victory, defeat, and level-up previews replay the production widget/animation path without invoking reward lookup/claim, account refresh, transaction creation, server balance changes, or local persistence. Reset is repeatable and returns the preview subsystem to its normal presentation state.

`Dominonline.RewardPreview.Unit.NoPersistentProfileMutation` verifies the three fixture outcomes and unchanged mocked account profile, progression, reward state, session store writes, and network request count. Existing `Dominonline.Reward.Unit` tests continue to cover trusted receipt parsing, serialized retry/claim state, duplicate historical receipt handling, and error paths with mocked account/reward services.

## SaveGame and isolated reward integration

**NOT IMPLEMENTED:** no normal local XP/Coin SaveGame pipeline or disposable QA profile slot was found. The dashboard therefore does not create/select/save/reset a QA profile, inspect actual profile balances, run persisted reward integration, or delete/reset any save. It displays only whether an authenticated session exists, and account unit tests use in-memory mock services.

The isolated fast-match harness verifies real authoritative GameMode completion in a transient world with no GameInstance or PlayerController. It cannot verify reward persistence because no local reward SaveGame pipeline exists. Production XP/Coin mutation is out of scope and disabled here.

## Scenarios

| Scenario | State |
|---|---|
| QA_SCENARIO_002 Victory Result | Simulated visual preview |
| QA_SCENARIO_003 Defeat Result | Simulated visual preview |
| QA_SCENARIO_004 Level Up | Simulated visual preview |
| QA_SCENARIO_005 Duplicate Reward | Mocked reward unit coverage only; not a persisted QA transaction |
| QA_SCENARIO_006 Save Reload | NOT IMPLEMENTED; no disposable local QA SaveGame slot |

See [GAME001_DEV_PREVIEW_REPORT.md](GAME001_DEV_PREVIEW_REPORT.md) for exact preview values and [QA001_TEST_RESULTS.md](QA001_TEST_RESULTS.md) for results.
