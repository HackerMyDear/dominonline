# Phase 4 — disabled Cloudflare deployment

Phase 5 readiness: **NO-GO for activation; the deployed pilot remains disabled.** [PHASE5_READINESS.md](PHASE5_READINESS.md) records read-only checks, the local disabled-alarm data-preservation failure, real-session limitations and manual blockers. [PHASE5_OPERATOR_RUNBOOK.md](PHASE5_OPERATOR_RUNBOOK.md) contains future operator procedures; its cloud-write commands were not executed.

Phase 4 update: the isolated Worker is now deployed **disabled**, with `PILOT_ENABLED=false`. Actual URL, version IDs, migrations, live checks and remaining activation blockers: [PHASE4_DISABLED_DEPLOYMENT.md](PHASE4_DISABLED_DEPLOYMENT.md). No live multiplayer pilot is enabled.

Earlier Azerbaijani preparation report: [PHASE3_PILOT_REPORT.md](PHASE3_PILOT_REPORT.md). Supabase configuration and remaining live-auth checks: [SUPABASE_AUTH_SETUP.md](SUPABASE_AUTH_SETUP.md). Deployment/rollback: [MANUAL_PILOT_DEPLOYMENT.md](MANUAL_PILOT_DEPLOYMENT.md). Azerbaijan test plan: [REAL_NETWORK_TEST_PLAN.md](REAL_NETWORK_TEST_PLAN.md). Usage/cost controls: [PILOT_MONITORING.md](PILOT_MONITORING.md). Earlier machine results: [PHASE3_RESULTS.json](PHASE3_RESULTS.json). The Phase 3 reports below predate the first disabled deployment.

# DOMINONLINE Cloudflare multiplayer proof of concept

This directory is an isolated, locally tested turn-based backend. It does not replace the existing Unreal listen server or Supabase room directory. No cloud resources were created.

The production entrypoint is `src/worker.ts`; the deliberately permissive identity fixture is `test/fixture-worker.ts` and is reachable only through `wrangler.test.jsonc` in local tests. Never deploy the test configuration.

## Quick check

```powershell
npm install
npm run check
npm test
npx wrangler deploy --dry-run
```

For local WebSocket and Durable Object tests, follow [LOCAL_SETUP.md](LOCAL_SETUP.md). The implementation contract and outstanding blockers are in [ARCHITECTURE.md](ARCHITECTURE.md), [DOMINO_RULES_CONTRACT.md](DOMINO_RULES_CONTRACT.md), [API_PROTOCOL.md](API_PROTOCOL.md), [TEST_REPORT.md](TEST_REPORT.md), [COST_ESTIMATE.md](COST_ESTIMATE.md), [UNREAL_INTEGRATION_PLAN.md](UNREAL_INTEGRATION_PLAN.md), and [PRODUCTION_READINESS.md](PRODUCTION_READINESS.md). The complete created-file list is [FILE_MANIFEST.md](FILE_MANIFEST.md).

## Phase 2 verification

Current Azerbaijani findings, exact parity limits and pilot decision: [PHASE2_VERIFICATION.md](PHASE2_VERIFICATION.md). Executed measurements: [PHASE2_RESULTS.json](PHASE2_RESULTS.json). Original 16 tests plus 19 new test groups pass. No Unreal source changes or live deployment were performed.
