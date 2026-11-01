# Phase 9F — Offline bot evaluation

**Status: PASS for seeded legality, completion, and timing checks.** Bot quality measurements are not a substitute for human strategy review.

## Results

The final 100-match batch made 113,603 decisions. It recorded 69.538 ms total, 0.000612 ms average, and 0.1547 ms maximum decision time in the GamePreview test process. Team wins were 51–49 across the 100 balanced seeded runs; this near-even result is descriptive and does not establish strategic strength. Match completion was 100/100 with no simulated deadlock.

The test fails on any illegal tile/side, a pass despite an available move, or a failed authoritative action. There were zero such final-run failures. Twenty-two locally chosen candidates were rejected by the server's immediate-lock/tie-carry gate; the existing authoritative timeout resolver selected a valid move in all 22 cases. The harness also exercised multiple PASS events, blocked hands, doubles, three reconnect cycles, one rejected out-of-turn action, all-bot seats, and a 100-point set-score start.

Easy, Medium, and Hard are selected deterministically across seeds; the all-intentional-bot scenario uses Hard. Bot decisions receive only the acting hand and public hand counts. No opponent hand identities are supplied to the decision function. The test harness itself has trusted server access only for inventory invariants.

## Change and limit

The required opening-double ID is supplied to the bot only when the board is empty and the active hand explicitly requires that double. This prevents a stale set starter from constraining a later non-mandatory hand. No online or Cloudflare gameplay was changed. Comparative difficulty win rates, human-like teamwork, and packaged-device decision latency remain **NOT VERIFIED**; no broad heuristic change was warranted by these tests.
