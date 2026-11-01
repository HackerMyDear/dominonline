# Phase 3 — current results

Current suite: 57 passed, 0 failed, including the previous 35. Current evidence and scope limits: [PHASE3_PILOT_REPORT.md](PHASE3_PILOT_REPORT.md) and [PHASE3_RESULTS.json](PHASE3_RESULTS.json). Earlier Phase 1/2 measurements below are historical. A pure 200-state test is retained; Phase 3 did not run 200 authorized pilot clients or any WAN/Supabase measurements.

# Phase 2 current verification — 14 October 2026

The current authoritative report is [PHASE2_VERIFICATION.md](PHASE2_VERIFICATION.md), with measurements in [PHASE2_RESULTS.json](PHASE2_RESULTS.json). Current suite: 35 passed, 0 failed, including the original 16. The earlier Phase 1 assessment below is preserved as historical evidence; its counts and untested areas are superseded by Phase 2. Native rule differential tests now exist, while a full Unreal engine integration suite and production adapter remain unimplemented. The tie-carry discrepancy is confirmed as an existing Unreal timeout defect, not an unresolved rule definition.

# Executed validation — 14 October 2026

| Layer | Executed result |
| --- | --- |
| TypeScript | `npm run check`: passed after final code fixes. |
| Unit and isolated security | `npm test`: 16 tests, 16 passed, 0 failed. Includes constrained dealing, board placement, seat ownership, private serialization, round and match scoring, tie-carry gate, special redeal, full pure-engine match, timeout idempotency, lobby expiry, 50 isolated engine states, mocked signed Supabase `/user` verification, and malformed/oversized messages. |
| Local Worker compile | `wrangler deploy --dry-run`: passed; final production bundle 75.93 KiB (19.38 KiB gzip). No deployment. |
| Local production auth rejection | Missing and malformed bearer tokens on `POST /matches`: HTTP 401 both. No real account token was used. |
| Local Durable Object complete match | Four fixture identities finished a target-three match in a real local SQLite-backed Durable Object on the final code: 810 accepted actions, 27 rounds, match wins 3–1, winner team 0. An earlier run also finished in 936 actions and 32 rounds. |
| Local real alarm | `scripts/alarm-smoke.ts`: after a 15-second opening deadline, persisted version advanced from 12 to 13 and the board gained exactly one tile. |
| Local recovery | Stopped and restarted Wrangler using the same `--persist-to .local-state`; match snapshot retained version 1 and seat 2. |

## Controlled synthetic load

The fixture Worker bypassed Supabase Auth **only in the test configuration**. The measured path included real local HTTP routing, SQLite Durable Objects and WebSockets on loopback. It did not include Cloudflare edge placement, mobile radio networks, Supabase verification, or Android rendering.

| Matches | Clients | Creates / joins | Accepted actions | Duplicate / stale / illegal rejections | Reconnects | Race | Move p50 / p95 / p99 | Propagation p50 / p95 / p99 | Errors |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | --- | ---: |
| 25 | 100 | 25 / 75 | 325 | 25 / 25 / 25 | 25 | 1 winner, 1 stale | 18.46 / 23.52 / 31.49 ms | 17.48 / 22.42 / 29.89 ms | 0 |
| 50 | 200 | 50 / 150 | 650 | 50 / 50 / 50 | 50 | 1 winner, 1 stale | 17.88 / 26.17 / 32.62 ms | 16.77 / 24.91 / 31.14 ms | 0 |

The 50-match run completed its measured work in 10.17 seconds on this machine. The move latency sample is one accepted move per match. The 25-match run took 5.04 seconds. During an earlier 50-match run, the reconnect assertion reported 49/50 because an automatic turn deadline advanced the stored version before the check. The assertion was corrected to accept a newer authoritative version, then 50/50 succeeded. This was a harness error, not evidence of a failed reconnect.

Tests still needed: deployed Cloudflare WebSocket behavior and billed metrics; actual Supabase signing configuration and four real JWT identities; cross-ISP Azerbaijan latency; Android app suspension and radio switching; live hibernation; load over longer periods and many full matches; production result finalization; and Unreal visual/interaction parity. The local 200-client result does not prove a production 200-client service level.
