# Phase 6A — local performance nəticələri

Tarix: 15 oktyabr 2026 (Bakı). Environment: Windows local Wrangler/Miniflare fixture, loopback, synthetic identities. Bu rəqəmlər Cloudflare capacity və ya production SLO deyil.

## Ölçülən run

1 match / 4 client, reconnect-all:

- 8/8 WebSocket connect/reconnect uğurlu, 0 failed.
- 39 HTTP calls; 16 incoming event frames.
- 13 accepted actions; 1 duplicate, 1 stale, 1 illegal reject; race exactly one accepted.
- 4/4 private snapshots PASS; 0 privacy failures, 0 errors.
- Latency p50/p95/p99 ms: move 24.00 / 24.00 / 24.00; action 17.89 / 39.46 / 39.46; reconnect 16.93 / 46.09 / 46.09; WS connect 26.53 / 46.09 / 46.09; propagation 22.80 / 22.80 / 22.80.
- Client CPU 125 ms user, 15 ms system; sampled process RSS peak 72,642,560 bytes; wall 684.9 ms.

## Scale scenarios

5/25/50 runs could not pass beyond one created match: test fixture authorized only four synthetic identities and one active match. They returned create_http_403 for additional match owners; at 50, reused local sessions also contaminated one later attempt. These are BLOCKED, not successful load tests. 250 matches / 1,000 clients NOT EXECUTED.

The 1-match figures do not measure DO internal requests, CPU/GB-s, rows, Cloudflare network, or server RSS. Scaled request arithmetic is documented as calculated-only in PHASE57_COST_AND_QUOTA.md. Needed next is a dedicated safe multi-identity local fixture setup with isolated namespaces, plus a stated hardware/environment record before claiming scale results.
