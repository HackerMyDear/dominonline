# MASTER 9.7 — Cloudflare Staging Round-End Privacy Fix

**Status:** source fix and local verification PASS. Staging deployment NOT AUTHORIZED and NOT PERFORMED.

## Finding and fix

`settle()` previously copied every player’s remaining tile IDs into `lastRound.players[*].hand`. `publicState()` then returned `m.lastRound` directly. `MatchDurableObject.difference()` builds WebSocket event patches from `publicState()`, while HTTP snapshots, WebSocket connection snapshots, reconnect snapshots, and deal-time private snapshots use `privateState()`, which also embeds `publicState()`. This exposed final hands at round completion through both snapshots and broadcast events.

The Worker now stores only `{ seat, points, pips }` in newly generated `lastRound.players`. Scoring still reads the complete internal `Match.hands` arrays, and those arrays remain in Durable Object state for authoritative play and each member’s own private snapshot. `publicState()` also applies an allowlist to `lastRound` and its nested fields. That projection redacts old persisted summaries that still contain `hand`, UUID, token, or unknown fields. It preserves optional fields as optional for older pre-GAME-003 states.

The separate member-authorized `/result` response does not carry `lastRound` and was not changed. It is not broadcast as a public snapshot or event.

## Projection audit

| Path | Projection | Result |
|---|---|---|
| HTTP `GET /snapshot` | `privateState()` → `publicState()` plus the authenticated member’s own hand | PASS: public summary redacted; private hand remains per-member |
| WebSocket connection and reconnect snapshots | `privateState()` → `publicState()` plus the authenticated member’s own hand | PASS: old persisted hand fields are removed |
| WebSocket `get_snapshot` and deal-time `private_snapshot` | Same `privateState()` projection | PASS: same redaction and own-hand delivery |
| WebSocket event patches | `difference()` compares two `publicState()` projections | PASS: round-end event contains only the approved summary |
| Public player list | `publicState()` maps members to seat/readiness/display name | PASS: account UUIDs and session credentials are omitted |

No password, JWT, refresh token, ticket, or private hand value is written to logs or report evidence. Tests use synthetic account IDs and non-secret sentinels.

## Changed files

- `Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts` — remove raw hands from newly stored round summaries and add a safe legacy-aware public projection.
- `Backend/CloudflareMultiplayerPoC/test/reliability.test.ts` — add normal finish, blocked finish, legacy reconnect, older optional-field, four-player broadcast, and new-deal private-snapshot regressions.
- `Backend/CloudflareMultiplayerPoC/API_PROTOCOL.md` — document the public `{ seat, points, pips }` contract.
- `MASTER_9_7_STAGING_ROUND_PRIVACY_FIX_REPORT.md` — this report and the staging rollout/rollback plan.

No Unreal source change was needed. Its existing protocol validator already accepts only resolved player entries with `seat`, `points`, and `pips`, and rejects raw hands.

## Verification

| Check | Result | Evidence |
|---|---|---|
| TypeScript check | **PASS** | `npm run check` (`tsc --noEmit`) |
| Focused Durable Object/reliability tests | **PASS** | 16/16, including five new projection/privacy regressions and existing tickets, duplicate-session, and reconnect coverage |
| Full backend suite | **PASS** | `npm test`: native C++ rule harness built; 116/116 tests passed, 0 failed |
| Staging build policy | **PASS** | `npm run pilot:check -- wrangler.staging.jsonc`: `src/worker.ts`, 0 test imports, 105,874-byte bundle |
| Unreal protocol regressions | **PASS** | `tools/validate_master96_regressions.ps1`: 18 passed, 2 passed with warnings, 20 total, 0 failed; `Saved/Master9_6/Regression-f387ef313007401f8c522df25bf13bea` |
| Live staging Worker after this fix | **NOT TESTED** | No deployment was authorized or attempted |
| Production and existing pilot preservation | **PASS — no operation issued** | No Cloudflare or Supabase mutation was performed by this task |

The backend tests cover normal round scoring (base 22 in the fixture), blocked-round scoring (base 18), HTTP snapshots, legacy reconnect snapshots, a four-player WebSocket broadcast, and the subsequent deal-time private snapshots. They confirm that each player receives only their own private hand. Existing local auth, allowlist, room admission, ticket, session-fencing, and reconnect tests also pass. These are local signed-fixture tests; they do not prove the newly fixed code is live in Cloudflare.

