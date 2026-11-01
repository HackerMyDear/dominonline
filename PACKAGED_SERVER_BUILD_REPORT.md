# Dominonline source engine and packaged Server follow-up

Audit date: **2026-10-10**, starting HEAD **72ff6e873080850fc970e749497809b58f5990bd**. Project: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject`.

**The real packaged-server gate remains blocked: no matching source checkout was found, and current Git access cannot acquire Epic's repository.** No source engine setup/build, Server link, cook, archive, standalone Server launch or packaged network/backend PASS is claimed. The committed security layer, Launcher engine, Android setup and unrelated working tree were preserved. Only the deployment guide and this report were changed by this follow-up.

## Requested 28-item report

| # | Requested item | Result |
|---|---|---|
| 1 | Source engine available? | **No matching local checkout found** in readable locations on mounted C:/D:/E:/G:/H:/I:. Protected directories and unextracted archives are outside the certification. HTTPS repository access fails with exit 128. |
| 2 | Exact source path/version | **None verified.** Installed Launcher is `C:\Program Files\Epic Games\UE_5.8`, version **5.8.3**, CL **58210709**, compatible CL **55116800**, branch `++UE5+Release-5.8`, with `InstalledBuild.txt`. `H:\Unreal\UE_5.8.3` is proposed and does not exist. No source commit or release tag was verified. |
| 3 | Engine setup/build | **Blocked / not run.** No genuine source tree on which to run Setup, GenerateProjectFiles, UnrealEditor, ShaderCompileWorker or UnrealPak builds. |
| 4 | DominonlineServer Win64 Development | **Blocked / not run with source.** Existing Launcher build evidence fails with “Server targets are not currently supported from this engine distribution.” Fresh package preflight rejects Launcher before build; no `Binaries\Win64\DominonlineServer.exe` exists. |
| 5 | Server cook | **Blocked / not run.** `/Game/Maps/CafeGameplay_V2` remains the documented server cook map. No cooked server content was produced. |
| 6 | Package/stage/archive | **Blocked / not run.** The existing packaging workflow was preserved; the rejected Launcher probe created no artifact directory. |
| 7 | Actual artifact path | **None.** `H:\DominonlineArtifacts\UE_5.8.3-Development-Server` is a future destination, not an artifact. Size and manifest are unavailable. |
| 8 | Actual executable path | **None.** The proposed UAT runtime layout is documented conditionally; no real Server executable was found in project Binaries. Existing `Dominonline.exe` is a Game binary and is not Server proof. |
| 9 | Artifact verification | **Blocked / not run on an artifact.** `tools/verify_server_artifact.py` is unchanged; no package exists for its PE/receipt/DLL/PAK/credential/hash checks. |
| 10 | Standalone startup | **Blocked / not run.** No genuine packaged `DominonlineServer.exe`, map-load, encryption-module-load, valid session-context or listening-port evidence. |
| 11 | Backend registration | **Not verified for packaged Server.** Earlier Editor development drill evidence exists, but is not promoted to this gate. |
| 12 | Heartbeat | **Not verified for packaged Server.** Existing configuration is 20-second heartbeat / 90-second stale threshold. |
| 13 | Encryption | **Not verified for packaged Server.** Valid encrypted admission and plaintext/expired/wrong-session/wrong-seat/replay rejection remain required with the real binary. Current AES-GCM transport and protocol 2 were not modified. |
| 14 | Four-player E2E | **Blocked.** Must repeat real 4/4 admission with Team 0 seats 0/2 and Team 1 seats 1/3 using a disposable fixture and packaged Server. |
| 15 | Unauthorized fifth player | **Not verified for packaged Server.** Historical fixture rejection does not certify the package. |
| 16 | Authoritative result | **Not verified for packaged Server.** No new match/result/bracket/economy operations were performed. The prior fixture completion hook was synthetic development evidence. |
| 17 | Completion ACK | **Not verified for packaged Server.** Receipt + explicit ACK + session completion + bracket advancement + natural exit must all be observed. |
| 18 | Native reconnect | **Not verified for packaged Server.** Fresh ticket/key, same original seat/team within 120 seconds, and duplicate-live rejection remain required. |
| 19 | Pre-match kill/replacement | **Not verified for packaged Server.** Must kill the actual Server child, observe stale failure, allocate a replacement and reject old authorization. |
| 20 | In-progress crash safety | **Not verified for packaged Server.** Must observe failed/review state, unresolved match, no fake winner/reward and no automatic replacement. |
| 21 | Win64 regression | **PASS against existing compiled Launcher Editor binaries:** **57 passed, 0 warnings, 0 failures, 0 not-run**, process exit **0**, report at **2026-10-10 09:22:14 UTC**. No project/engine rebuild or packaged client regression was performed in this follow-up. |
| 22 | Android impact/status | **No Android changes.** Prior native arm64 compile/link PASS remains historical; prior Gradle packaging fails with `java.io.IOException: Unable to establish loopback connection`. No Gradle repair, SDK/JDK install or device test was attempted. |
| 23 | Exact files changed | **`DEDICATED_SERVER_DEPLOYMENT.md` and `PACKAGED_SERVER_BUILD_REPORT.md` only.** Generated audit/log/report files are confined to ignored `Saved/PackagedServerValidation/`. Pre-existing dirty files are excluded from this task's changes. |
| 24 | Remaining production blockers | Obtain authorized access to matching Epic source, verify exact 5.8.3 ref/commit, provide adequate local build storage, validate source dependencies/toolchain, then build/cook/package/verify and pass genuine packaged E2E/reconnect/crash tests. |
| 25 | Gameplay rules untouched | **Confirmed:** this follow-up changed no gameplay source, maps/assets, tile legality, scoring, pass, bots, turn order or hand rules. Existing unrelated edits remain preserved. |
| 26 | Tournament rules untouched | **Confirmed:** no tournament, bracket, economy, backend SQL or allocator changes in this follow-up. |
| 27 | No commit created | **Confirmed:** starting HEAD is retained; no commit or staging operation was performed. |
| 28 | Recommended next task | **CLOUD HOSTING + AUTOSCALING + PRODUCTION MATCHMAKING only after genuine package and packaged E2E pass.** The immediate next action is matching source acquisition/storage preparation. No cloud resources were created. |

## Fresh source search and acquisition evidence

The completed marker scan used `rg --files --hidden --no-ignore` for `Setup.bat`, `GenerateProjectFiles.bat` and `Build.version` across all six mounted drive roots. It found **one engine marker**, the Launcher `Engine\Build\Build.version`. The scan returned **2**, with **129 access-denied diagnostics**: C: 124, D: 3, H: 2; E/G/I: zero diagnostics. Thus this is an audit of readable mounted locations, not proof about protected directories, offline drives or unextracted archives. The Windows exclusion glob did not eliminate all protected Windows paths; their failures are retained in the evidence.

Likely side-by-side locations on H:/D:/C:, the user's source directory, Epic installation, Launcher registration and environment/project associations were checked. `HKCU\Software\Epic Games\Unreal Engine\Builds` exists but has **zero registered source paths**. No source-engine override was found in process/user/machine engine environment variables. `.uproject` association remains **5.8**. Launcher registration still points to the existing 5.8.3 installed distribution.

Noninteractive `git ls-remote https://github.com/EpicGames/UnrealEngine.git refs/tags/5.8.3-release` returned **128 / Repository not found**. The exact tag's existence is therefore **unverified**, not disproved. A separate SSH probe with BatchMode and strict host-key checking stopped because no GitHub ED25519 host key is known. No trust entry, SSH key, Git credential, account link or authentication setting was changed.

