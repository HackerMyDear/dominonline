# MASTER 9.3 — Four-Player Independent-Network Unreal Gameplay Test

Prepared 2026-10-19 (UTC). This report prepares the controlled Windows Development run and records the checks completed before the four real clients play. The independent-network gameplay run itself remains **NOT TESTED** until four real Windows clients have completed one match.

## Current status

| Gate | Result | Evidence |
|---|---|---|
| MASTER 9.2 staging Worker acceptance | **PASS** — 13/13 checks, four real staging logins, room/ticket/WSS/reconnect/cleanup | `Saved/Master9_2/staging-remote-acceptance.json` (`status=PASS`, `phase=complete`) |
| Staging endpoint isolation | **PASS** — Development Windows plus `-DominonlineStaging` selects the compiled staging Worker and staging Supabase pins | `Source/Dominonline/DominoOnlineEndpoint.h`, `Source/Dominonline/DominoOnlineEndpoint.cpp`, `Source/Dominonline/DominonlineAccountServices.cpp` |
| Encrypted session isolation | **PASS** — staging uses the Windows DPAPI `Session-Staging` slot and `GoogleOAuth-Staging` flow slot | `Source/Dominonline/DominonlineAccountServices.cpp` |
| Local transport/view/replication checks | **PASS** — 6/6 fresh Unreal headless tests | `Saved/Master9_3/LocalAutomation-20261019-112246/index.json` |
| P0 drag preview regression | **PASS** — rendered Slate PIE test 1/1, 30 screenshots | `Saved/Master8/P0PIE-c28b01bcc8d04bb0816fd831e0965a22/Automation/index.json` |
| Four independent Windows clients | **NOT TESTED** — requires four separate devices/network paths and private sign-in | `Saved/Master9_3/<UTC-run>/` will be created by the operator |
| Lobby, seats, match, deal, legal moves, turn sync, Domino 101, completion | **NOT TESTED** — run checklist below |
| Reconnect, duplicate session, disconnect, cleanup | **NOT TESTED** — run checklist below |
| Cloudflare post-test usage and quota headroom | **NOT TESTED** — record dashboard metrics after the run |
| Production and `dominonline-secure-pilot` preservation | **PASS for this preparation** — no Worker deployment, secret mutation, production request, or pilot change was performed |

The latest 9.2 evidence is the security and endpoint precondition for this run. It does not measure four independent Unreal clients or real gameplay latency.

The isolated staging configuration is `dominonline-multiplayer-staging` with `MatchDurableObject` and `PilotGuard` SQLite classes, using migration tags `v1` and `v2-pilot-guard` in `Backend/CloudflareMultiplayerPoC/wrangler.staging.jsonc`. A new deployment version was not created for this preparation; record the deployed version from the Cloudflare dashboard in the run folder after the live test.

## Launching four clients

Use four separate Windows machines, each on an independent Internet path. A home ISP, a mobile hotspot, and two other independent connections are suitable. Do not run all four clients on one LAN and label that an independent-network result.

Each client must use its own Windows user/session and one staging account. Enter the account email and password in the normal in-game sign-in UI. Do not put either value in a command, environment variable, screenshot, log, or evidence file.

On each machine, set the local project path and create a private log directory. The command is the same except for `ClientLabel` and the account used in the UI:

```powershell
$Project = 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'
$ClientLabel = 'P1' # use P1, P2, P3 or P4 on the corresponding machine
$Evidence = Join-Path $Project ("Saved\Master9_3\Clients\$ClientLabel")
New-Item -ItemType Directory -Force -Path $Evidence | Out-Null
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' `
  (Join-Path $Project 'Dominonline.uproject') `
  -game -d3d11 -windowed -ResX=1280 -ResY=720 -NoAutoSave `
  -DominonlineStaging `
  ("-abslog=" + (Join-Path $Evidence 'unreal.log'))
```

The four private account assignments are P1, P2, P3 and P4. Keep the mapping in the operator's private test notes. The `-DominonlineStaging` switch is mandatory. It selects `https://dominonline-multiplayer-staging.poslandika.workers.dev` and the `hlqwjmijgnodkrzsabpm` Supabase project for this Development Windows run. The default production INI is not edited.

The encrypted staging cache is per Windows user and stored under the staging slot. Sign out through the staging UI when the run ends. Do not copy `Saved\Accounts\Session-Staging.dpapi` or any OAuth cache to another device. If one machine must run another account sequentially, use a separate Windows profile or finish the prior staging sign-out first.

## Operator checklist

Create a UTC run folder such as `Saved/Master9_3/20261019T112900Z/`. Record only aggregate values, status codes, state versions, seat numbers, timestamps, and error categories. Never record account UUIDs, email addresses, JWTs, refresh tokens, tickets, private hands, or tile lists.