## Staging deployment readiness

The source passes the staging build policy and all local regressions. **The code is ready for an isolated staging rollout after explicit deployment approval and a refreshed Cloudflare preflight.** The currently deployed staging Worker has not received this fix; do not test a round through completion against it until the fix is deployed.

Target remains only `dominonline-multiplayer-staging` at `https://dominonline-multiplayer-staging.poslandika.workers.dev`, using `Backend/CloudflareMultiplayerPoC/wrangler.staging.jsonc` (Cloudflare account `2626ba6ac36db4e82f6338fb8b4b56d3`, Supabase staging project `hlqwjmijgnodkrzsabpm`). The configuration keeps preview URLs off, has no custom routes, and owns the existing `MATCHES` and `PILOT_GUARD` SQLite bindings. The last recorded namespace IDs are `cdd278aa6f8c46a29f9fbc22cc4e8dde` (`MatchDurableObject`) and `4daf32d0bca54586b5fd2c8a66441623` (`PilotGuard`); recheck ownership and bindings before rollout. This code change adds no Durable Object class or migration. Preserve both staging namespaces and the separate `dominonline-secure-pilot` Worker/namespaces.

Before an approved rollout, refresh the target and current version from Cloudflare and confirm Wrangler is still authorized for the staging account. The last recorded version in the MASTER 9.2 report is `8c5bb781-d42e-41ad-9ff7-e0439640736f`; treat it as a historical reference and verify the current version with Wrangler before using it as a rollback target.

From `Backend/CloudflareMultiplayerPoC`, after approval and a maintenance window with active clients out:

```powershell
npm run pilot:check -- wrangler.staging.jsonc
& .\node_modules\.bin\wrangler.cmd whoami --config wrangler.staging.jsonc
& .\node_modules\.bin\wrangler.cmd versions list --config wrangler.staging.jsonc
& .\node_modules\.bin\wrangler.cmd deployments list --config wrangler.staging.jsonc
& .\node_modules\.bin\wrangler.cmd deploy --config wrangler.staging.jsonc
& .\node_modules\.bin\wrangler.cmd versions list --config wrangler.staging.jsonc
& .\node_modules\.bin\wrangler.cmd deployments list --config wrangler.staging.jsonc
```

Record the new staging-only deployment/version IDs. Then run the established staging remote acceptance and verify round-end snapshot, reconnect, and four-socket broadcast behavior against the deployed version. Do not report those live checks as PASS until measured after deployment.

## Rollback

If a staging regression appears, stop active clients and disable only the staging admission secret first:

```powershell
Push-Location 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'
& '.\tools\provision_master92_cloudflare_secrets.ps1' -Mode Disable
Pop-Location
```

Replace the placeholder with a verified version ID belonging to `dominonline-multiplayer-staging`. After confirming staging admissions fail closed, run:

```powershell
Push-Location 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Backend\CloudflareMultiplayerPoC'
& .\node_modules\.bin\wrangler.cmd rollback <VERIFIED_STAGING_VERSION_ID> --config wrangler.staging.jsonc --name dominonline-multiplayer-staging --message 'MASTER 9.7 staging privacy fix rollback'
Pop-Location
```

The pre-fix staging version is known to have the round-end disclosure. Keep `PILOT_ENABLED=false` after rollback; do not resume online rounds on that version. Verify `/health` and the disabled admission response, then forward-fix and redeploy the staging Worker. This rollout changes no Durable Object schema, so there is no namespace or data deletion in the rollback plan. Never select a production or pilot version.

## Not performed

No Worker deployment/rollback, secret change, route change, migration, namespace operation, Supabase operation, production/pilot change, billing change, Android build, or installation was performed. A separate explicit approval is still required before the Cloudflare deployment.

## MASTER 9.8 deployment addendum — 2026-10-21

The project manager later authorized the isolated staging deployment. The privacy fix was deployed only to `dominonline-multiplayer-staging` as version `8483b2ac-e6e3-42e6-a16b-a94304b54e85` (100% traffic). Post-deploy HTTPS health returned 200; missing bearer and malformed JWT probes returned 401. The existing pilot remained disabled and its deployed versions were unchanged. The 13-account remote acceptance has not been rerun because the private credential prompt received no input, and post-deploy round-end HTTP/WebSocket privacy remains untested. See `MASTER_9_8_STAGING_DEPLOYMENT_REPORT.md` for APK and full preflight evidence.
