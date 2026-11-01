# Phase 6B — activation checklist

Tarix: 15 oktyabr 2026 (Bakı). Current result: NOT AUTHORIZED. Do not treat this checklist as permission.

## Before asking for activation

- [ ] Stage B allowlist update and deployment verified; no secret content in logs.
- [ ] PILOT_ENABLED remains false until separately authorized activation window.
- [ ] Real Supabase login and correct admin/allowlist evidence available.
- [ ] Security review signs off workers.dev/preview/version URLs/routes, Origin policy, limits and private-hand handling.
- [ ] Four real authorized accounts and four independent sessions/devices ready.
- [ ] Billing tier/quota/cost forecast reviewed.
- [ ] Monitoring dashboards, alert route, incident owner and privacy-safe logs confirmed.
- [ ] 1/4 local test PASS; known scale blocker explicitly accepted or resolved.
- [ ] Emergency disable/recovery procedure reviewed against current deployment; known safe DO code version identified.
- [ ] Pilot scope, window, match target, retention and stop conditions recorded.

## During separately authorized activation

- [ ] Obtain fresh explicit authorization for secret/deployment mutation and activation.
- [ ] Promote only reviewed candidate; verify deployment ID/version and 100% traffic explicitly.
- [ ] Enable pilot only for approved window and account set.
- [ ] Start exactly one four-player test; stop new admission after it.
- [ ] Watch auth, request errors, DO/SQLite alarms, reconnects, latency and quota.
- [ ] Stop immediately on privacy, integrity, auth, error-rate or quota incident.

## After run

- [ ] Disable under approved change path; verify HTTP/WS 503 pilot_disabled.
- [ ] Confirm no match cleanup/mutation storm and review safe telemetry.
- [ ] Record sanitized outcome and follow-up owner.

Every unchecked item is a stop. The current unchecked set is not ready to activate.
