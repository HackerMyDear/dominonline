# DOMINONLINE — MASTER 9.1 staging deployment report

Date: **2026-10-19, Asia/Baku**. Project: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline`.

**BLOCKED — staging deployment. Production: NO-GO.** Isolated staging deployment is authorized, but the mandatory gate is incomplete. No staging Worker, namespace, version, public endpoint or remote secret was created or changed. No Supabase write, balance change, production deployment, Android build/sign/install, publication or destructive Git operation was performed.

The existing Cloudflare account and account subdomain were verified. No staging Worker exists in that account. No isolated staging Supabase project or four staging identities are configured locally; their existence elsewhere in the Supabase dashboard is NOT TESTED. The exact missing inputs and dashboard procedures are in [MASTER_9_1_STAGING_SETUP.md](Backend/CloudflareMultiplayerPoC/MASTER_9_1_STAGING_SETUP.md).

## 1. Security preflight

**PASS — bounded local checks; BLOCKED — mandatory live staging acceptance.** Reviewed MASTER 8.0 / 9.0 reports, staging config/runbook/cross-network plan, Worker/DO/auth/policy code, and the specified Unreal endpoint/transport/subsystem files.

- **PASS — planned storage isolation.** Unique Worker `dominonline-multiplayer-staging`; self-owned `MATCHES → MatchDurableObject` and `PILOT_GUARD → PilotGuard`. No `script_name`, remote environment, production namespace ID, production provider URL or production secret value is referenced by the staging config. Actual new namespace ownership cannot be verified until controlled creation.
- **PASS — existing pilot remains disabled.** A fresh HTTPS GET `/matches` on the existing pilot returned `503 {"error":"pilot_disabled"}` with normal TLS validation. No bearer credential or create/action body was sent. This confirms effective disabled behavior, not a readback of a secret's literal value.
- **PASS — fixture exclusion.** In-memory production-entry bundle: **104,686 bytes**, **zero test imports**. Raw observability remains disabled in staging config. No development auth bypass is added to deployable code.
- **FAIL — initial HTTP scheme probe; PASS — local remediation.** Production Worker initially accepted an authenticated cleartext HTTP create and allocated a local fixture room. It now returns `403 https_required` before credential processing/auth/DO/state allocation, including requests spoofing `X-Forwarded-Proto`. It does not redirect credential-bearing requests. Local HTTPS admission and WSS upgrade remain functional. Remote TLS is NOT TESTED.
- **PASS — existing local auth tests.** ES256/RS256 trusted JWKS, required `kid`, issuer/audience/role/subject/expiry, untrusted key URL rejection, legacy provider `/user` checks and fail-closed errors. These use in-memory keys and mocked providers, never staging-account acceptance evidence.
- **BLOCKED — intended real provider/session verification.** Actual staging URL, public signing-key metadata, real sign-in sessions and allowed identities are missing. Audience `authenticated` is the code's expected value, not a claim about an unconfigured provider. Asymmetric JWT verification alone does not establish immediate session revocation; live rotation/expiry/revocation/reconnect acceptance remains required.
- **PASS — local admission/ownership/privacy tests.** Non-allowlisted signed users cannot create/join/act/get tickets/snapshots/WS. Host/seat/turn/tile ownership, own-hand-only snapshots, obsolete-session fencing and idempotent actions remain enforced.
- **PASS — bounded tickets/resources.** Tickets are random 64-hex values, SHA-256 stored, valid for 60 seconds and atomically single-use, bound to verified user/auth expiry. Query credentials are rejected. Four-user allowlist, four seats, one active room in staging, fixed-cardinality preauth limits, user action/recovery limits, bounded parsing/receipts and retention remain intact.
- **PASS — source logging/privacy scope.** No credential/hand logging was added to server code. Staging raw observability remains off. **BLOCKED — operational readiness:** sanitized telemetry, retention/access/alert owner and billing/quota review remain incomplete.

Evidence: `Saved/Master9_1/http-ingress-probe.json` preserves the initial FAIL; `http-ingress-probe-after.json` records HTTP 403/no allocation and HTTPS 200/allocation in isolated Miniflare. `local-staging-preflight-verified.log`, `resource-inventory.json` and test logs support the other bounded results.

## 2. Cloudflare account and resource readiness

**PASS — login/read access.** Installed Wrangler **4.151.0** authenticated using its existing OAuth session. Verified account: **`2626ba6ac36db4e82f6338fb8b4b56d3`**. This non-secret ID is now pinned in `wrangler.staging.jsonc` to prevent implicit account selection.

**BLOCKED — deployment permission/plan review.** OAuth reports `user:read`, `offline_access`, `account:read`, `workers_scripts:write`. Wrangler warns about missing expected scopes, including `workers:write`. Read access succeeded; this does not prove or disprove all deployment permissions. No write was attempted as a permission test. Refresh the installed CLI's login privately and verify the intended account/permissions before deployment. Billing subscriptions GET returned **403, code 10000**; plan/quota/budget readiness needs dashboard verification. No paid upgrade was made or assumed. [Wrangler authentication](https://developers.cloudflare.com/workers/wrangler/commands/general/), [SQLite DO plan support](https://developers.cloudflare.com/durable-objects/platform/pricing/).

Actual remote inventory:

- Account script count: **1**, `dominonline-secure-pilot`; staging Worker **absent**. Staging version lookup returned **10007**; staging secret lookup also reported no Worker.
- Verified account workers.dev subdomain: **`poslandika`**. No full staging hostname is asserted.
- Existing pilot namespace `MATCHES`: **`799516f1c1d04ef4b27b00e0bba7356e`**, SQLite, script `dominonline-secure-pilot`, class `MatchDurableObject`.
- Existing pilot namespace `PILOT_GUARD`: **`4cb51e1e7da94303bd3df7f79a3a67aa`**, SQLite, script `dominonline-secure-pilot`, class `PilotGuard`.
- Existing pilot deployment: **`0ae66814-716c-4e46-9d39-b94956eb53db`**; **100%** version **`0b9b7a8f-fbf2-4061-b519-78efcf782d36`**. These are protection/baseline identifiers, never staging rollback targets.
- Proposed staging migration chain remains **`v1` / new SQLite `MatchDurableObject`**, then **`v2-pilot-guard` / new SQLite `PilotGuard`**. Classes are exported. No staging migration was applied. Its new IDs must differ from both pilot IDs above.

Independent code-name/storage bindings are the isolation mechanism; duplicate class/binding labels alone are insufficient. [Cloudflare DO isolation](https://developers.cloudflare.com/durable-objects/reference/environments/).

## 3. Actual deployment status

**BLOCKED — not executed.** No `deploy`, `versions upload/deploy`, `secret put`, route/domain change, migration application or Worker creation was executed. `workers_dev=false`, `preview_urls=false`, `routes=[]` remain. `PILOT_ENABLED`, `PILOT_ALLOWLIST`, `PILOT_IP_HASH_KEY` remain absent from staging config; missing activation fails closed.

The existing local preflight is a separation/bundle check, not a deployment-readiness certificate. Its output no longer lists deployment authorization as missing: that authorization has already been given for this isolated staging task. Provider, identities, secrets and live security evidence remain genuine blockers.

## 4. Staging endpoint and version

- Planned Worker name: **`dominonline-multiplayer-staging`** — existing project configuration, not an invented remote resource.
- Actual staging HTTPS origin: **BLOCKED — none deployed/verified**.
- Actual staging WSS origin/upgrade: **NOT TESTED**.
- Actual deployment/version IDs: **NOT TESTED — no deployment**.
- Actual staging DO namespace IDs and migration result: **NOT TESTED — no resources created**.

The account subdomain is verified, but a guessed composed URL is not a deployed staging origin. Capture the generated hostname and exact version from Cloudflare after the security-approved bootstrap, then verify TLS and record the origin before pinning a client. [workers.dev routing](https://developers.cloudflare.com/workers/configuration/routing/workers-dev/).

## 5. Authentication and WebSocket evidence

**PASS — fresh local TypeScript check and 96/96 backend tests**, zero failed/skipped/cancelled, approximately **18.24 seconds** for the final test run. The native C++ differential runner was freshly built into `Saved/Master9_1/Native`; prior runners were preserved. This is not an Android build.

The 94 existing tests plus two new gateway tests cover HTTP rejection/forged forwarded scheme, loopback-only adapter boundaries, authenticated room/ticket/101 upgrade, JWT failures, ticket replay/expiry, private snapshots, unauthorized membership, session fencing, move validation, SQLite transactions/restart/cleanup, disabled-state preservation and the existing bounded soak. New source changes do not change scoring or resource budgets.

Existing M6/M7/M8 native HTTP/WS harnesses now use `test/local-https-worker.ts`: a loopback-host-only TLS-termination model forwarding through the real authentication/authorization path. Production build checks exclude the entire test dependency graph. This is local transport support, not physical TLS or external-network evidence. Full native Unreal gameplay was **NOT TESTED anew** in MASTER 9.1.

**FAIL — initial hardened suite:** 96 passing assertions plus one file-level failure, from asynchronous `read ECONNRESET` after reading a rejected WebSocket upgrade as ordinary HTTP JSON. A focused repeat retained that failure. The final test separates denied-handshake status from ordinary HTTP body checks, consistent with the existing lifecycle contract; focused 4/4 and final 96/96 pass. No reset handler suppresses errors, and no retry masks the failed evidence.

Logs: `security-tests.log` (63/63 before changes); `backend-tests-final.log` (initial hardened failure); `gateway-hardening-verified.log` (failed focused repeat); `gateway-upgrade-lifecycle.log` (4/4); **`backend-tests-verified.log` (final 96/96)**; **`typecheck-verified.log`**.

**BLOCKED / NOT TESTED — real staging provider HTTP/WSS, key rotation, revoked sessions and authorized remote room lifecycle.** Synthetic fixtures cannot satisfy those checks.

## 6. Independent-network test results

**NOT TESTED — all staging remote smoke scenarios:** HTTPS reachability/certificate validation, invalid credential rejection, authorized room creation/join, WSS upgrade/snapshot, legal/illegal moves, reconnect and room cleanup. No staging endpoint exists to test.

**NOT TESTED — four actual independent-network clients and complete Domino 101 match.** No different-Wi-Fi/carrier/device evidence, RTT/ack samples, revision comparisons, hidden-hand inspection, network switch, final-result/menu evidence or device logs were collected. Same-machine Cloudflare metadata/disabled-pilot checks are not independent-network gameplay acceptance.

Use `MASTER_9_0_CROSS_NETWORK_TEST_PLAN.md` after the gate, staging build and four participants are ready. Record actual paths, build/version/hash, per-client timing/recovery/error denominators and a full match. Do not convert any historical localhost PASS into internet PASS.

## 7. Unreal staging client configuration

**BLOCKED — no verified staging origin/provider.** `CompiledStagingBaseUrl` remains empty; DefaultGame and Android config remain `LocalDevelopment` with empty `BaseUrl`. Existing exact HTTPS pin/config match, Production-disabled policy, Shipping/Test rejection, WSS/header ticket handling and normal certificate verification were preserved. No Unreal source/config was edited in this task.

**Additional concrete client blocker:** `DominonlineAccountServices.cpp` explicitly loads `Config/DefaultAccount.ini`, and `UDominonlineAccountSettings::IsValid()` accepts only **`https://cgrwidizrbruqaturueb.supabase.co`**. That project also appears in the existing pilot config and linked Supabase project. It must not be reused as staging. Merely changing the Worker URL or adding an Android account INI override would not produce isolated staging authentication.

