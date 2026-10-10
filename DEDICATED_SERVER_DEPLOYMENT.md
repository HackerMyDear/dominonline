# Dominonline dedicated server deployment

## Current release gate — 2026-10-10

Project `cgrwidizrbruqaturueb`; game build **dominonline-2**, admission protocol **2**, required engine **UE 5.8.3**. Checkpoint `0d04330` remains HEAD. No commit is part of this work.

**A source-built cooked Server package is still unavailable.** Installed engine: `C:\Program Files\Epic Games\UE_5.8`, `Build.version` 5.8.3, changelist 58210709, compatible changelist 55116800, branch `++UE5+Release-5.8`; `Engine/Build/InstalledBuild.txt` exists. The actual `DominonlineServer Win64 Development` attempt fails with “Server targets are not currently supported from this engine distribution.” An Editor `-server` process is development evidence only. It does not satisfy this release gate.

No separate source checkout was found under the Epic installation, Documents/source directories or D:/E:/G:/H:/I: roots; a subsequent full C: source-marker scan also found only the Launcher installation. Noninteractive Git access to `EpicGames/UnrealEngine` returns Repository not found. This proves local Git cannot acquire it; it does not prove whether the user's Epic/GitHub accounts are linked. The Launcher installation and `.uproject` engine association have been preserved.

No server cook/archive, `DominonlineServer.exe`, deployment directory, artifact size, standalone startup, packaged handshake or packaged reconnect/crash PASS is claimed. Full evidence/status is in `PRODUCTION_SERVER_UNBLOCK_REPORT.md` and ignored `Saved/ProductionServerValidation/`.

## Matching source acquisition and setup

