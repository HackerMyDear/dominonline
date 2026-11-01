# MASTER 9.0 — staging preparation and authorization boundary

Date: 2026-10-19, Asia/Baku. **PASS — local preparation checks. NOT TESTED — deployment. BLOCKED — remote activation.** No remote command in this document was executed.

## Isolation and configuration

`wrangler.staging.jsonc` selects a separate Worker, `dominonline-multiplayer-staging`, and its own `MatchDurableObject` / `PilotGuard` bindings. There is no `script_name` or remote environment binding to a production Worker. A distinct Worker name is essential; duplicating binding names alone does not isolate storage. A separate staging Cloudflare account is preferable; if sharing an account, verify Worker/namespace identifiers and permissions before any deployment. [Cloudflare DO environment isolation](https://developers.cloudflare.com/durable-objects/reference/environments/)

The config preserves the existing migration chain `v1` then `v2-pilot-guard` for SQLite classes. Do not rename/delete/recreate production namespaces or edit an applied migration tag. For the fresh staging Worker, verify the class exports and planned new namespace identities; for an existing staging Worker compare its actual applied migration history first. No migration was applied here.

`workers_dev=false`, `preview_urls=false`, and `routes=[]` leave no configured public entry point. This file deliberately cannot serve the internet test as delivered. Keep them that way until separately authorized publishing of a reviewed HTTPS hostname. Planned origin format: `https://dominonline-staging.<owned-domain>`; no real hostname/account was selected. WSS uses the same origin and `/matches/<matchId>/ws`.

Variables: `SUPABASE_URL` and `SUPABASE_PUBLISHABLE_KEY` are placeholders for a **different staging auth project**, with `PILOT_MAX_ACTIVE_MATCHES=1`. Never copy production provider URLs/keys or production allowlist/session material. Use the staging project's public publishable key, never a service-role key in the client/Worker configuration.

`PILOT_ENABLED`, `PILOT_ALLOWLIST`, and `PILOT_IP_HASH_KEY` are deliberately **absent**, not enabled variables. The existing runtime fails closed until explicitly activated with approved secret configuration. An independent active staging test needs a separate activation authorization because the existing gate is shared in name with the pilot gate; this task does not set it. No secret files were opened, copied, created or uploaded.

## Client modes

`[Dominonline.Online] Environment=LocalDevelopment, BaseUrl=` is explicit in project defaults and Android defaults. Ordinary builds have no remote online endpoint. Existing M6/M8 Editor automation can reach only `http://127.0.0.1:18786` with its compile/platform/fixture guards; physical Android has no cleartext exception.

For a future **Staging** build, fill the reviewed exact HTTPS origin in `DominoOnlineEndpoint::CompiledStagingBaseUrl` and match it in config with `Environment=Staging`. Both configuration and compile-time pin must match. Header-only tickets and HTTPS→WSS remain in the existing transport. `Production`, missing pin, another config origin, direct transport entry with another URL, cleartext remote URLs, credential/query/path pins and Shipping/Test builds are refused. No secret enters the client. A separate staging-capable APK build still requires APK authorization.

Production stays disabled; this is not a production rollout toggle. The current pin is empty. Do not set an arbitrary Worker hostname merely to get past the gate. Re-run endpoint tests when preparing a real staging pin.

## Security review and remaining gates

**PASS — local code inspection and existing tests:** provider ES256/RS256 trusted JWKS signature and kid checks, expected issuer `<staging-auth-origin>/auth/v1`, audience `authenticated`, role/UUID/expiry validation. Legacy HS256 requires provider `/auth/v1/user`; asymmetric failure does not fall back. Existing tests use isolated keys/identities and mock outbound fetch, not real provider credentials.

**BLOCKED — live identity/revocation acceptance:** verify staging real provider sign-in, signing-key rotation, session expiry/revocation and reconnect identity. Asymmetric JWT verification alone does not prove immediate provider session revocation; no session revocation hook was added in this preparation. Do not disable authentication for testing.

Existing restrictions to retain: four allowlisted identities, four room seats, one active room by default (only 1/2 supported by policy), preauth hashed ingress rate bucket, user/room resource budgets, bounded body parsing, 4096-byte default protocol frame/body limit where used, one-use 64-hex WebSocket ticket, no credential query strings, owner-only snapshots, revision fencing/idempotent receipts and bounded retention. Check each route's actual parser limit before expanding any payload.

Relevant current budgets: HTTP 60/min/user; joins 6/min and 12/10 min/user; ticket requests 6/min and 30/hour/user; upgrades 6/min and 20/hour/user; gameplay 8/sec and 120/min/user. Four active clients plus recovery must be scheduled within these limits. `CF-Connecting-IP` is trusted only from real Cloudflare ingress, hashed with a dedicated staging secret; client-supplied spoofing is not permitted remotely. No cap was widened here.

Keep raw observability disabled as required by the existing build checker: provider tokens, tickets and private hands must not leak through request headers/bodies. Before activation, prepare sanitized logs/metrics with run ID, pseudonymous connection ID, operation/error code, state version and timing only, plus retention/access controls and alert ownership. Measure upgrade/ack/recovery failures, 429/5xx, active rooms/DO count, request CPU, WS duration/messages and storage. Do not turn on raw `tail`/request logging with real credentials to compensate for missing telemetry.

**BLOCKED — real rewards/persistence:** trusted server result authority/outbox consumer, transactionally applied account updates, unique receipt/duplicate reward prevention, account isolation, result integrity, provider SQL/RLS and secure persistence still require separate integration and isolated-provider validation. Local mock ledgers are not authority to write production balances.

## Local commands executed safely

From `Backend/CloudflareMultiplayerPoC`:

```powershell
& 'C:/Program Files/nodejs/npm.cmd' run check
& 'C:/Program Files/nodejs/node.exe' scripts/staging-preflight.mjs
```

The preflight reads the config, checks staging separation/no routes/no remote DO references, and uses esbuild **in memory**, with no Wrangler invocation or upload. It verifies the production Worker dependency graph has no test imports/bypass marker. This is not an Android cook, a Cloudflare deployment or a live auth test.

The full local backend suite and native client evidence are indexed in `MASTER_9_0_ANDROID_STAGING_REPORT.md` and `Saved/Master9/`. Synthetic local fixture activation is isolated in Miniflare memory and does not enable a deployed pilot.

## Future remote procedure — documentation only

**BLOCKED — separate user authorization before executing deployment, remote secrets, publishing or activation.** Review the exact filled staging config, account ID, auth project, hostname, costs, rollback version and allowed participants first. This task does not request blanket production access.

After that authorization, use the installed/pinned Wrangler from this backend directory and explicitly pass the staging config on every command:

```powershell
# READ-ONLY account check; not run in MASTER 9 preparation:
& './node_modules/.bin/wrangler.cmd' whoami
# DEPLOYMENT MUTATION; only after separate authorization and review:
& './node_modules/.bin/wrangler.cmd' deploy --config wrangler.staging.jsonc
# Inspect resulting staging version/deployment identities:
& './node_modules/.bin/wrangler.cmd' versions list --config wrangler.staging.jsonc
& './node_modules/.bin/wrangler.cmd' deployments list --config wrangler.staging.jsonc
```

Do not run bare `wrangler deploy`, copy production secrets or add a public route without its explicit review. Secret provisioning must target this exact staging config/account, use secure prompts or a secret manager, never command-line secret literals or checked-in `.dev.vars`. Keep activation absent until the separate active test is approved. Publishing the reviewed DNS/TLS route is another remote change covered by that approval, not a local readiness check.

Once publishing/activation is explicitly authorized and complete: inspect TLS chain; GET `/health` for protocol 1; verify missing/invalid auth and a fifth identity fail without a state leak; verify permitted identities' authenticated create/join/ticket; confirm 101 upgrade and one-use ticket replay rejection; run the four-network plan. No remote verification request was made in this preparation.

Record a known-good staging version and its config/source hashes before updating. Emergency response: disable/withdraw the staging entry point and activation using the authorized operator procedure; preserve evidence; stop new admissions. For a compatible code-only rollback:

```powershell
# REMOTE MUTATION; only after separate authorization:
& './node_modules/.bin/wrangler.cmd' rollback '<KNOWN_GOOD_STAGING_VERSION_ID>' --config wrangler.staging.jsonc
```

Rollback is not a storage restore. Durable Object lifecycle migrations can prevent version rollback, and stored state may require forward-compatible code. Do not delete namespaces to recover. First-deployment failure has no earlier staging version: withdraw ingress/activation and fix forward. Re-test ownership/revision/idempotency after any rollback. [Cloudflare rollback limitations](https://developers.cloudflare.com/workers/versions-and-deployments/rollbacks/)

## Cost and acceptance

No paid resources were created and no billing API was queried. Use one room, four allowlisted users and bounded sessions initially. Before activation, inspect the actual account's Workers/DO plan, current pricing/quotas, storage/WS duration accounting and configure usage alerts/budget ownership. Existing cost documents are historical; no new price or free-tier capacity is asserted. Room caps/rate limits are resource controls, not a billing hard cap.

Remote deployment, DNS/TLS, real JWTs/revocation, independent networks, mobile carrier WSS, long WAN soak, operational telemetry and billing/rollback acceptance remain NOT TESTED or BLOCKED as applicable. General ECONNRESET remains UNRESOLVED.