After verified identifiers/origin exist, prepare a build-scoped staging provider pin/config, isolated session storage and staging-only profile/role/progression contracts. `IsReady()` requires profile, verified role and progression; an empty Supabase auth project alone cannot satisfy native login. Review the staging `profiles`, `get_my_role` and `get_my_progression` schema/RLS dependencies without touching the currently linked database. Do not weaken readiness or allow arbitrary providers to bypass the hard pin.

LAN/UDP, premium 3D presentation, Domino 101/GAME-003 rules and P0 preview source/assets were not changed. Their historical test evidence is retained; no new physical Android or rendered acceptance is claimed.

## 8. Android build readiness

**PASS — fresh read-only SDK verification.** Installed UE **5.8.3** Turnkey reports Android **Status=Valid**, selected NDK **r27c**, `InstalledSdk_ValidVersionExists`, `Support_FullSdk`, `Sdk_HasBestVersion`, exit **0**. Evidence: `Saved/Master9_1/turnkey-verify.log`.

**PASS — build preview/config preparation.** Existing tooling produces ARM64-only, ASTC, Development APK/non-distribution plan. API 36/Build Tools 36.0.0 remain configured. Approximately **49.19 GiB** was free on C: during this check. Preview: `android-build-preview.json`; no `-ExecuteAuthorizedBuild` switch was used.

