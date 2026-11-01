# QA-001 Domino Rules

## Exposed tests

The Rules page dispatches the existing `Dominonline.DominoGameFlow` and `Dominonline.DominoHandRules` automation tests. They exercise existing hand-validation, move/turn, score and authoritative GameMode behavior using transient fixtures. The test runner does not change the current gameplay world.

The deterministic full-match simulation adds long-run legal action, PASS, blocked hand, rejected-candidate, reconnect-cycle, score and match-completion assertions. LocalMock protocol tests exercise public projection, action lifecycle, duplicate/stale events, rejection and recovery using an in-process protocol fixture.

## Inspector isolation

The dashboard match inspector reads public board/score/turn/hand-count state only. It never injects arbitrary tiles, edits a live hand, or reads the GameMode's private server-hand collection. Dedicated arbitrary-state editor controls and a read-only per-tile visual inspector have not been implemented.

## Validation

- `Dominonline.DominoGameFlow` — PASS.
- `Dominonline.DominoHandRules` — PASS.
- `Dominonline.Simulation.FullMatchBatch` — PASS; seeded batch reached its required match count and invariant assertions.
- `Dominonline.Transport.LocalMockProtocolFlow` — PASS; local protocol/view-model assertions.

Exact per-run log names are listed in [QA001_TEST_RESULTS.md](QA001_TEST_RESULTS.md). These are logic/protocol automation results, not a rendered board acceptance claim.
