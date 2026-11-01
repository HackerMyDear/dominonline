# Phase 6B — gələcək live four-player pilot planı

Tarix: 15 oktyabr 2026 (Bakı). PLAN ONLY — no live pilot was executed or authorized.

## Entry gate

All items must be evidenced before proposing activation: Stage B allowlist candidate and verified deployment; live safe disabled smoke; real admin login proof; security review including Origin/preview/public ingress; four distinct authorized Supabase accounts; billing/quota review; dashboards/alerts; successful local 4-client scenario and required scale decision; operator on call; written emergency stop rehearsal; separate explicit activation authorization. Current overall result is NO-GO.

## Future 4-player matrix

| Run | Operation | Expected evidence |
|---|---|---|
| 1 | Four users independently sign in on four sessions/devices | sanitized identity membership only |
| 2 | Owner creates, remaining accounts join and take seats | four distinct seats; no duplicate assignment |
| 3 | All ready, start, legal left/right and double moves | server version progression and no hand disclosure |
| 4 | Invalid tile, out-of-turn action, legal PASS, timeout | expected reject/advance; consistent score |
| 5 | Complete rounds/team score/full match | final public state and persistence evidence |
| 6 | One, two, creator, then all players disconnect/reconnect | same seats, no duplicate moves/score, fresh private snapshots |
| 7 | Disable pilot under incident procedure | HTTP and WS return pilot_disabled; no new gameplay |
| 8 | Post-disable observe DO alarms/metrics | no mutation storm; safe state retained |

Do not run this matrix until activation is separately approved. Avoid public load test; one four-player controlled match only after all gates.

## Data handling

No credentials/tokens/hands in reports. Record UTC/Baku time, deployment version, sanitized account-set checksum, status codes, state versions, aggregate latency and stop result. Real account IDs remain in protected operational material, not chat.