Acquisition requires a licensed Epic account linked to a personal GitHub account, acceptance of the EpicGames organization invitation, and working authenticated Git access. Follow [Epic's account-linking instructions](https://www.unrealengine.com/ue-on-github/), then [Epic's source acquisition guide](https://dev.epicgames.com/documentation/unreal-engine/downloading-source-code-in-unreal-engine?lang=en-US). Verify the exact available 5.8.3 ref and inspect `Build.version` before cloning/building; do not substitute another patch or a moving branch. Follow [Epic's source build instructions](https://dev.epicgames.com/documentation/unreal-engine/building-unreal-engine-from-source?lang=en-US) only on that verified checkout.

## Toolchain and storage audit

| Component | Observed state |
|---|---|
| VS 2026 | Community **18.10.12201.205**, Build Tools **18.8.12023.21**; both complete/launchable. |
| C++ workloads | NativeDesktop registered on 2026 Community; x86/x64 tools on both 2026 instances. **NativeGame not registered**; Unreal IDE/debugger components absent. These are prerequisite/completeness findings, not a demonstrated compiler failure. |
| Older VS | VS 2022 **17.3** has ManagedDesktop and .NET Framework 4.6.2 targeting pack, but is below the local UE minimum VS 2022 **17.8**. VS 2019 is not a matching UE toolchain. |
| MSVC | Family **14.51.36231**; Community compiler **14.51.36257**, Build Tools **14.51.36252**. Prior UBT accepts Community with a non-preferred warning. No source-engine build compatibility PASS. |
| Preferred compiler guidance | Local 5.8.3 `Windows_SDK.json` prefers 14.50 or 14.44 and bans early patch ranges. Use an unbanned **14.50.35723+** or **14.44.35211+** within those families if preparing its recommended compiler. Validate the acquired source tree's own constraints. |
| Windows SDK | **10.0.19041.0 / 10.0.26100.0** installed; local engine minimum **10.0.19041.0**. Prior Win64 build selected 26100. |
| .NET | System **6.0.402 / 10.0.102 / 10.0.401**; Launcher-bundled **10.0.203**. Local batch script requires .NET major **10** and selects bundled SDK by default. Matching source dependencies still unvalidated. |
| Git / Git LFS / Python | **2.55.0.windows.5 / 3.7.1 / 3.14.7**, respectively. Installed tools do not prove Epic dependency download or NuGet restore. |
| Local NTFS free space | At **09:17 UTC**, C: **17.19 GiB**, D: **71.15 GiB**, H: **178.96 GiB**. |
| Other mounted drives | E:/G:/I: FAT32-backed cloud drives, **12.04 / 16.33 / 11.43 GiB** free; unsuitable as the build/staging filesystem. |
| RAM | **15.79 GiB**; documented builds limit parallel actions to two. |

The **300–500 GiB free-space budget is a conservative planning estimate, not a measured UE 5.8.3 minimum**. No local NTFS drive currently meets that budget. Source/dependencies, intermediates, symbols, Editor/Server tools and archives must be budgeted together before a large clone/build. No files, engines or caches were deleted to free space; no workload/compiler/SDK was installed.

## Build and deployment handoff

`DEDICATED_SERVER_DEPLOYMENT.md` contains explicit conditional source setup/Editor/tool builds, Server build, combined cook/stage/archive, package/verify commands, expected output layout, allocator startup, scoped child environment, UDP ports, heartbeat, encryption and shutdown/crash contracts. **All source/artifact path templates are marked proposed; none is presented as an observed output.**

The preserved fixture harness `supabase/tests/test_secure_server_live.ps1` hardcodes Launcher Editor server and client processes. After genuine engine setup and package production, the drills need a packaged-process mode before they can certify this request. The allocator already accepts a Server EXE without `--editor-server`. No harness adaptation was made before the source setup gate, as requested.

Previous evidence in `Saved/ProductionServerValidation/` remains historical: **57** Unreal checks, **102** dedicated backend checks and Editor-based **39 / 25 / 27** complete/reconnect/pre-match/in-progress checks. None satisfies items 10–20 for a genuine Server package. No new backend fixture, result, reward, account or cloud operations were performed during this follow-up.

## Verification and preservation

Fresh generated evidence: `Saved/PackagedServerValidation/baseline.json`, `SourceMarkers.txt`, `SourceScanErrors.txt`, `SourceScanSummary.json`, `EnvironmentAudit.json`, `VisualStudio.json`, `Components.json`, `EngineRegistrations.json`, `EngineEnvironment.json`, `EpicAccess.txt`, `EpicSshAccess.txt`, `LauncherPreflight.json` and the regression report/log. Baseline captured **1,480 existing non-ignored files** and the initial Git status before any document edits.

Fresh Win64 unit regression at **09:22:14 UTC** passed **57/57**, zero warning/failure/not-run tests, process exit **0**. It exercises the existing compiled Launcher Editor module, not a rebuilt source engine or packaged client/server. Startup log messages outside the automation result are not included in the zero test-warning count.

SHA-256 comparison with the 1,480-file initial snapshot found **1,479 files unchanged**, only the existing deployment document changed, **zero missing files**, and this report as the sole new non-ignored file. No unexpected file changes or removed Git status entries were found. The only added status entries are ` M DEDICATED_SERVER_DEPLOYMENT.md` and `?? PACKAGED_SERVER_BUILD_REPORT.md`. The staging index is empty and HEAD remains **72ff6e873080850fc970e749497809b58f5990bd**.

Task-scoped `git diff --check` passes; the new report also passes its whitespace check. Whole-tree `git diff --check` returns **2** for the pre-existing `Config/DefaultEditor.ini:6: new blank line at EOF`, with existing LF/CRLF conversion warnings on unrelated source files. That file's baseline hash is unchanged; no unrelated formatting was repaired. Final machine-readable preservation/status evidence is `Saved/PackagedServerValidation/Preservation.json` and `FinalStatus.txt`.