**BLOCKED — staging-capable APK and separate build/install approvals. NOT TESTED — physical HONOR MAGIC5 PRO.** Read-only device collection found no single authorized ADB device. No cook/package/sign/install, Shipping APK or AAB was run. All **15 historical APKs** retain their paths, sizes and modification times; no new APK exists.

When the staging client is concrete and build prerequisites are complete, ask the separate checkpoint: “Android build prerequisites are ready. May I now generate a Development APK for personal device testing?” Installation must also have its separate explicit confirmation. This report does not ask for premature APK approval while staging inputs are missing.

## 9. Exact blockers and required user actions

Follow [the step-by-step setup guide](Backend/CloudflareMultiplayerPoC/MASTER_9_1_STAGING_SETUP.md).

1. **BLOCKED — isolated Supabase project reference and Project URL.** Find/create a distinct project in the Supabase dashboard; reference: Project Settings → General/dashboard URL; origin: Connect. The existing `cgrwidizrbruqaturueb` project is not a staging candidate. Only that existing project was found in local account/pilot/linked-project configuration; the remote Supabase project inventory was not queried.
2. **BLOCKED — four staging account UUIDs.** Staging project → Authentication → Users → each actual User UID/ID. Complete real sign-in, record the four distinct UUIDs, then securely provision the staging allowlist. Do not reuse historical pilot or synthetic fixture users.
3. **BLOCKED — public provider configuration and real verification.** Configure the staging publishable key privately from Connect or Settings → API Keys; inspect Settings → JWT Keys/Signing Keys and the actual public JWKS. Verify issuer/audience/role/expiry, supported ES256/RS256 keys, refresh/reconnect and revocation policy. No passwords, access tokens, service-role keys or private keys should be requested or shared in chat.
4. **BLOCKED — account permissions, plan/quota/budget owner.** Cloudflare Account ID is already known, not missing. Refresh incomplete Wrangler authorization privately and review Workers plans/usage and Billing → Subscriptions in the verified account. API billing read was forbidden; no billing readiness PASS is claimed.
5. **BLOCKED — staging-only secrets, resource creation and generated hostname.** Prepare a new IP-hash secret and the four-user allowlist. Only after input/live-security gates pass, bootstrap the disabled/unpublished real Worker, verify its two new namespace IDs differ from the pilot, securely provision its secrets, then publish/activate the reviewed workers.dev route. Actual staging namespace/version/hostname identifiers do not yet exist and must be recorded from Cloudflare rather than invented. View the generated domain under the new Worker's Settings → Domains & Routes.
6. **BLOCKED — native account isolation, exact endpoint pin, approved build and participants.** Prepare the staging account/profile contracts and matching origin pin after verified inputs exist; then request separate build/install approvals and run the existing four-independent-network plan.

