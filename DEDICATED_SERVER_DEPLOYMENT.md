# Dominonline dedicated server deployment

## Current release gate — 2026-10-10

Project `cgrwidizrbruqaturueb`; game build **dominonline-2**, admission protocol **2**, required engine **UE 5.8.3**. This follow-up started at existing HEAD `72ff6e873080850fc970e749497809b58f5990bd` (`feat: secure dedicated sessions and add recovery handling`). No commit is part of this follow-up. The earlier checkpoint and test runs remain historical evidence in `PRODUCTION_SERVER_UNBLOCK_REPORT.md`; the current 28-item status is in `PACKAGED_SERVER_BUILD_REPORT.md`.

**A source-built cooked Server package is still unavailable.** Installed engine: `C:\Program Files\Epic Games\UE_5.8`, `Build.version` 5.8.3, changelist 58210709, compatible changelist 55116800, branch `++UE5+Release-5.8`; `Engine/Build/InstalledBuild.txt` exists. The actual `DominonlineServer Win64 Development` attempt fails with “Server targets are not currently supported from this engine distribution.” An Editor `-server` process is development evidence only. It does not satisfy this release gate.

No matching source checkout is confirmed by the current audit; its search coverage and limitations are recorded in `PACKAGED_SERVER_BUILD_REPORT.md`. The source-engine registry has zero registered paths and the proposed `H:\Unreal\UE_5.8.3` directory does not exist. Noninteractive HTTPS Git access to `EpicGames/UnrealEngine` returns Repository not found (exit 128). SSH stops at strict host-key verification; no host trust or credential configuration was changed. These results do not establish whether the user's Epic/GitHub accounts are linked. The Launcher installation and `.uproject` engine association `5.8` have been preserved.

No server cook/archive, `DominonlineServer.exe`, deployment directory, artifact size, standalone startup, packaged handshake or packaged reconnect/crash PASS is claimed. The existing package script was exercised against Launcher during this follow-up: it rejected the engine before creating any artifact. Fresh audit evidence is in ignored `Saved/PackagedServerValidation/`; previous development test evidence is in `Saved/ProductionServerValidation/`.

## Matching source acquisition and setup

