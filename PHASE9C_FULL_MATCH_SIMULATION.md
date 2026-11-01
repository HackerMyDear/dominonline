# Phase 9C — Full-match simulation

**Status: PASS.** `Dominonline.Simulation.FullMatchBatch` uses `ADominoGameMode`, `ADominoGameState`, `FDominoOfflineBotRules`, and the existing authoritative `TryPlayTile`, `TryPass`, and extension-vote paths. It does not introduce a second production rules engine.

## Batch results

| Requested matches | Completed | Actions | PASS | Doubles | Blocked hands | Rejected bot candidates resolved by authority | Reconnect cycles | Team wins A–B | Simulation elapsed |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 10 | 10 | 14,847 | 1,827 | 2,480 | 115 | 3 | 3 | 3–7 | 0.063 s |
| 50 | 50 | 58,770 | 7,301 | 9,901 | 542 | 9 | 3 | 28–22 | 0.244 s |
| 100 | 100 | 113,811 | 14,019 | 19,201 | 1,040 | 22 | 3 | 51–49 | 0.448 s |

Final evidence is in `Saved/Phase9/FullMatchBatch10_final.log`, `FullMatchBatch50_final.log`, and `FullMatchBatch100_final.log`. Each final run reports Success, deterministic replay equality for seed 900001, and `GIsCriticalError=0`. The elapsed measurements cover the simulation test body, not editor startup.

## Scenarios and invariants

Seeds are 900001–900100. Every match has four seats and the existing two-team model. The batch covers normal completion, multiple passes, blocked hands, frequent doubles, Easy/Medium/Hard decisions, and completion within a 10,000-action bound. Seed 900005 exercises three disconnect/reconnect cycles; seed 900006 submits and rejects an out-of-turn action while checking that authoritative state did not change; seed 900007 enables all four intentional bot seats; seed 900008 seeds Team A at 100 set points before play.

Each action checks all 28 physical tiles have unique ownership across board and hands, board endpoints remain within 0–6, scores remain nonnegative, turn ownership is valid, the match reaches an authoritative winner, and the public GameState exposes no hidden-hand collection. Bot input is the acting seat's hand plus public hand counts. Any illegal bot tile/side, illegal pass, unexpected rejection, deadlock, or missing match winner fails the test. All 100 matches completed; no final-run seed failed.

## Failed exploratory seeds

Early harness runs were retained under `Saved/Phase9/FailedMatchSeed_*.txt` and were not counted as completed matches:

- Seed 900001 initially used unsupported target 1; the game accepts targets 3, 5, or 6. Follow-up failures were in the empty-board/mandatory-double legality assertion, which was corrected.
- Seed 900002 reached `ExtensionVote` at action 635. The game correctly rejected a tile move in that phase; the simulator had not yet submitted votes. The test now submits four unanimous votes using the real GameMode API and continues into the next set.
- Deterministic replay initially compared the process-wide hand serial. It now compares per-match hand order, so the persistent presentation serial does not create a false mismatch.

These were setup/assertion defects, not failures in the final seeded batch. A bot opening-double context is only populated while the active hand actually requires that double. No Cloudflare, production service, or live match was used.
