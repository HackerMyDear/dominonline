# MASTER 9.0 — cross-network multiplayer validation

Date: 2026-10-19, Asia/Baku.

**BLOCKED — secure staging activation, exact client pin and separate deployment authorization. NOT TESTED — independent-network acceptance.** Localhost results do not satisfy this plan.

## Participants and prerequisites

- Player 1: HONOR MAGIC5 PRO on home Wi-Fi.
- Player 2: another device on a different Wi-Fi/ISP.
- Player 3: mobile data, preferably a different carrier/ISP; HONOR can occupy this seat in a repeat run.
- Player 4: another separate internet connection. Four clients on one PC, one LAN or one phone hotspot do not constitute four independent paths.

Record participant aliases, client builds/hashes/platforms, actual Android/MagicOS version, RHI/profile where Android, network access type, start time and run ID. Do not collect passwords, JWTs, full private hands or personal public IPs in the shared report. Use four allowlisted staging identities from an isolated auth project. Production rewards/balances must remain untouched.

Require HTTPS/WSS with normal certificate verification, a reviewed staging Worker/DO identity, protocol-compatible builds, validated provider JWKS/issuer/audience, server time, rollback owner and a private log destination. The current Worker and client are deliberately disabled for this test. Do not bypass auth, widen rate limits or expose a tunnel to proceed.

## Four-player run

1. Authenticate separately. Check issuer/audience and identity ownership server-side without logging tokens. Reject an expired/revoked/foreign-provider token and a non-allowlisted fifth identity using isolated test accounts.
2. Player 1 creates the room; share its code manually. Players 2–4 join using existing UI. Confirm four unique seats and team pairing 0/2 versus 1/3. Only the host may start after four ready humans; no bot fills a missing online seat.
3. Start a match. Confirm each sees exactly their own seven tiles and other players' counts only. Check the 28-tile conservation privately in isolated instrumentation; do not reveal hands to other players.
4. Play a complete multi-hand match through normal UI. Include first legal move/initial 13 rule, both endpoints, asymmetric and double tiles, legal PASS, illegal actions, timeout and hand-end scoring. Record revisions and action IDs, not exact concealed hand contents.
5. After each acknowledged action, compare public match ID, revision, active seat, board sequence, hand counts and score across all four clients. UI, server and acknowledgment observations must agree. A retry with the same action ID must not apply twice.
6. Complete at least one whole match and compare hand summaries, final winner, scores, extended target decisions and final result identity on all clients. Rewards remain isolated fixtures until trusted provider persistence is separately validated.
7. Return all four to menu; verify socket/pending/lobby/private state cleanup. Create a fresh room with the same clients and repeat at least one hand.

## Fault and lifecycle matrix

Apply one fault at a time while peers remain connected. Rotate the affected seat. Cover before first move, own turn, other turn, just after release with acknowledgment pending, hand-end and match-end.

- Wi-Fi loss and carrier loss for 5/15/45 seconds; airplane mode; Wi-Fi connected but internet unavailable.
- HONOR Wi-Fi→mobile→different Wi-Fi and reverse switching. Record actual interface, not merely the Wi-Fi icon.
- Background/lock 5/30/100 seconds; resumed process versus killed/restarted process must be distinct scenarios. Automatic process-death recovery is currently BLOCKED; verify safe fallback and fresh authentication instead of claiming same-seat recovery.
- Pending-move reconnect: new socket/ticket/connection generation, same owner/match, authoritative snapshot and idempotent retry. No input before private-hand synchronization. No stale socket command accepted after replacement.
- >90-second interruption / exhausted attempts: clear failure banner and functioning menu, no endless spinner. Follow actual server retention/rate policy; do not assume every match state uses the LAN reservation duration.
- Separately authorized staging Worker restart/version rollback and network proxy/captive portal/TLS failure. These cases are NOT TESTED here and cannot be simulated by local success.

Keep retry spacing within existing per-user ticket and upgrade budgets. Rate-limited recovery must expose a recoverable error and respect Retry-After. Never forge Cloudflare ingress headers from a real client.

## Measurements and decision

Measure initial HTTPS auth/room latency and WSS ticket-to-first-snapshot time; connection success numerator/denominator; reconnect successes/attempts and elapsed outage/restoration-to-synchronized durations; disconnects per player-hour; structured error counts/denominators; action submission→authoritative acknowledgment latency p50/p95/max; public revision agreement after quiescence; duplicate action/reward count. For network RTT, use a documented request/response probe with monotonic timing and a known server response; action acknowledgment includes processing and is not pure RTT. No new ping protocol is assumed.

Warm each connection, then collect at least 20 minutes including a full match and planned faults. Record raw samples, clock sources, network switches, backend/client versions and exclusions such as loading/intentional outages. Never mix intentional disconnects with spontaneous disconnect frequency without labeling them.

PASS requires actual four-independent-path evidence for authentication, room/lobby/start, private-hand isolation, legal gameplay/PASS/scoring, synchronized results, bounded reconnection and cleanup. A broken ownership, duplicate action, leaked hand, invalid score or silent production write is FAIL. Missing credentials/deployment/participants are BLOCKED; unrun scenarios are NOT TESTED; unexplained general ECONNRESET remains UNRESOLVED.

Evidence package: private per-client logs/video, sanitized server events, build/config hashes, network aliases, per-step allowed statuses, metric samples and a concise discrepancy log. Use the HONOR device plan for physical touch, cutouts, 3D preview and 30/60 FPS/thermal testing.