Follow [Epic account linking](https://www.unrealengine.com/ue-on-github), [source acquisition](https://dev.epicgames.com/documentation/en-us/unreal-engine/downloading-source-code-in-unreal-engine), [source build](https://dev.epicgames.com/documentation/en-us/unreal-engine/building-unreal-engine-from-source), and [dedicated server prerequisites](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-dedicated-servers-in-unreal-engine).

1. Link the licensed Epic account to GitHub, accept the EpicGames organization invitation, and authenticate Git using the OS credential manager. Never put a PAT in a URL or project file.
2. Verify access and the exact release tag: `git ls-remote --exit-code --tags https://github.com/EpicGames/UnrealEngine.git refs/tags/5.8.3-release`. Check for an actual matching ref/hash; without `--exit-code`, a successful empty result does not validate a tag. That tag cannot currently be verified from this machine. If unavailable, obtain Epic's exact 5.8.3 release source/ref; do not substitute `release`, `ue5-main`, 5.8.0 or another patch.
3. Clone the verified tag side by side, for example `git clone --depth 1 --branch 5.8.3-release https://github.com/EpicGames/UnrealEngine.git H:\Unreal\UE_5.8.3`. This is a proposed path, not an existing installation. Inspect `Engine/Build/Build.version` and record the source commit.
4. In that checkout run `Setup.bat`, then `GenerateProjectFiles.bat`. Avoid excluding Android dependencies if the source tree will build Android clients. Launcher Android tooling remains independently usable.
5. Build the matching Editor/cook tools: `Engine\Build\BatchFiles\Build.bat UnrealEditor Win64 Development -WaitMutex -MaxParallelActions=2`. The Visual Studio solution equivalent is Development Editor / Win64 / UE5. Build ShaderCompileWorker and UnrealPak if not already produced/available. Generate project files for this project with the source engine's batch script; explicit `-Project` build commands below avoid changing the Launcher association.

**Disk budget:** plan 300–500 GiB free for source/dependencies, Editor and Server intermediates, symbols, caches and staged archives. This is a conservative engineering budget, not a measured 5.8.3 minimum; measure after Setup and after builds. Fresh free space at 2026-10-10 09:17 UTC: C: **17.19 GiB**, D: **71.15**, H: **178.96**. None meets that planning budget. E:/G:/I: are FAT32-backed cloud drives (12.04/16.33/11.43 GiB free) and are unsuitable for this build workflow. Provision adequate local NTFS storage before using the proposed H: paths. Do not delete the Launcher install to make space. Local RAM is 15.79 GiB; two compilation actions limit memory pressure.

**Toolchain:** installed VS 2026 Community 18.10 and Build Tools 18.8; the actual Win64 compiler selected is MSVC 14.51.36257 with Windows SDK 10.0.26100.0. UBT accepts it with a non-preferred compiler warning. The matching engine's `Engine/Config/Windows/Windows_SDK.json` prefers 14.50.35717–14.50.x or 14.44.35207–14.44.x, but bans 14.50 through 35722 and 14.44 through 35210. Use **14.50.35723+** or **14.44.35211+** within those families for the source build. Windows SDK minimum is 10.0.19041.0. Source-engine compilation has not been verified with any compiler here.

`vswhere` confirms Desktop development with C++ on VS 2026 Community and the x64/x86 compiler component on Community and Build Tools. **Game development with C++ is not registered on any instance**, and Unreal IDE/debugger components are absent; complete the matching source release's recommended components before attempting its Editor build. Managed Desktop and .NET Framework 4.6.2 targeting pack are registered on the older VS 2022 17.3 instance, which is below the local UE minimum VS 2022 17.8. Installed Windows SDKs are 10.0.19041.0 and 10.0.26100.0. Only MSVC family 14.51.36231 was found on the current VS 2026 installations; do not infer that a preferred compiler is already available.

Git **2.55.0.windows.5**, Git LFS **3.7.1**, Python **3.14.7**, and system .NET SDKs **6.0.402 / 10.0.102 / 10.0.401** are present. Launcher `GetDotnetPath.bat` selects bundled .NET **10.0**, with SDK **10.0.203**; the source checkout must supply/validate its own matching dependencies through `Setup.bat`. Git LFS availability does not prove that Epic dependency downloads or NuGet restore have succeeded. No installer, global environment setting, Git credential, workload or SDK was changed in this follow-up.

## Build, cook and artifact contract

There is currently **no actual source-engine, artifact or Server executable path**. `H:\Unreal\UE_5.8.3` and `H:\DominonlineArtifacts\UE_5.8.3-Development-Server` below are proposed destinations, conditional on source access and adequate storage. Do not execute them against Launcher. Validate the actual source commit and exact `Build.version` before setup.

Engine commands from the verified source root (not executed in this follow-up):

```powershell
Set-Location -LiteralPath 'H:\Unreal\UE_5.8.3'
& .\Setup.bat
& .\GenerateProjectFiles.bat
& .\Engine\Build\BatchFiles\Build.bat UnrealEditor Win64 Development -WaitMutex -MaxParallelActions=2
& .\Engine\Build\BatchFiles\Build.bat ShaderCompileWorker Win64 Development -WaitMutex -MaxParallelActions=2
& .\Engine\Build\BatchFiles\Build.bat UnrealPak Win64 Development -WaitMutex -MaxParallelActions=2
```

Check each exit code before proceeding. Use explicit paths to the source engine for project builds; leave `.uproject` association `5.8` available for Launcher. From a prepared source engine, the exact Server build and combined cook/stage/archive commands are:

```powershell
& 'H:\Unreal\UE_5.8.3\Engine\Build\BatchFiles\Build.bat' DominonlineServer Win64 Development '-Project=C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=2
& 'H:\Unreal\UE_5.8.3\Engine\Build\BatchFiles\RunUAT.bat' BuildCookRun '-project=C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' -noP4 -unattended -build -cook -stage -pak -prereqs -archive -server -noclient -serverplatform=Win64 -serverconfig=Development -target=DominonlineServer '-map=/Game/Maps/CafeGameplay_V2' '-archivedirectory=H:\DominonlineArtifacts\UE_5.8.3-Development-Server'
```

Here `-cook` is the server cook command and `-stage -pak -prereqs -archive` performs staging/packaging in that same UAT invocation. Both remain unexecuted. Preferred invocation from the project root, including the offline verification gate:

```powershell
& .\tools\package_dedicated_server.ps1 -SourceEngine 'H:\Unreal\UE_5.8.3' -ArtifactDirectory 'H:\DominonlineArtifacts\UE_5.8.3-Development-Server'
python .\tools\verify_server_artifact.py 'H:\DominonlineArtifacts\UE_5.8.3-Development-Server' --engine-root 'H:\Unreal\UE_5.8.3'
```

The script already invokes the verifier; the second command is the explicit operator rerun. Discover the archive's actual layout after successful UAT. The expected runtime executable is `H:\DominonlineArtifacts\UE_5.8.3-Development-Server\WindowsServer\Dominonline\Binaries\Win64\DominonlineServer.exe`; **this file does not currently exist and this layout has not been observed**. Use the runtime path reported in the verifier manifest for subsequent launch.

The selected map and reachable dependencies are cooked for Server. This does not change client cooking configuration or asset content. A future server-specific map/module split can reduce visual dependencies further without altering gameplay rules.

Preferred entrypoint: `tools/package_dedicated_server.ps1 -SourceEngine <actual-source-root> -ArtifactDirectory <new-empty-directory>`, with Python 3.12+ available as `python`. It validates exact engine version/source markers, builds the Server target, cooks/archives, then runs `tools/verify_server_artifact.py`. It refuses the Launcher distribution, mismatched versions, incomplete source tools, overwrites and missing executable. The verifier requires an x64 PE `DominonlineServer.exe`, a Development/Win64/Server build receipt, staged runtime DLLs and a nonempty cooked PAK; rejects developer/private material, symlinks and junctions; checks text credentials including legacy service-role JWTs; writes a SHA-256 inventory, total bytes and `server-artifact-manifest.json`. Manifest validation does **not** prove startup/network behavior.

Deploy the **whole UAT WindowsServer directory**, including the launcher, `Dominonline/Binaries/Win64`, Engine runtime dependencies, cooked PAK/config data and prerequisites selected by UAT. Do not hand-copy only the EXE. Store writable runtime Saved/outbox data on persistent storage outside the immutable archive. Inject secrets at launch. No Auth sessions, SQL files, private keys, local test material, source directories or allocator credentials belong in the archive. Offline text scanning is one gate; binary inspection and real packaged secret scans still require the artifact.

## Startup and networking

Once the real artifact has passed verification, launch the disposable local match through the existing allocator, supplying the discovered runtime executable (no `--editor-server`):

```powershell
python .\tools\server_allocator.py --local-development --match-id '<disposable-match-uuid>' --server-exe 'H:\DominonlineArtifacts\UE_5.8.3-Development-Server\WindowsServer\Dominonline\Binaries\Win64\DominonlineServer.exe' --port 7787 --timeout 420
```

This is a future command template, not a successful launch. The fixture UUID and scoped proof must come from a real allocation; inventing them cannot validate startup. `supabase/tests/test_secure_server_live.ps1` currently hardcodes Editor server/client processes. Its historical 39/25/27 checks must be repeated with genuine packaged processes after engine setup and artifact production; running it unchanged cannot satisfy the packaged gate.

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

Previous implementation evidence: dedicated backend **102 checks**, tournament/match/operations **70/56/57**; Win64 Editor/Game builds and Android native compile/link passed. Editor-based completion/reconnect **39**, pre-match crash/restart **25**, in-progress crash **27** checks passed with zero fixture remnants. Completion observed development server/allocator exit codes **0 / 0** and scanned issued tokens/AES keys against logs. The current follow-up reran the **57** Win64 unit regressions against existing compiled Launcher Editor binaries at **2026-10-10 09:22:14 UTC**: all passed, zero test warnings/failures/not-run, process exit **0**. No fresh project/engine build was performed. Backend outage recovery, WAN captures and actual packaged-client/server certification remain pending.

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
