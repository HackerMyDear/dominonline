# Phase 6B — rollback checklist

Tarix: 15 oktyabr 2026 (Bakı). Prepared only; no production rollback performed.

## Incident stop

- [ ] Incident owner calls stop; stop new sessions and preserve UTC/time/version evidence.
- [ ] Use separately authorized secret/version operation to set PILOT_ENABLED false.
- [ ] Prefer staged secret candidate plus reviewed promotion; ordinary secret put can deploy immediately.
- [ ] Verify HTTP create/snapshot/action/ticket 503 pilot_disabled.
- [ ] Verify WebSocket gets 503 and no 101 upgrade.
- [ ] Confirm active deployment/version and traffic; review worker/DO/SQLite errors.
- [ ] Observe alarms after disable; do not mutate match state, run migrations, or delete evidence.

## Recovery

- [ ] Determine whether issue is secret config, code version, dependency or live data; don't assume code rollback restores secrets.
- [ ] Keep the safe Phase 5.1/5.2 alarm behavior. Do not restore the older version with the disabled-alarm data-preservation defect.
- [ ] Restore allowlist only from separately approved canonical source/hash; secret readback is unavailable.
- [ ] Stage and review a candidate version; require separate approval to promote.
- [ ] Re-run disabled HTTP/WS smoke, metadata check and monitoring before any pilot proposal.
- [ ] Leave PILOT_ENABLED false and activation NOT AUTHORIZED until a fresh go decision.

Full runbook: PHASE57_EMERGENCY_ROLLBACK.md. This checklist authorizes no secret/deploy operation.
