# Dominonline dedicated server deployment

Project: `cgrwidizrbruqaturueb`; protocol `1`, build `dominonline-1`.

This implements a provider-neutral infrastructure boundary. It does not deploy a cloud fleet or promise production availability. Existing Domino rules, tournament seeding, bracket advancement, rewards, check-in and no-show policy remain authoritative.

## Build and content

`Source/DominonlineServer.Target.cs` selects `TargetType.Server`. The shared game module still compiles its existing UMG/Slate classes; removing those dependencies requires a separate module split. Dedicated controllers do not construct local presentation, and a dedicated process does not restore the player's protected account session.

The installed Epic Launcher UE 5.8.3 rejects `DominonlineServer Win64 Development` with **“Server targets are not currently supported from this engine distribution.”** There is no packaged `DominonlineServer.exe` artifact from this installation. Build a matching UE source distribution, then build the server target and cook/package `/Game/Maps/CafeGameplay_V2` and its referenced content with the Server platform. See [Epic's dedicated server prerequisites](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-dedicated-servers-in-unreal-engine).

For local validation only, `C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe <uproject> /Game/Maps/CafeGameplay_V2 -server -NullRHI -NoSound` runs an actual headless dedicated world against uncooked project content. This is not a production server package. The compiled project module is `Binaries/Win64/UnrealEditor-Dominonline.dll`.

## Startup inputs

```
DominonlineServer.exe /Game/Maps/CafeGameplay_V2 -unattended -NoSound -port=7777
  -TournamentId=<uuid> -TournamentMatchId=<uuid> -MatchSessionId=<uuid>
  -ServerInstanceId=<uuid> -StartupNonce=<uuid> -ServerHost=<dns-or-ipv4>
```

All startup arguments are public identifiers/configuration. The allocator supplies **`DOMINONLINE_MATCH_SERVER_PROOF` in the child environment**, never on the command line. It is a cryptographically random 256-bit session credential, bound to the session, server instance, startup nonce and expiration. The server removes the environment variable after loading it. The database stores its SHA-256 digest in an unexposed private table. No service-role key is required by this server process. `DefaultAccount.ini` contains only the public URL/publishable API key.

Production allocator workers need a trusted backend service credential from a secret manager, separate from the server process. No cloud credential belongs in Unreal config, source, client environment, build artifact or process command line. The local operator adapter uses the already authenticated pinned Supabase CLI; the brief claim SQL file is in ignored Saved/, has a current-user-only ACL and is deleted in `finally`. CLI error output is suppressed because database error contexts can contain parameters.

## Allocator contract

`tools/server_allocator.py` defines `Backend` and `ServerAllocator` abstractions with `request_server`, `get_allocation_status`, and `terminate_server`. `LocalProcessAllocator` is explicitly development-only; `FutureCloudAllocator` raises until an actual hosting adapter is configured. No provider was selected.

Example local operator invocation:

```
python tools/server_allocator.py --local-development --match-id <uuid>
  --server-exe "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
  --editor-server --port 7777
```

The worker calls `allocate_match_server` using service authorization. The backend locks the tournament, rechecks `ops_launch`, creates one durable requested session and frozen player assignments, and returns the same active session on replay. `claim_match_server` atomically reserves one instance/proof and delegates to the existing trusted match assignment RPC. Concurrent claims with different credentials fail before a process is launched. A worker seeing an existing non-requested allocation does not launch a duplicate.

Currently the observed path is `requested -> server_starting -> ready -> players_connecting -> in_progress -> completed`. `allocating`/`allocated` are reserved states for provider adapters; `failed`/`expired` are terminal recovery states. `cancelled` is reserved for a future reviewed cancellation operation. Players cannot write any transition. `normal_online` is a schema extension point; Quick Match/Private Room/Ranked have no allocation endpoint yet.

## Backend RPC boundary

| RPC | Caller | Purpose |
|---|---|---|
| `allocate_match_server(tournament_match_id)` | service worker | Single durable eligible allocation |
| `claim_match_server(session_id, instance_id, startup_nonce, server_proof)` | service worker | Exclusive instance claim and existing bracket assignment |
| `match_server_command(session_id, instance_id, server_proof, action, payload)` | scoped server | Registration, admission, connections, heartbeat, result and failure |
| `request_match_join(match_session_id)` | assigned authenticated user | Own 90-second join credential |
| `get_match_routing(tournament_match_id)` | assigned user / verified Admin | Safe session monitor and own assignment |
| `expire_match_sessions()` | service worker | Bounded stale/start/expiry sweep, no winner |

Public wrappers use SECURITY INVOKER; private mutations use SECURITY DEFINER with an empty search path and explicit grants. Both public tables and private credential/ticket tables have RLS. Client SELECT is own assignment/session, with verified Admin monitor access; client INSERT/UPDATE/DELETE is denied. Server RPC execution with a publishable key requires the matching secret proof before it reveals trusted context. See [Supabase function security](https://supabase.com/docs/guides/database/functions).

`register` requires the claimed nonce, exact build/protocol/map and a safe endpoint. It returns immutable match context and the four assignments. Server registration retry must use the same endpoint/nonce. Seats are fixed: team 0 uses 0/2, team 1 uses 1/3, ordered deterministically within each frozen team. UUIDs themselves are not credentials.

## Join and reconnect

Issuance checks `auth.uid()` and a real `auth.sessions` row, assignment state, live heartbeat, session expiry and active bracket binding. Tokens are random 32 bytes, expire after 90 seconds and are stored only as hashes. New issuance invalidates any unused previous ticket for that owner/session. A token is bound to its Auth session, user and match session.

Unreal requests authorization through its own existing account transport and travels with session/user/seat/team/token options. `PreLoginAsync` checks the base UE admission rules and calls `validate_join` over HTTPS before login is completed. The backend checks expiry, replay, exact user/session/seat/team and still-live Auth session, consumes the token and returns a 30-second admission lease. `Login` consumes the local lease; `PostLogin` binds the server-owned UUID and seat to the existing Domino PlayerState. Arbitrary client seat selection never runs the normal first-free-seat path. A fifth identity, replay or occupied seat is rejected.

The backend marks `connected` only on the server's admission acknowledgment. The server starts existing Domino gameplay after four admitted connections and an accepted `in_progress` heartbeat. Reconnection issues a fresh credential for the same disconnected user and immutable seat within 120 seconds. It calls the existing disconnected-seat restoration and preserves bot/disconnect rules. An admission abandoned before PostLogin can be retried after its 30-second lease expires.

**Native solo runtime remains blocked deliberately:** the current Domino GameMode requires four gameplay seats. Backend two-player assignments and existing solo bracket/result regression are supported; this task does not invent two bots or change the 1v1 rule. A dedicated solo gameplay adapter is a separate explicit decision.

## Heartbeat, cleanup and crashes

Heartbeat cadence is 20 seconds. Backend count is derived from server-acknowledged assignments and checked against the server's reported count. Missing heartbeat for 90 seconds fails an active session. Allocation/startup and waiting-for-connection timeout is three minutes; session lifetime is two hours. The trusted sweep handles at most 100 stale sessions per call and revokes credentials/assignments. Expired ticket rows are pruned after an hour. Completed session rows remain useful for review; long-term archival is a future retention policy.

The local worker drives the sweep; no production scheduler is deployed. A server startup/crash/start failure never awards a winner. A started session records `requires_review`; a never-started failure also preserves the existing bracket assignment. Automated replacement/rebinding is intentionally not implemented: it requires a reviewed recovery operation that maintains immutable result identity. No-show/forfeit policy remains separate.

## Authoritative result

The existing GameMode completion delegate feeds `TournamentServerBridge` and its existing durable result outbox. Managed servers use the scoped `result` command, which checks session state, heartbeat, instance and all immutable result references, then delegates to the unchanged tournament result implementation. That implementation validates the winning side, records one receipt, advances the bracket and pays existing rewards. Accepted results mark the session completed; identical retries return the existing receipt. Conflicting, wrong-session and failed-session submissions are denied.

A server waits for the actual accepted receipt before its shutdown grace. Failed/uncertain HTTP attempts keep the existing result outbox for retry. Outboxes contain result identifiers/metadata, no join token or server proof. Production orchestration must preserve the server outbox across restarts and provide a bounded retry/review mechanism after the current bridge's retry budget is exhausted.

## Network and logging prerequisites

The game port defaults to UDP 7777 using Unreal's IpNetDriver; the fixture uses UDP 7787. Expose the configured game UDP port through the host/load balancer. Backend traffic requires outbound HTTPS/TCP 443. No RCON/admin TCP listener is configured. This task does not change Windows firewall rules.

**Production internet deployment is blocked until Unreal transport encryption is configured and tested.** This local harness uses the stock UDP driver, which does not protect bearer travel options from a network observer. Configure/review Unreal PacketHandler encryption or an authenticated encrypted transport, with session keys provisioned separately, before exposing the game port publicly. Short expiry/replay prevention alone does not replace transport encryption.

Stock UE writes full travel/login URLs in several log categories. `ProtectTravelLogs` disables those categories before credential travel/admission. Do not re-enable URL/body/packet tracing on a credential-bearing process. The local test scans captured logs for every issued token. Production source-engine integration should redact sensitive FURL options at the logging source and validate crash/telemetry pipelines; logging suppression is a foundation, not a general-purpose redaction system. Application diagnostics may contain session/match UUIDs, safe stage labels and counts; never body/token/password/proof values. Disable request-body capture in reverse proxies and tracing.

## Scaling and next deployment

A future provider adapter must reserve healthy capacity, bind one process/port to one claimed session, expose a reachable endpoint, inject only scoped credentials, monitor startup/heartbeat, preserve result outboxes and terminate only after acknowledgement or explicit reviewed failure. Add claim/recovery leases, worker high availability, encrypted transport, health/capacity metrics, region selection, version rollout and a production sweeper before automatic scaling. No AWS/GameLift/Agones migration or paid deployment was performed.

Recommended next task: **CLOUD SERVER DEPLOYMENT + AUTO SCALING + PRODUCTION MATCHMAKING**, beginning with the source-engine server package and encrypted transport prerequisites.

## Validation evidence

Evidence is in ignored `Saved/DedicatedServerValidation/`: migration rehearsal/push, backend security tests, Editor build, unit report and disposable live native-process reports. The live test opts into fixture seeding explicitly and cleans by exact UUID/email/username/tournament-key guards, signs out fixture Auth sessions, and verifies the real Admin and protected session remain unchanged. The dedicated test completion hook compiles only with dev automation and requires an explicit process flag plus the exact disposable tournament UUID; it is absent in Shipping.

No git commit or staging is part of this task. Existing `rls_auto_enable` and leaked-password-protection advisor warnings are outside its scope.

### Verified on 2026-10-09

- Both migrations are applied to the linked project. Remote security checks: dedicated sessions **81**, tournament **70**, match **56**, operations **57**; all passed in rollback transactions. Counts include their shared fixture assertions.
- Final Win64 Editor Development build succeeded. Final Unreal regression report: **40 passed, zero test warnings/errors**. Native rendered routing automation: **1 passed**, including nine states, button gates, return navigation, session refresh preservation and logout cleanup. All nine screenshots were visually reviewed; physical mouse/keyboard navigation and Android touch validation remain pending.
- Live local test: **24 checks passed**. One real headless dedicated process registered; a fifth native identity was rejected; four native clients replicated their backend-assigned seats; the stored heartbeat reached 4/4; the existing completion bridge accepted exactly one receipt and completed the session and bracket. Match completion used the explicitly gated dev fixture hook, rather than a manually played full match.
- Every issued join token was absent from captured native logs. All six disposable accounts and the guarded tournament were removed. The real Admin profile/role/inventory/confirmation and protected Windows session were unchanged.
- Remote final audit confirmed RLS on profiles and all four new tables, no client economy/session/seat mutation or private credential reads, and SECURITY INVOKER on all six new public RPCs. Advisors returned the same **three pre-existing warnings, zero errors**.
- Reconnect ownership/fixed seat and the 120-second denial boundary passed backend tests. A native disconnect/rejoin cycle and a forced native server-crash drill were not performed; stale-session failure and no fabricated winner were checked in backend tests.
- Android source/config/toolchain were preserved. No connected Android device was available; no Android build or device PASS is claimed.
- Existing unrelated work was checked against 1,454 baseline file hashes: 13 existing source files changed for this task, none missing, all other baseline files unchanged. Exact task inventory is in `DEDICATED_SERVER_FILES.json`.
- Task file whitespace checks passed. Full-tree `git diff --check` still reports the pre-existing `Config/DefaultEditor.ini:6` blank line at EOF. There is no staged change or new commit.

Production release remains blocked by the missing source-engine cooked server package, encrypted game transport, configured hosting/scheduler/recovery/retention, and a native solo gameplay adapter if solo deployment is required. The local Editor dedicated process is a development validation artifact.