Deployment authorization itself is **already granted**. Work stopped at the user's mandatory security/input gate, not at a new permission demand.

## 10. Rollback and cleanup procedure

**PASS — procedure documented; NOT TESTED — staging rollback execution.** No staging deployment exists to roll back. Before first publication record exact account/Worker, source/config hashes, version, namespace IDs and baseline disabled behavior. Do not use the existing pilot's version ID as a staging target.

Emergency containment for a future staging deployment:

1. Stop new admissions by updating **only staging** `PILOT_ENABLED` to `false` through the secure prompt below; preserve the existing class/binding/migration/storage mapping. Withdraw staging ingress (`workers_dev=false`, previews off, no routes) using the explicit staging config. Check effective disabled behavior before advancing. Existing disabled-state alarm/data-preservation tests pass locally; this is not proof of a remote rollback exercise.
2. Preserve sanitized client/server evidence and identify a schema-compatible known-good **staging** version. For first-deployment failure there is no earlier staging version: keep disabled ingress/activation and fix forward.
3. A code rollback does not restore DO storage. Lifecycle migrations can prevent rollback. Do not rename/delete production classes, edit applied tags or delete namespaces as recovery. [Cloudflare rollback limitations](https://developers.cloudflare.com/workers/versions-and-deployments/rollbacks/)

```powershell
# FUTURE STAGING MUTATIONS ONLY — none executed in MASTER 9.1.
# Run from Backend/CloudflareMultiplayerPoC after verifying account/target.
& './node_modules/.bin/wrangler.cmd' secret put PILOT_ENABLED --config wrangler.staging.jsonc
# Enter false privately at the prompt, then verify disabled behavior.
# With staging ingress disabled in the reviewed config:
& './node_modules/.bin/wrangler.cmd' deploy --config wrangler.staging.jsonc
# Only for a compatible known-good STAGING version:
& './node_modules/.bin/wrangler.cmd' rollback '<VERIFIED_STAGING_VERSION_ID>' --config wrangler.staging.jsonc
```

Room cleanup: use normal authenticated `leave_match` actions while the test is active; verify admissions/reservations and sockets release. Let documented retention/alarm cleanup handle expired state and verify it before final disposal. Pausing intentionally preserves durable state; it is not destructive cleanup. Namespace/Worker deletion is not part of this executed task. For later expressly approved permanent disposal, the narrowly targeted command is `wrangler delete --name dominonline-multiplayer-staging --config wrangler.staging.jsonc`; inspect ownership, retained data and all prompts first. Never substitute the pilot Worker or its namespaces.

## 11. Production assessment, unresolved issues and preservation

**NO-GO — production.** Real provider/session acceptance, independent-network gameplay, mobile acceptance, operational/billing readiness and trusted real-account reward integration are incomplete. Staging authorization does not authorize production deployment, production Supabase/account mutation, balance changes, pilot activation, release signing or store publication.

- **UNRESOLVED — intermittent P0 first-run failure.** Prior failure and isolated unchanged PASS remain historical evidence. Not rerun or marked resolved.
- **UNRESOLVED — general ECONNRESET.** Two new failed logs are retained. Correcting this bounded rejected-upgrade test-body lifetime does not close historical/carrier/runtime reset causes.
- **UNRESOLVED — workerd shutdown WSARecv error.** No claim of a fix; a passing bounded backend run is insufficient to close the historical native shutdown issue.
- **NOT TESTED — Android mobile materials, touch, sustained performance/thermal behavior, background/resume and process death.** Same-seat process-death recovery and safe re-authentication remain incomplete.
- **BLOCKED — secure real-account rewards.** Authority outbox/local fixture receipts do not authorize production XP/Coin writes. No real balance was read for mutation or changed.

Intentional authored files:

- `Backend/CloudflareMultiplayerPoC/src/worker.ts` — explicit HTTPS-only ingress guard.
- `Backend/CloudflareMultiplayerPoC/test/local-https-worker.ts` — new local-only adapter, excluded from production bundles.
- `Backend/CloudflareMultiplayerPoC/test/gateway.test.ts` — two meaningful security/adapter regressions.
- `Backend/CloudflareMultiplayerPoC/test/phase3-worker.ts` — loopback socket tests model TLS termination; HTTPS dispatch still reaches the production entry directly.
- `Backend/CloudflareMultiplayerPoC/scripts/master6-local-worker.ts`, `master7-local-worker.ts`, `master8-native-online.ts` — point native local harness bundles at that adapter.
- `Backend/CloudflareMultiplayerPoC/wrangler.staging.jsonc` — verified non-secret account pin only; no provider/activation/publication changes.
- `Backend/CloudflareMultiplayerPoC/scripts/staging-preflight.mjs` — require account-ID shape and remove the now-satisfied authorization from reported blockers.
- `Backend/CloudflareMultiplayerPoC/MASTER_9_1_STAGING_SETUP.md` and this report.

**PASS — scoped preservation.** SHA-256 baseline covered **306** Config/Source/backend-source/Wrangler files. Only the intentional Worker HTTPS guard and staging account-pin files changed within that set; all Unreal source/config and other Wrangler files stayed unchanged. Prior dirty/untracked status entries remain; Git index stays empty. Fifteen APK metadata records remain unchanged. No asset edits were made. Backups for edited existing files and this run's diagnostic scripts/evidence live in `Saved/Master9_1/`.

Authored-file whitespace check passes. Whole-tree `git diff --check` also reports an unchanged pre-existing blank line at `Config/DefaultEditor.ini:6`; it was not modified to make an unrelated check green. Preservation evidence: `preservation-before.json`, `preservation-checks.json`, `whitespace-checks.json`, `git-status-before.txt`, `git-status-after.txt`. No test workerd/Unreal process remained in the final process inspection.