Follow [Epic account linking](https://www.unrealengine.com/ue-on-github), [source acquisition](https://dev.epicgames.com/documentation/en-us/unreal-engine/downloading-source-code-in-unreal-engine), [source build](https://dev.epicgames.com/documentation/en-us/unreal-engine/building-unreal-engine-from-source), and [dedicated server prerequisites](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-dedicated-servers-in-unreal-engine).

1. Link the licensed Epic account to GitHub, accept the EpicGames organization invitation, and authenticate Git using the OS credential manager. Never put a PAT in a URL or project file.
2. Verify access and the exact release tag: `git ls-remote https://github.com/EpicGames/UnrealEngine.git refs/tags/5.8.3-release`. That tag cannot currently be verified from this machine. If unavailable, obtain Epic's exact 5.8.3 release source/ref; do not substitute `release`, `ue5-main`, 5.8.0 or another patch.
3. Clone the verified tag side by side, for example `git clone --depth 1 --branch 5.8.3-release https://github.com/EpicGames/UnrealEngine.git H:\Unreal\UE_5.8.3`. This is a proposed path, not an existing installation. Inspect `Engine/Build/Build.version` and record the source commit.
4. In that checkout run `Setup.bat`, then `GenerateProjectFiles.bat`. Avoid excluding Android dependencies if the source tree will build Android clients. Launcher Android tooling remains independently usable.
5. Build the matching Editor/cook tools: `Engine\Build\BatchFiles\Build.bat UnrealEditor Win64 Development -WaitMutex -MaxParallelActions=2`. The Visual Studio solution equivalent is Development Editor / Win64 / UE5. Build ShaderCompileWorker and UnrealPak if not already produced/available. Generate project files for this project with the source engine's batch script; explicit `-Project` build commands below avoid changing the Launcher association.

**Disk budget:** plan 300–500 GiB free for source/dependencies, Editor and Server intermediates, symbols, caches and staged archives. This is a conservative engineering budget, not a measured 5.8.3 requirement; measure after Setup and after builds. Audit free space: C: 21.1 GiB, D: 71.1, H: 195.0. None meets that budget. E:/G:/I: are FAT32-backed cloud drives and are unsuitable for this build workflow. Do not delete the Launcher install to make space. Local RAM is 15.79 GiB; two compilation actions limit memory pressure. More RAM and an adequately sized NTFS SSD improve feasibility.

**Toolchain:** installed VS 2026 Community 18.10 and Build Tools 18.8; the actual Win64 compiler selected is MSVC 14.51.36257 with Windows SDK 10.0.26100.0. UBT accepts it with a non-preferred compiler warning. The matching engine's `Engine/Config/Windows/Windows_SDK.json` prefers 14.50.35717–14.50.x or 14.44.35207–14.44.x, but bans 14.50 through 35722 and 14.44 through 35210. Use **14.50.35723+** or **14.44.35211+** within those families for the source build. Windows SDK minimum is 10.0.19041.0. Source-engine compilation has not been verified with any compiler here.

## Build, cook and artifact contract

From a prepared source engine:

```powershell
& 'H:\Unreal\UE_5.8.3\Engine\Build\BatchFiles\Build.bat' DominonlineServer Win64 Development '-Project=C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=2
& 'H:\Unreal\UE_5.8.3\Engine\Build\BatchFiles\RunUAT.bat' BuildCookRun '-project=C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' -noP4 -unattended -build -cook -stage -pak -prereqs -archive -server -noclient -serverplatform=Win64 -serverconfig=Development -target=DominonlineServer '-map=/Game/Maps/CafeGameplay_V2' '-archivedirectory=H:\DominonlineArtifacts\UE_5.8.3-Development-Server'
```

The selected map and reachable dependencies are cooked for Server. This does not change client cooking configuration or asset content. A future server-specific map/module split can reduce visual dependencies further without altering gameplay rules.

Preferred entrypoint: `tools/package_dedicated_server.ps1 -SourceEngine <actual-source-root> -ArtifactDirectory <new-empty-directory>`, with Python 3.12+ available as `python`. It validates exact engine version/source markers, builds the Server target, cooks/archives, then runs `tools/verify_server_artifact.py`. It refuses the Launcher distribution, mismatched versions, incomplete source tools, overwrites and missing executable. The verifier requires an x64 PE `DominonlineServer.exe`, a Development/Win64/Server build receipt, staged runtime DLLs and a nonempty cooked PAK; rejects developer/private material, symlinks and junctions; checks text credentials including legacy service-role JWTs; writes a SHA-256 inventory, total bytes and `server-artifact-manifest.json`. Manifest validation does **not** prove startup/network behavior.

Deploy the **whole UAT WindowsServer directory**, including the launcher, `Dominonline/Binaries/Win64`, Engine runtime dependencies, cooked PAK/config data and prerequisites selected by UAT. Do not hand-copy only the EXE. Store writable runtime Saved/outbox data on persistent storage outside the immutable archive. Inject secrets at launch. No Auth sessions, SQL files, private keys, local test material, source directories or allocator credentials belong in the archive. Offline text scanning is one gate; binary inspection and real packaged secret scans still require the artifact.

## Startup and networking

```text
DominonlineServer.exe /Game/Maps/CafeGameplay_V2 -unattended -NoSound -NullRHI -port=7777
 -TournamentId=<uuid> -TournamentMatchId=<uuid> -MatchSessionId=<uuid>
 -ServerInstanceId=<uuid> -StartupNonce=<uuid> -ServerHost=<reachable-dns-or-ipv4>
```

The allocator puts **DOMINONLINE_MATCH_SERVER_PROOF** in the child environment only; the dedicated process reads and removes it. This random 256-bit proof is scoped to session/instance/nonce/expiry and stored as a hash in an unexposed private table. Managed servers require no service-role key, database password or encryption master secret. `DefaultAccount.ini` contains the public HTTPS URL and publishable API key. A production worker's credential must remain in its secret manager/operator boundary; it is never inherited into UE. The existing unmanaged legacy server bridge's server-only credential is not used by managed match sessions.

Game traffic: configured **UDP 7777** (fixture UDP 7787). Backend: outbound **HTTPS/TCP 443**. No RCON listener is configured. Host firewall, NAT, DNS and external reachability remain deployment work. No firewall rules were changed.

## Encryption and admission

`AESGCMHandlerComponent` and `PlatformCrypto` are Epic engine plugins. `DominonlineTransport` is a thin PacketHandler factory over Epic's AES-256-GCM component, with one additional rule: discard plaintext packets after encryption is enabled, without passing them to the net connection. Dropping rather than closing handles a delayed bootstrap packet arriving after activation; no plaintext gameplay is accepted. Epic's implementation owns cryptography, random IV initialization, per-packet counter and authentication tags. There is no hardcoded production key. The secure GameInstance hooks the supported encryption token/ACK delegates and preloads client decryption with `OnPendingNetGameConnectionCreated` before an encrypted challenge can arrive ([Epic UE-95508](https://issues.unrealengine.com/issue/UE-95508)).

Engine configuration:

```ini
[PacketHandlerComponents]
EncryptionComponent=DominonlineTransport
[ConsoleVariables]
net.AllowEncryption=2
net.RequiredEncryptionNetDriverDefNames=GameNetDriver
```

`GameInstanceClass=/Script/Dominonline.DominonlineSecureGameInstance`. Missing material/failure is rejected; there is no plaintext fallback for managed connections. UE's initial stateless handshake/Hello/encryption acknowledgement are bootstrap messages, not confidential gameplay. The cleartext Hello contains **session UUID + a random opaque one-use reference**, not the join bearer or key. The encrypted login then carries the admission token and user/seat/team/version context. Never reuse the join bearer as `EncryptionToken`.

Authenticated `request_match_join` returns a 90-second admission token and a separate random 32-byte key/reference over HTTPS. These remain in client memory; keys never become FURL options. `match_join_tickets` is private/RLS with no client or service direct SELECT. Its key is nullable and erased after admission; remaining expired records are pruned by the existing sweeper. The scoped server alone requests `encryption_key`; it checks proof, live session, Auth session, expiry, fixed seat/team and one-use reference. `validate_join` additionally binds the reference to the exact hashed bearer, versions and handshake claim; existing admission/replay/roster checks remain active. A Session A reference cannot yield material on Session B. Issuing fresh authorization invalidates unused older tickets. An interrupted handshake requests fresh material rather than reusing a consumed reference.

Application build **dominonline-2**, protocol **2** are enforced by join-response parsing, server registration and admission. Travel includes explicit Build/Protocol. UE's network version check additionally rejects incompatible engine/network layouts. Roll out matching clients/backend/servers together; old protocol-1 joins fail closed. No engine compatibility check is overridden.

Stock URL logging categories are disabled before travel; HTTP bodies, packet payload tracing, crash dumps and reverse-proxy body logging must not capture credentials. Native log scans cover issued join tokens and AES keys. Crash-dump/core and third-party telemetry review remains a release gate. Bootstrap reference flooding and packet-loss/retransmission behavior require external testing and rate limiting before production exposure.

## Reconnect and crash recovery

Existing four-seat gameplay and frozen backend assignments remain authoritative. Disconnect is acknowledged through the scoped server command. The same Auth user requests fresh authorization within the **120-second** window and receives a new token/key for the original seat/team. A live/occupied assignment cannot obtain or consume duplicate authorization. Admission leases remain 30 seconds. Solo native gameplay still requires an explicit separate adapter; no bots or 1v1 rules were invented.

Heartbeat interval is 20 seconds; stale threshold 90 seconds; startup/waiting threshold three minutes; session TTL two hours. Production must schedule the trusted bounded `expire_match_sessions` sweep. A forced exit stops heartbeat; stale failure revokes the server proof/assignments, writes no result and pays no reward.

**Before gameplay:** trusted `replace_pre_match_session(failed_session_id)` accepts only failed/expired, never-started sessions with no result/winner and no live competing allocation. Under tournament/session locks it creates a new session, copies frozen player/seat/team assignments, invalidates old proof/tickets and resets only the old server assignment fields for the established claim flow. Round/slot/opponents/readiness/seeding/rewards stay fixed. Exact retries return the same replacement. This changes infrastructure assignment state, not bracket progression rules. Operator usage: `server_allocator.py --local-development --match-id <uuid> --replace-pre-match <failed-session-uuid> --server-exe <packaged-server-exe>`.

**After gameplay begins:** `failed`/`expired` plus `metadata.requires_review=true`; preserve the unresolved tournament match. No winner, reward, automatic replay or automatic replacement. The replacement RPC refuses it. A restart with the old proof fails; recovery requires a reviewed decision and any later gameplay-state recovery design.

## Result and completion acknowledgements

The existing authoritative completion bridge and result outbox are retained. Transient HTTP failures retry with backoff capped at 30 seconds; permanent/conflicting responses block for review. Exact result retries retain the existing receipt and award once. Outboxes contain result identifiers, not join tokens/proofs/keys. Persistent storage is required for crash recovery.

The process shutdown gate is **accepted authoritative receipt AND an explicit successful `completion_ack` response confirming that this same session is completed with the bound accepted result**. Until both arrive, the server remains alive. The local allocator now waits for the game process to exit instead of killing it when it first sees a completed database row; a nonzero server exit still fails for operator review. If its monitoring deadline expires after completion, it leaves the still-running process for operator review instead of bypassing this ACK gate. Hosting supervisors must honor the same contract.

## Android and release validation

The AES-GCM plugin supports Android. Existing Android UPL/Keystore configuration, package settings and SDK setup are preserved. Installed SDK includes android-36 and NDK 27.2.12479018 (r27c), matching the local engine's Android_SDK.json requirements. Android arm64 native compilation and linking passed and produced `Binaries/Android/Dominonline-arm64.so`, including a final `-SkipDeploy` build of the latest transport changes. A UBA failure during that final native validation was followed by a successful `-NoUBA -MaxParallelActions=1` retry. Overall packaging failed in Gradle with `java.io.IOException: Unable to establish loopback connection`, including a retry with process-only IPv4 JVM options. The installed JDK 21.0.12.1 passed a direct loopback probe. No global JVM or Android configuration was changed to work around it. No connected Android device was found; no APK/package or physical-device PASS is implied.

Run backend rollback checks with `supabase/tests/dedicated_match_sessions.sql`. Native development drills: `supabase/tests/test_secure_server_live.ps1 -AllowFixtureSeed -Scenario Complete`, `PreMatchCrash`, or `InProgressCrash`. They seed only guarded disposable identities/tournaments, use separate native processes, verify cleanup and preserve the real Admin/protected session. They use Launcher Editor `-server/-game` until a matching packaged artifact is available. Do not interpret them as standalone/package certification. The dev completion hook is fixture-gated and absent in Shipping; it proves result delivery, not a manually played match.

Current results: dedicated backend **102 checks**, existing tournament/match/operations **70/56/57**, Unreal regression **57 passed with zero warnings/failures**; Win64 Editor/Game builds and latest Android native compile/link passed. Native completion/reconnect **39**, pre-match crash/restart **25**, in-progress crash **27** checks passed, all with zero fixture remnants. Completion verifies natural native server/allocator exit codes **0 / 0** and scans issued tokens/AES keys against logs. Backend outage recovery, WAN captures and actual packaged-client/server certification remain pending.

Remaining production gates: matching source access and adequate disk; source engine and actual Server build; cook/package; packaged client/server encrypted flow and negative probes; WAN/packet-loss captures and secret/telemetry audit; validated hosting/firewall; production sweeper/persistent outbox/review procedures. No AWS GameLift, Kubernetes, Agones, autoscaling or billing was added. The requested next task **CLOUD HOSTING + AUTO SCALING + PRODUCTION MATCHMAKING** is appropriate only after these package/encryption gates pass.

## Historical checkpoint evidence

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

At that historical checkpoint, production release was blocked by the source-engine cooked server package, encrypted transport, hosting/scheduler/recovery/retention, and a native solo adapter if required. The current encrypted transport and recovery results above supersede that checkpoint; the source-engine packaged-server gate remains blocked.
