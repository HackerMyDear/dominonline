# DOMINONLINE MASTER 9.2 — Staging Integration Report

**Report date:** 2026-10-19 UTC  
**Deployment scope:** isolated Cloudflare staging Worker and Windows Development client pins  
**Overall:** staging infrastructure deployed and verified; the latest live four-account acceptance passed health, JWT rejection, 4/4 sign-ins, room creation, four joins and cleanup, then failed at the room snapshot assertion. Ticket, WSS, reconnect and independent-network gameplay remain **NOT TESTED**.

## Deployment

The staging Worker is available at:

- HTTPS: `https://dominonline-multiplayer-staging.poslandika.workers.dev`
- WSS: `wss://dominonline-multiplayer-staging.poslandika.workers.dev/matches/{matchId}/ws`
- Supabase staging: project `dominonline-staging`, reference `hlqwjmijgnodkrzsabpm`

Cloudflare account `2626ba6ac36db4e82f6338fb8b4b56d3` now has the isolated Worker `dominonline-multiplayer-staging`. The final 100% deployment is `441672f1-b8ca-4b93-8df2-51f4cf05848c`, with version `8c5bb781-d42e-41ad-9ff7-e0439640736f`.

Two new SQLite Durable Object namespaces belong only to this staging Worker:

| Class | Namespace ID | Storage |
| --- | --- | --- |
| `MatchDurableObject` | `cdd278aa6f8c46a29f9fbc22cc4e8dde` | SQLite |
| `PilotGuard` | `4daf32d0bca54586b5fd2c8a66441623` | SQLite |

The reviewed workers.dev hostname is the only configured ingress. Preview URLs are disabled and there are no custom routes. `/health` returned HTTP 200 over verified HTTPS. Requests to `/matches` without a bearer token and with a malformed, untrusted-key JWT returned HTTP 401 (`unauthenticated` and `invalid_token`). This shows the public endpoint is reachable and rejects those unauthenticated requests; it does not prove a valid staging JWT can create a room.

Three secret bindings are present: `PILOT_ENABLED`, `PILOT_ALLOWLIST`, and `PILOT_IP_HASH_KEY`. Their values were provisioned from the local DPAPI-protected bundle; values were not read back or printed. The allowlist bundle was checked against the four supplied staging UUIDs. Runtime valid-token authorization and room access remain unverified. The staging activation secret is set to `true`; production and the existing pilot remain unchanged. The pilot inventory comparison passed, and the pilot `/matches` probe still returns `pilot_disabled`.

## Verification results

| Check | Result | Evidence |
| --- | --- | --- |
| MASTER 9.2 security preflight | **PASS** | All mandatory predeployment gates passed at 2026-10-19 09:59 UTC; quota evidence is qualified below. |
| Four real Supabase staging sign-ins and profile/RLS/session checks | **PASS** | Existing private reports verified 4/4 users, ES256 issuer/audience/role/session behavior, profile/RLS, refresh and logout behavior. No credentials or tokens are included here. |
| Staging Worker deploy and version assignment | **PASS** | Final deployment/version IDs recorded above; 100% traffic. |
| SQLite Durable Object namespaces and binding IDs | **PASS** | Both namespace IDs match their staging Worker bindings. Account inventory is four classes total, leaving 96 of the published 100-class limit. |
| HTTPS/TLS `/health` | **PASS** | HTTP 200 with the Worker health response. |
| Missing and malformed JWT rejection | **PASS** | HTTP 401 for both probes. |
| Staging secret metadata | **PASS** | Exact three binding names exist. Secret values were not read. |
| Existing pilot Worker, namespaces and disabled state | **PASS** | Pilot script/deployments/namespaces compare unchanged; pilot admission remains disabled. |
| Billing and plan | **PASS, user-attested** | Workers Free, $0 monthly plan price, no payment method; no upgrade or paid feature was activated. |
| Predeployment usage observation | **PASS WITH OBSERVED USAGE** | The user-reported dashboard counters were zero before deployment. This is an observation, not a quota service guarantee. A postdeployment dashboard review is still required. |
| Usage monitoring owner and thresholds | **PASS, user-approved** | Project operator checks daily and before/after active tests; warn at 70%, stop at 85% of applicable daily quotas. Manual monitoring is the fallback. Cloudflare Notifications availability is **NOT VERIFIED**. |
| Valid live JWT accepted by the Worker | **PASS, partial lifecycle** | The latest private run authenticated all four staging accounts and used their live bearer tokens for room creation and joins. Tokens were discarded and are not recorded. |
| Authorized room creation and four-account joins/private snapshots | **PARTIAL / RUNNER FIXED** | The live run created the room and received successful joins for all four accounts. The runner incorrectly required assigned seats before `select_seat`; the Worker correctly returned the unseated lobby snapshot. The assertion is fixed locally; a fresh live rerun is required. |
| WebSocket tickets, WSS snapshots, ticket replay, ping/pong and reconnect | **NOT TESTED** | Requires live staging account tokens and remote WebSocket connections. |
| Room leave and timed cleanup | **PARTIAL** | Room leave cleanup and temporary session logout passed in the latest run. The one-hour abandoned-room expiry timer has not been observed firing. |
| Valid but non-allowlisted account rejection | **NOT TESTED** | No fifth real staging test account was provided; no synthetic identity was used. |
| Four independent-network Windows clients/gameplay | **NOT TESTED** | No four clients on separate networks have connected. Do not treat the backend API checks as independent-network gameplay. |
| Unreal Win64 Development Editor build | **PASS** | `DominonlineEditor Win64 Development` compiled successfully with XGE disabled and one action at a time. An earlier parallel attempt hit the host paging-file limit; the serial build passed. |
| Unreal endpoint isolation regression | **PASS** | `Dominonline.Master9.Unit.EndpointIsolation`: 1 passed, 0 failed. The test used the local fixture flag and did not sign into an account. |
| Backend checks and tests | **PASS** | `npm run check`; `node --import tsx --test test/*.test.ts`: 111 passed, 0 failed, including 15 MASTER 9.2 snapshot/privacy tests. |
| Windows Development runtime staging sign-in | **NOT TESTED** | The code and endpoint pins compile; no staging account was entered into the Unreal client during this check. |
| Android build/APK/install/Google Play | **NOT TESTED / NOT PERFORMED** | No Android artifact was built or installed. |