1. Confirm `Saved/Master9_2/staging-remote-acceptance.json` is `PASS` and `phase=complete`. Confirm each client is using the exact staging command above.
2. Have P1–P4 sign in privately. Record four successful sign-in states and the sanitized client log paths. A sign-in failure stops the run.
3. P1 creates one online room and shares the room code privately. P2, P3 and P4 join. Record four distinct lobby members without writing their identities to the evidence.
4. Assign seats 0, 1, 2 and 3 once each. Confirm no seat is duplicated and each client displays its own seat. Set all four ready, then have P1 start with target `3`; this keeps the test bounded while still exercising the 101-point set threshold.
5. After dealing, each client confirms a seven-tile private hand locally. Evidence records only `handCount=7`; it must not contain tile IDs or another player's hand. Confirm the public snapshot contains board, turn, scores, match wins and hand counts only.
6. Play legal left, right, double and pass actions through the normal UI. During at least one turn per client, hold a tile and drag it to a legal endpoint. Confirm the preview keeps the selected physical identity, uses normal table scale, snaps to the endpoint orientation, and submits exactly one action on release.
7. After every accepted action, compare the four clients' public `stateVersion`, board count, turn, hand counts, set scores and match wins. A client must not roll back a version or expose another private hand. Record aggregate action-to-visible-update latency when the client log provides it; otherwise record `latency=NOT INSTRUMENTED` rather than estimating it.
8. Continue rounds until a team reaches 101 in `setScores` and the match reaches `completed`. Record the final public `winner`, `setScores`, `matchWins`, final `stateVersion`, and completion timestamp. This is the Domino 101 acceptance point.
9. Reconnect P2 during a playing turn: disable its network for 10–15 seconds, restore it, and wait for a fresh ticket and private snapshot. Confirm the same seat, monotonic state version, own hand count, and action readiness. Record the close/reconnect category only.
10. Duplicate-session check: sign in to the same staging account as P3 on a second Windows client and open the same room. The old socket must be fenced (`session_superseded`, close code 4002 in the client transport) and the newer socket must receive the private snapshot. Confirm only one seat and one action stream remains authoritative.
11. Disconnect check: close P4 during a turn, let the remaining clients observe the reserved seat behavior, then reconnect P4. Confirm no duplicate move, score, or seat is created. Repeat with the room owner only after the current match is safely complete.
12. Cleanup: every client leaves the room and signs out. Confirm no pending client request remains, no active WebSocket remains, and the staging room is no longer admitted after its cleanup path. Do not delete Durable Object namespaces or production data.
13. Immediately after the run, record Cloudflare Workers and Durable Objects aggregate usage for the test window and the dashboard date. Record request count, errors, CPU duration, DO requests/duration, SQLite storage, and rows read/written if the dashboard exposes them. Compare the before and after values; dashboard zero usage before the run is only a baseline observation.

## Evidence collection

On each client, run the sanitizer against that client's log directory after the client exits:

```powershell
& 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\tools\collect_master93_evidence.ps1' `
  -InputRoot 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Saved\Master9_3\Clients\P1' `
  -ClientLabel P1 `
  -OutputRoot 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Saved\Master9_3\<UTC-run>\P1\Sanitized'
```

Repeat with P2, P3 and P4. The Windows PowerShell 5.1 and PowerShell 7 compatible helper retains only transport/test state lines, drops lines containing credentials, identity, JWTs, private hands or protocol secrets, redacts UUIDs and match IDs, redacts ticket values while retaining bounded ticket error categories, and writes only a sanitized log plus summary. It never copies the raw Unreal log. Keep the raw log on the client machine until the operator has confirmed the sanitized summary, then follow the project's local retention policy.

The run folder should contain:

```text
Saved/Master9_3/<UTC-run>/
  P1/Sanitized/P1-sanitized.log
  P1/Sanitized/P1-summary.json
  P2/Sanitized/P2-sanitized.log
  P2/Sanitized/P2-summary.json
  P3/Sanitized/P3-sanitized.log
  P3/Sanitized/P3-summary.json
  P4/Sanitized/P4-sanitized.log
  P4/Sanitized/P4-summary.json
  gameplay-observations.json       # aggregate values only
  cloudflare-usage.json            # dashboard aggregate values only
```

`gameplay-observations.json` should use labels P1–P4 and fields such as `lobby`, `seat`, `ready`, `stateVersion`, `boardCount`, `handCount`, `turn`, `setScores`, `matchWins`, `reconnects`, `duplicateSession`, `cleanup`, `latencyMs` (or `NOT INSTRUMENTED`), and `errorCategory`. Do not add `email`, `userId`, `jwt`, `ticket`, `hand`, `tileId`, or raw response fields.

## Monitoring and stop rule

The approved monitoring owner is the project operator. Check Workers and Durable Objects usage daily and before and after each multiplayer test. Use 70% of any applicable daily Free quota as the warning threshold and 85% as the stop threshold. At the stop threshold, stop new staging admissions, let active sessions close safely, inspect usage, and resume only after the operator reviews the result.

Use Cloudflare Notifications only if the dashboard shows that an alert is actually configured. Otherwise record `manual monitoring` in `cloudflare-usage.json`; do not claim that an automatic alert exists. Do not upgrade the plan or add a payment method.

If an emergency stop is required, close the four clients, sign out, and disable only the staging admission secret from the staging project directory:

```powershell
& '.\tools\provision_master92_cloudflare_secrets.ps1' -Mode Disable
```

That command is an operator rollback action, not part of the normal run. It targets `wrangler.staging.jsonc`; it must not be run with the production configuration. Re-enable only after the operator has reviewed the dashboard and the evidence. No namespace deletion or production rollback is part of this test.

## Regression and deployment result

The current source already contains the P0 fix: the held drag uses the authored world-space tile actor and the same placement transform as a legal board move, and the transport view model applies only monotonic authoritative snapshots/events. The local evidence above covers those paths. No code change and no staging Worker redeployment was required for MASTER 9.3 preparation.

The following remain **NOT TESTED** until the operator completes the four-device run: independent-network lobby and gameplay, real remote drag input, measured gameplay latency, 101-point completion across four live clients, duplicate-session behavior in Unreal, disconnect/reconnect behavior in Unreal, post-run Cloudflare usage, and independent-network gameplay PASS.
