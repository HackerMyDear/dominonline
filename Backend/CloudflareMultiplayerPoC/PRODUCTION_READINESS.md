# Phase 3 — current decision

Secure local preparation is complete; live pilot remains NO-GO until real Auth, private ingress/usage checks and separate infrastructure approval. Persistent allowlist, rate/cap/lease controls now exist. Current blockers and conditional pilot gates: [PHASE3_PILOT_REPORT.md](PHASE3_PILOT_REPORT.md). Earlier assessments below are historical and superseded where Phase 3 applies.

# Phase 2 current verification — 14 October 2026

The current authoritative report is [PHASE2_VERIFICATION.md](PHASE2_VERIFICATION.md), with measurements in [PHASE2_RESULTS.json](PHASE2_RESULTS.json). Current suite: 35 passed, 0 failed, including the original 16. The earlier Phase 1 assessment below is preserved as historical evidence; its counts and untested areas are superseded by Phase 2. Native rule differential tests now exist, while a full Unreal engine integration suite and production adapter remain unimplemented. The tie-carry discrepancy is confirmed as an existing Unreal timeout defect, not an unresolved rule definition.

# Production readiness assessment

## Implemented and locally verified

- Four-player seat/ready/start flow, private dealing, legal placement/PASS, 101 set and target match scoring, tie carry, extension vote, server deadlines and one logical SQLite Durable Object per match.
- Verified Supabase identity path in production code: public JWKS for ES256/RS256 or Auth `/user` for legacy HS256, plus issuer, audience, role, subject and expiry checks. The project's live signing mode is not known from the repository.
- Per-player snapshots, incremental public events, one-use WebSocket tickets, token-bound sessions, duplicate-session fencing, rate and size checks, version and move-ID idempotency, SQL transaction plus alarm scheduling, local restart recovery, 200 local WebSocket clients, and a complete local Durable Object match.
- A local finalization outbox row and mock adapter with exactly-once behavior within the test process.

## Blockers before production

1. No Cloudflare account binding, deployed endpoint, real JWT test, remote hibernation evidence, Cloudflare analytics, Azerbaijan network measurement or Android physical-device test exists. Local loopback latency is not live latency.
2. The result outbox has no trusted Supabase delivery worker, retry policy or idempotent production database RPC. No production statistics or rewards are written. Exactly-once end-to-end rewards are therefore **not** established.
3. The current Unreal timeout path can stall on a tie-carry forbidden random move. The PoC filters forbidden choices. Product approval is needed for this parity change before integration. The prototype also omits the Unreal 1.8-second visual result hold and active disconnect presentation.
4. The `join_match` endpoint is gated by possession of an unpredictable 128-bit match ID, but there is no invitation/password policy, room listing or abuse protection beyond per-connection message limits. Define the friend-room product flow and edge rate limits before opening Internet access.
5. The production Unreal adapter and dual-mode regression suite do not exist. No Unreal source or assets were modified.
6. Production observability, alerting, backup/recovery drills, fault injection, long-running load, key-rotation rehearsal and account-ban/revocation policy are not implemented. Existing WebSockets trust a token until its expiry; urgent revocation would need a separate mechanism.
7. Supabase Auth `/user` verification for HS256 is a remote call on every HTTP request, including action fallback, and may add latency or trigger rate limits. Prefer asymmetric signing after confirming project configuration through an authorized migration.

## Manual configuration after separate authorization

Create the Cloudflare Worker and SQLite Durable Object migration, bind a domain/WSS endpoint, verify project JWT signing mode, configure edge abuse limits and monitoring, establish a trusted Supabase finalization RPC with a unique finalization key, then run a small deployed test and measure request, duration, rows, alarms, storage and Auth calls. No secret or billing configuration was changed during this PoC.

The architecture is technically promising for a turn-based game and likely cheaper than an always-on dedicated Unreal server under the documented hibernation assumptions. It is not production-ready. Proceed with a controlled pilot only after the blockers above are resolved and the rule discrepancy is approved.