The final sanitized inventory is in `Saved/Master9_2/staging-deployment-inventory.json`. The private acceptance runner writes only sanitized statuses to `Saved/Master9_2/staging-remote-acceptance.json` after it is run.

## Unreal Development client

The Windows Development build recognizes `-DominonlineStaging`. With that flag, the compiled Worker pin is the staging workers.dev origin, the Supabase provider is pinned to `hlqwjmijgnodkrzsabpm`, and Windows stores refresh and OAuth state in separate DPAPI slots (`Session-Staging` and `GoogleOAuth-Staging`). The production `DefaultAccount.ini` values and ordinary `LocalDevelopment` settings remain unchanged. Shipping, Test and non-Windows builds cannot use this staging route.

Launch a Windows Development client with the flag, for example:

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' '.\Dominonline.uproject' -game -DominonlineStaging
```

For four independent-network clients, use one Windows Development client on each PC and connect each PC through a separate internet path (for example, separate home ISPs or a home connection plus mobile hotspot). Each person signs in with a different staging account. In the game, open **Onlayn Oyun**, have one player create an online room, and share the displayed invitation code privately. The other three enter that code and join. Check Cloudflare usage before and after the test. Exercise a legal move, a client disconnect/rejoin, and a clean exit from all four clients. This procedure is pending; no gameplay pass is claimed.

To run the private remote Worker acceptance check, use a local PowerShell terminal:

```powershell
& '.\tools\run_master92_remote_acceptance.ps1'
```

It prompts for the four staging emails and passwords with hidden input, keeps credentials and JWTs in memory, sends them through stdin, logs out the temporary sessions, and saves only sanitized results. Never paste credentials or tokens into chat or command arguments. This runner tests one four-account room from a single network; the independent-network client test is still separate.

## Monitoring and rollback

The approved monitoring owner is the project operator. Review Workers and Durable Objects usage daily and before/after each active test. Daily warning thresholds are 70% of: 100,000 Workers requests, 100,000 Durable Object requests, 13,000 GB-seconds, 5,000,000 SQLite rows read, and 100,000 SQLite rows written. At 85%, stop new admissions, ask all clients to exit and close their sessions, disable the staging gate, and inspect usage before resuming. Monitor the 5 GiB total SQLite storage limit and 100-class account limit as total limits rather than daily quotas. No automatic Cloudflare alert is claimed.

To stop staging admissions immediately from the project root:

```powershell
& '.\tools\provision_master92_cloudflare_secrets.ps1' -Mode Disable
```

Have connected players exit cleanly, then set `workers_dev` to `false` in `Backend/CloudflareMultiplayerPoC/wrangler.staging.jsonc` and run:

```powershell
Push-Location '.\Backend\CloudflareMultiplayerPoC'
node '.\node_modules\wrangler\bin\wrangler.js' deploy --config wrangler.staging.jsonc
Pop-Location
```

This removes the staging workers.dev ingress while preserving the isolated Worker and namespaces for inspection. Keep `PILOT_ENABLED=false` until the operator has reviewed usage and explicitly resumes the private test. Do not delete the namespaces as part of routine rollback.

## Remote acceptance runner diagnosis

The subsequent private acceptance run at `2026-10-19T10:58:26.2228862Z` reached `room_snapshot` after four real logins, room creation and successful joins. The failure was a local assertion defect: the runner expected seats `0..3`, but `join_match` intentionally leaves all four lobby seats null until clients send `select_seat`. The Worker returned the documented unseated snapshot (`payload.seat: null`, four public players with null seats, zero hand counts and an empty private hand). Unreal already accepts this state and enforces the same private-hand boundary. The Worker and client protocol are correct; only the acceptance assertion was fixed. The earlier Windows PowerShell 5.1 stdin encoding defect and safe diagnostics remain fixed as documented. No redeployment was required.

The corrected local regression passes 111/111 backend tests, including 15 acceptance contract/privacy tests. Stdin, evidence-filter and copied-launcher integration fixtures pass on Windows PowerShell 5.1.26100.9711 and PowerShell 7.6.5. No Worker deployment, production/pilot modification or Android build was performed. Ticket, WSS and reconnect acceptance remain NOT TESTED pending the next private live run. See `MASTER_9_2_REMOTE_ACCEPTANCE_DIAGNOSIS.md` for exact changes, evidence limits and retry instructions.
