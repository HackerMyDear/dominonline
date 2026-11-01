# DOMINONLINE — MASTER 6.0 MULTIPLAYER REPORT

18 October 2026 · Unreal Engine 5.8.3 · controlled local development and verification

## 1. Readiness and architecture findings

**Production verdict: NO-GO.** Local multiplayer and the native Worker contract now have substantially stronger evidence. Live provider/database integration, a trusted reward writer, Cloudflare menu/3D integration, Android devices and the intermittent reset investigation remain open.

Statuses: PASS, FAIL, BLOCKED, NOT TESTED, UNRESOLVED. A source inspection, mock dependency, deterministic simulation, real loopback session and rendered capture are identified separately.

The initial audit checked MASTER 5.0 JSON/log evidence: 124 Unreal regressions, one actual mouse-routed PIE test, a serial 83-test backend retry and a four-placement UDP fixture. Those results did not establish a complete network match.

### Actual paths and authority

~~~mermaid
flowchart LR
  Auth["Supabase Auth/profile RPC clients"] --> Account["UE account/session"]
  Account --> Directory["Friend-room directory/password grants"]
  Directory --> UDP["Encrypted UDP / listen host"]
  UDP --> GM["GameMode: rules, hands, turns, scores"]
  GM --> GS["GameState public + owner-only PlayerState"]
  GS --> HUD["Existing HUD, tiles, results"]
  Account --> Adapter["Optional native WebSocket adapter"]
  Adapter --> Worker["Worker: signed auth, policy, tickets"]
  Worker --> DO["Durable Object: versioned rules / SQLite"]
  DO --> View["Native remote view: contract verified"]
  View -. "menu / 3D binding missing" .-> HUD
  DO --> Outbox["Finalization outbox"]
  Outbox -. "trusted persistence bridge missing" .-> Rewards["Reward ledger / own-profile RPC"]
  GM --> Managed["Managed-server completion bridge"]
  Managed --> Rewards
~~~

1. **Authentication:** UDominonlineAccountSubsystem owns session/profile presentation and protected storage. Provider login/profile traffic is external. PASS — mocked account regressions and the actual Worker signature/ownership path with locally issued ES256 tokens. NOT TESTED — real provider identities, revocation and live login.
2. **Create room:** FriendRoomSubsystem calls directory RPCs; SecureGameInstance creates local encrypted listen material. The Worker separately creates a server-owned match ID. PASS — native UDP room creation and Unreal HTTP Worker creation. Directory RPCs are mocked/blocked from live verification.
3. **Join room:** directory/password grants prepare encrypted travel; UE transport admits network connections. The Worker verifies JWT identity, membership and tickets. PASS — real local UDP connections and native Worker ticket/WebSocket access. Public Internet/NAT admission is NOT TESTED.
4. **Seats:** GameMode owns UDP seat/team assignment; the Durable Object owns WebSocket seats. PASS — four actual UDP processes and Worker setup with signed synthetic identities.
5. **Initialization/deal:** authoritative C++ GameMode or TypeScript MatchEngine. PASS — 28 unique tiles across actual owner-only UDP replicas, and private Worker snapshots.
6. **Moves/passes:** owning-controller RPCs request UDP actions; GameMode validates. WebSocket actions use expectedVersion/moveId and Durable Object validation. PASS — real full UDP match, actual native Worker move/ack and deterministic illegal/replay tests.
7. **Synchronization:** GameState exposes public state; PlayerState private hand is COND_OwnerOnly. Worker events/private snapshots update a separate remote view. PASS — actual replica agreement and native remote-view agreement with an HTTP confirmation.
8. **Completion:** GameMode owns UDP results; the Durable Object owns Cloudflare completion/outbox. PASS — a real complete UDP match and local backend completion fixtures. Cloudflare state does not yet drive the café's actual 3D match.
9. **Reward calculation:** trusted server/database rules must determine awards. The client displays receipts and refetches its own profile. PASS — isolated client/reward/Initial13 tests. Database execution is unverified here.
10. **Persistence:** SQL/RPC clients and managed-server bridges exist; a normal local XP/Coin SaveGame pipeline and a trusted Cloudflare finalizer-to-ledger bridge are missing. BLOCKED — genuine completed-match reward persistence.
11. **Recovery:** connection rules, timers, managed admission and WebSocket snapshots are separate mechanisms. PASS — native Worker reconnect and actual UDP departure cleanup. Active player-hosted UDP seat reclamation is NOT IMPLEMENTED; its existing deadlines continue.

A player-controlled listen host is not an independent trusted competitive reward authority.

## 2. Confirmed defects and implementation changes

### P1 — nonzero mandatory-opening contract mismatch

The Worker serializes requiredDouble as a **pip 0–6**. Unreal's validator expected a canonical double tile ID and the remote view copied it as an ID. The local mock emitted 48 for 6|6, reinforcing that incorrect contract. Real backend openings 1–6 were rejected.

A deterministic seven-pip regression first failed for 1–6. The client now validates the pip range and maps it to canonical ID pip × 8. The mock now emits pip 6 for 6|6. Backend serialization, protocol version and domino rules remain unchanged.

Evidence: [failing opening regression](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/ContractRed/index.json>), [focused corrected run](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/ContractGreen/index.json>).

### P1 — spatial board reconstructed with wrong orientation

BuildBoard iterated the wire's spatial order, canonicalized its first tile and appended everything to the right. A valid leftmost reversed non-double could produce an invalid local board and block legal selection.

A controlled backend-shaped board, 3|1 — 1|1 — 1|2, reproduced failures at both legal ends. Reconstruction now replays placement sequence and side, verifies oriented pips and checks the resulting spatial chain against the received board. Wrong-end placement remains illegal.

Evidence: [failing spatial-board regression](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/BoardRed/index.json>). This correction changes local validation reconstruction, not server rules.

### P1 — stale room/encryption state after host loss

The friend-room failure handler ignored connections when its directory record was empty, even if SecureGameInstance held an active player-hosted room. In a real local test, two clients reached the menu after host departure while retaining room metadata.

The handler now recognizes that transport room, clears its session through LeaveRoom, and retains the listen-host exception for another client's disconnect. A clear Azerbaijani session-closed message replaces the old generic network-address guidance; its English catalog entry is preserved too.

### Reliability and QA improvements

- Ticket HTTP requests now have an explicit 15-second timeout.
- Transport diagnostics expose acknowledged revision, pending request count, match ID and canonical last error. Raw peer reasons/tokens are excluded.
- Engine network failures are recorded with a weak, removed-on-teardown delegate.
- The explicit local test adapter permits only http://127.0.0.1:18786 under Windows Editor development automation and its launch flag. Shipping/Android retain the TLS-only production path.
- Explicit Worker QA launches skip restoration of the owner's protected session. Login/profile services and stores are replaced with memory fixtures.
- Full-match completion observations are immutable during peer departure, preventing the fixture from waiting for a new barrier after a client has left.
- Script cleanup waits for its own processes to exit before another scenario starts.
- Scripts refuse overlapping Unreal runs after a fifth Editor instance exhausted this machine's commit budget.

## 3. Exact modified files

Paths are relative to the project; existing unrelated dirty work remains intact.

Production/client code:

- Source/Dominonline/DominoTransportProtocol.cpp — snapshot/event requiredDouble validation.
- Source/Dominonline/DominoMatchViewModel.cpp — opening-pip decoding and BuildBoard reconstruction.
- Source/Dominonline/DominoMatchViewModel.h — acknowledged-version read accessor.
- Source/Dominonline/DominoMockMatch.cpp — protocol-correct opening-pip fixtures.
- Source/Dominonline/DominoTransportSubsystem.h/.cpp — diagnostics, delegate lifetime, ticket timeout and explicitly gated local contract adapter.
- Source/Dominonline/DominonlineFriendRoomSubsystem.cpp — NetworkFailure transport-room cleanup and listen-host preservation.
- Source/Dominonline/DominoTextCatalog.inl — session-closed localization.
- Source/Dominonline/DominonlineAccountSubsystem.cpp — isolated Worker QA launch guard.
- Source/Dominonline/DominonlineQAControlCenter.h/.cpp — MASTER 6.0 / MULTIPLAYER page and safe local test dispatch.

Fixtures and tooling:

- Source/Dominonline/DominoPlayerController.cpp — deterministic start seed only under the explicit Editor fixture flag.
- Source/Dominonline/DominoNetworkFixture.cpp — initial-menu observation, full-match/failure modes and actual replica observations.
- Source/Dominonline/DominoMaster6Network.h/.cpp — real-controller full-match driver, per-process snapshots, result widgets and barriers.
- Source/Dominonline/DominoMaster6Test.cpp — four focused codec/diagnostic/UI tests.
- Source/Dominonline/DominoMaster6WorkerTest.cpp — actual HTTP/WebSocket contract, recovery, shutdown and logout test.
- Backend/CloudflareMultiplayerPoC/scripts/master6-local-worker.ts — actual src/worker.ts on loopback, ephemeral signed identities, injected JWKS and native-client orchestration.
- Backend/CloudflareMultiplayerPoC/test/lifecycle-trace.ts — opt-in timestamp/socket diagnostics.
- Backend/CloudflareMultiplayerPoC/test/reliability.test.ts and test/disabled-state.test.ts — local runtime/request tracing.
- Backend/CloudflareMultiplayerPoC/test/master6-sockets.test.ts — real TCP reset and orderly body-drain/teardown regressions.
- tools/validate_master6_loopback.ps1 and tools/validate_master6_failures.ps1 — bounded, isolated workflows and owned-process cleanup.
- MASTER_6_0_MULTIPLAYER_REPORT.md — this report.

No Domino 101/GAME-003 rule implementation, UDP RPC format, protocol version, authored map/mesh/material/texture, furniture, camera or lighting was redesigned.

## 4. ECONNRESET investigation — UNRESOLVED

The MASTER 5.0 stack points to Node/undici → Miniflare dispatchFetch at reliability.test.ts:384, /__test/expire. It is local fixture HTTP traffic. Its exact historical peer port/PID was not recorded.

New evidence:

- Node version: 24.19.0.
- Twelve focused restart/receipt-cleanup repeat invocations passed.
- Twenty focused disabled-internal-HTTP repeat invocations passed.
- Three normal concurrent full-suite runs produced **FAIL, FAIL, PASS**. The two failures were body termination with ECONNRESET in disabled-state internal HTTP checks.
- A subsequent socket-instrumented concurrent 83-test run passed, while recording some reset events after response headers in other fixture calls.
- The final serial suite passed 85/85. Serial success does not resolve concurrent failure.
- An OS listener probe identified the local Miniflare peer as workerd.exe, with its Node parent and port recorded. [Listener ownership](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/listener-ownership.json>).

Timestamped traces record Node PID, request path, loopback peer, socket ID/local/remote ports, requested connection closure, response status, socket end/error/close and runtime disposal/restart. For example, the instrumented run recorded a reset on /__test/fault at 15:33:37.714 UTC; its runtime's dispose_begin was later at 15:33:39.151 UTC. That reset cannot simply be attributed to that runtime's final disposal. Requests in this sample used distinct local ports; stale keep-alive reuse was not demonstrated.

Files: Saved/Master6/reset-repro-runs.jsonl, disabled-repro-runs.jsonl, backend-baseline-runs.jsonl, backend-baseline-1.log, backend-baseline-2.log, socket-full-trace.jsonl and backend-final-trace.jsonl.

The exact cause of the intermittent active-request reset remains unconfirmed: local runtime/HTTP closure behavior, scheduling/resource effects or another transport condition. No blanket reset suppression or production retry was added. The pre-existing narrowly allowed reset during destructive fixture storage deletion is not an explanation for every reset.

PASS — a real loopback peer sends TCP RST; the client propagates ECONNRESET and a later request succeeds on a healthy connection. PASS — another test drains the response body before releasing socket/server ownership. The native Worker test also stops the real peer and verifies failure/recovery state.

Expected teardown resets and the controlled RST are distinguishable from the unresolved intermittent fixture failure. Further socket/packet/runtime tracing under concurrent load is required.

## 5. Real local UDP E2E and failure evidence

### PASS — complete match

[Full-match summary](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/FullMatch-94f578a7f27246c689aff0fa2cf480d6/summary.json>).

One real Unreal listen host and three real Unreal clients used encrypted UDP on 127.0.0.1:19877, seed 600001, normal target 3:

- Initial menu observed in every process.
- Actual native room creation/encrypted join, four seats and alternating teams.
- Seven own tiles each; 28 unique initial identities.
- Legal controller-requested moves and **32 confirmed passes**.
- **9 completed hands**, score updates and next-hand deals.
- **3:0 match result**, winner team 0, equal public final result.
- **920 per-process state observations**; **221 shared active-turn states** checked across all four replicas for 28-tile conservation and unique ownership.
- Matching result snapshots for every hand.
- Four actual UMG result presentations and four input-overlay-free, metadata-cleared menu returns.

The fixture does not set hands/scores/winners to force completion. Its barriers come from each process reading its actual replicated GameState and owner PlayerState. File markers are test inputs; they do not fabricate successful client observations.

The menu entry dispatches existing native handlers/APIs rather than automating every mouse click. Directory identities/password grants are local synthetic fixtures. The four-process run is NullRHI: real result-widget data was verified; four rendered network result screenshots are NOT TESTED.

### PASS — departures and host loss

- [Before start](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/Failure-BeforeStart-c71055f38902483bb41bcf8f290b33e1/summary.json>): human count drops to three; host then leaves; all four menus clean.
- [During own turn](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/Failure-OwnTurn-71a320a3a19f426db81ba3c3f2726574/summary.json>): disconnected connection cleared; server move/pass deadline advances the turn; host then leaves; all menus clean.
- [During another turn](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/Failure-OtherTurn-0c023cf303334d3dbb8d8253dc570911/summary.json>): connection cleared with the room still running; host then leaves; all menus clean.

These use genuine controller menu travel/UDP closure. Abrupt process loss, WAN loss and packet shaping are NOT TESTED by these cases.

The existing four-human room policy does not replace a departed player with a bot. It keeps authoritative deadlines. An initial fixture expectation of bot substitution was corrected after inspecting that explicit policy; the revised test verifies deadline progress. Active seat reclamation is still missing.

## 6. Cloudflare–Unreal integration evidence

PASS — [native signed-gateway contract](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/Worker-0d0b6f72-610a-4417-a535-bcd12ef9e84a/native-summary.json>), with Automation/index.json and native.log beside it.

This run bundles the actual src/worker.ts entry point. The Unreal HTTP create/ticket requests and WebSocket connection pass its signature, identity, policy and ownership checks using ephemeral local ES256 JWTs. JWKS and login/profile/store dependencies are fixtures; all unexpected Worker outbound network access is disabled.

Executed:

1. Unreal creates the room through real HTTP.
2. Signed synthetic identities prepare membership/seats/readiness/start through the actual gateway.
3. Unreal obtains its ticket and private WebSocket snapshot.
4. Its selected exact tile is accepted; board/version/own-hand reduction agree with an independent HTTP snapshot.
5. A new native connection recovers the same match/hand/version.
6. The real workerd peer is stopped; the native adapter reports recovery pending and a canonical error.
7. A new ticket request against the stopped peer fails and releases pending state.
8. Logout removes private projection and pending work.

One native Unreal client plus Node preparation for the other identities is tested here. This does not establish four native Cloudflare clients, live Supabase login, deployed infrastructure or a Cloudflare-backed café match.

Earlier direct fixture-header transport runs and harness failures are preserved separately. A fifth simultaneous Editor process failed with Windows error 1455 before tests, and an orchestrator BOM-reading issue was repaired. The successful signed-gateway run is the evidence cited above.

Minimum remaining application integration: route real menu create/join, bind the remote view to HUD/hand/3D tiles under one authority mode, implement lifecycle/recovery UX, reconcile managed/Cloudflare results and add a trusted reward finalizer.

## 7. Match, GAME-003 and reward integrity

PASS — real normal UDP completion and replica agreement. PASS — deterministic C++ Initial13 opening/phantom/threshold/tie/lifetime/profile-isolation tests, scoring and full-match simulations.

The local UDP match is not proof that every GAME-003 variant has been exercised over real sockets. The Cloudflare MatchEngine/projection does not currently implement/expose the C++ Initial13 phantom-state integration; its native parity suite covers a subset of rules. This is a compatibility blocker for a unified GAME-003 service.

Reward client tests verify serialized claims, historical duplicate receipts, fresh own-profile balances, XP/level-up parsing, logout/late-callback fences, preview isolation and failure/retry behavior. They use memory transports/stores.

The client sends identities/choices, not chosen XP/Coin amounts. Local completion is not a trusted reward event. There is no normal persistent local XP/Coin SaveGame path. The Cloudflare finalizer remains a mock/outbox seam; isolated PostgreSQL/live reward transactions were not executed.

BLOCKED — trusted completion → persisted victory/defeat XP/Coins → fresh profile/level E2E. Real balances were not modified.

## 8. Frontend UX and DominoQA MASTER 6.0

PASS — the new MASTER 6.0 / MULTIPLAYER page builds and navigates in the focused UI test, projects the actual public turn and performs no controller action/score mutation.

Read-only fields include transport, local connection mode, room/match ID, seat, phase, turn, last acknowledged revision, pending requests, retry state, canonical last error, backend mode and reward persistence mode. UDP does not provide an application-level acknowledged revision; the page states that explicitly rather than relabeling tile count.

Tokens, encryption material, passwords, exact private hands and balances are excluded. The page inherits the existing standalone-PIE/non-shipping safety gate. Its button runs only a whitelisted detached unit group. Real network workflows are launched separately in isolated processes.

Host-loss cleanup now removes stale room/encryption state and gives a clear localized session-closed message. Ticket wait is bounded; existing Azerbaijani connecting/recovery/auth-error labels remain.

No generic replacement menu/panel or visual redesign was introduced. Manual dashboard focus/appearance on a physical device is NOT TESTED.

## 9. Practical Android readiness checklist

### PASS — inspected/configuration or Windows automation only

- Engine startup platform validation reports Android VALID r27c. The installed SDK includes platform 36/build-tools 36.0.0 and NDK 27.2.12479018, matching the engine's MainVersion requirements.
- Android starts portrait; gameplay orientation is saved locally and applied against actual viewport dimensions.
- Menu/HUD/account/brand safe-area containers exist.
- Primary touch capture, gesture thresholds, hand ordering and camera suppression paths exist; Windows deterministic tests pass.
- Foreground handlers reset touch/inertia/double-tap/gyroscope state and handle pending account OAuth work.
- Engine manifest generation includes INTERNET and ACCESS_NETWORK_STATE in source.
- Android lighting quality selects the existing lower-cost tier; its mobile table fill casts no shadows.
- The new cleartext test seam is Windows Editor-only; Android retains production TLS validation.

### BLOCKED / NOT TESTED

- No attached adb device; actual touch, drag/reorder/cancel, keyboard/focus, gyroscope and safe cutouts are NOT TESTED.
- Exact rendered 720×1280 remains BLOCKED in this display environment. Windows geometry tests cover it; prior display captures were constrained to 720×1070.
- Final manifest, ABI/plugin linking, Android material/shader compilation, texture compression output and install permissions are NOT TESTED. No package/cook/build was run.
- App suspension, socket loss, auth refresh and pending-move recovery need device evidence. Complete OS background/resume reconnection orchestration is missing.
- Content contains 631 files, about 1194.9 MB on disk. This includes large unused-or-unconfirmed assets; it is not a runtime RAM estimate. No assets were deleted.
- Desktop defaults include virtual shadows, ray tracing and Substrate; mobile fallback code is not proof of device compatibility.
- No measured Android FPS, thermal behavior, texture residency or minimum RAM requirement exists.

Next device gate: connect a representative device, verify 720×1280 plus landscape/notches, run native finger gestures and OS suspend/resume, capture renderer/memory traces, and compare authoritative state after recovery. APK work requires a separately authorized phase.

## 10. Windows builds and resource management

PASS — Windows DominonlineEditor Win64 Development builds, including the codec and cleanup repairs. Build logs are under Saved/Master6; the final gateway/board build is [here](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/build-board-fix.log>).

A fifth Editor instance failed at module loading with error 1455. Its log showed approximately 349.9 MB free physical memory and 604.3 MB free virtual/commit capacity. Four headless instances used roughly 1.8–2.1 GB working set each. This was an observed host resource limit.

The workflows now run separately, reject overlapping Unreal instances and await termination of their owned processes before reusing ports. No unrelated process is killed. No global rendering-quality reduction or plugin removal was made.

Preview actors remain bounded/reused; no new material-per-frame path was added. The rule batch is a CPU/domain measurement, not game FPS or an Android benchmark. Long-duration leak/packet-loss/load soak is NOT TESTED.

## 11. Unreal automation and P0 preservation

PASS — the final broad Unreal run completed **128 tests, 0 failures, 0 warnings, 0 not run** on the final compiled module. [Final regression JSON](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/RegressionFinal/index.json>).

PASS — the separately launched signed-gateway native test completed **1/1**, and the final rendered P0 PIE test completed **1/1**. These are separate integration/rendered runs, not part of the 128-test count. [Final P0 JSON](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/PIEFinal/index.json>).

The P0 repeat used real D3D11 rendering and Slate mouse down/move/capture/up. Deterministic 0|0, 1|5, 2|6, 3|3 and 6|6 cases covered both ends, endpoint switching, authoritative placement, illegal release and capture-loss cancellation. All **30 fresh 1286×760 captures** are preserved in Saved/Master6/PIEScreens. Direct inspection of the three images below confirmed the selected values, pips/divider, orientation and ordinary tile scale; no oversized blank preview appeared:

- [1|5 free drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/PIEScreens/After_15_Left_FreeDrag.png>).
- [2|6 right endpoint](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/PIEScreens/After_26_Right_Endpoint.png>).
- [6|6 free drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/PIEScreens/After_66_Left_FreeDrag.png>).

Already executed:

- PASS — opening-contract reproducer failed before the repair, then the focused corrected codec/transport group passed 6/6.
- PASS — read-only page construction/projection and socket diagnostic tests after fixture repairs.
- PASS — spatial-board reproducer failed on both legal endpoints before its repair.
- PASS — complete real UDP match and three real departure scenarios.
- PASS — actual signed-gateway native automation test, 1/1.
- PASS — an earlier 127-test expanded run and earlier real PIE drag test.

Final selection is Saved/Master6/RegressionTests.txt. It retains MASTER 5.0's 124 safe regressions and adds four focused MASTER 6.0 tests. Live/admin/production test groups are excluded.

The suite includes account/session/role, room grants, seat authority, tournament retry/admission, inventory/gifts, reward idempotency/preview, GAME-003, rules/scoring/bots/full-match simulations, HUD/navigation/mobile assumptions and preview lifecycle.

Harness defects encountered and corrected are retained in logs: a transient world initialized twice, a subsystem created without its GameInstance outer, completion barrier teardown ordering, process-exit ordering and a wrong bot-policy expectation. None is counted as a clean initial pass.

## 12. Backend validation

PASS — TypeScript check. PASS — final serial backend run: **85 passed, 0 failed, 0 skipped**, including two new real socket lifecycle tests. [Final backend log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master6/backend-tests-final.log>).

The native domain parity runner was rebuilt from 17 C++ rule units in a new isolated output directory. Existing tests cover signature/claims, gateway limits, disabled pilot, storage rollback/restart, ticket replay, private snapshots, duplicate/conflicting move IDs, stale versions, timers and cleanup.

Concurrency failures remain recorded in section 4. A final serial PASS is not a sustained concurrency reliability certification.

## 13. Failure coverage and remaining blockers

- PASS — pre-start, own-turn and other-turn graceful UDP departures; real host loss; all menu/metadata/overlay cleanup.
- PASS — valid native WebSocket reconnect, actual peer shutdown, temporary backend unavailability and logout.
- PASS, isolated tests — expired/invalid signed credentials, ticket replay, ownership, stale/out-of-order view revisions, duplicate/conflicting moves, durable duplicate receipts and reward retry/ownership fences.
- PASS, mocked request transport — rapid repeated routing fetch/join is serialized and late replies cannot restore departed ownership.
- NOT TESTED — raw UDP drop/reorder/replay shaping, lost packets/acknowledgments on WAN, abrupt OS process loss and rapid physical join taps in the full four-process scenario.
- NOT IMPLEMENTED — active player-hosted UDP session/seat reclamation. A disconnected seat's retained hand is intentional; human connection state is cleared and server deadlines continue.
- BLOCKED — production directory/password/auth/provider/database checks, trusted reward persistence and full Cloudflare menu/3D integration.
- BLOCKED — equivalent Cloudflare GAME-003 integration.
- NOT TESTED — real Android/device performance and network result pixels.
- UNRESOLVED — intermittent active-request ECONNRESET.

Legacy UDP RPCs use positional actions and UE reliable transport, not a portable application move-ID/replay contract. An exactly-once intent/reconnect design needs explicit compatibility/version work; it was not silently added here.

## 14. Production verdict and safety audit

**NO-GO.** Complete local UDP gameplay and a verified native signed Worker contract are progress toward integration; they do not establish production or Android readiness.

No Cloudflare deploy, live pilot activation, production Supabase request/data change, production credential modification, public listener, Android build/cook/package/signing, Git staging/commit/reset or user-asset replacement was performed. Ephemeral local JWT keys exist only for the isolated test process.

The production pilot configuration remains disabled. Local Miniflare test bindings enable only their isolated in-memory pilot fixtures. Protected configuration SHA-256 comparisons and empty staged diff are recorded under Saved/Master6. Existing dirty/untracked work and source backups are preserved. The listener probe's generated root .wrangler cache was moved intact to Saved/Master6/ProbeWranglerState.

## 15. Reproduction and MASTER 7.0 priorities

Run from:
C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline

Execute Unreal workflows sequentially:

    powershell -NoProfile -ExecutionPolicy Bypass -File tools/validate_master6_loopback.ps1
    powershell -NoProfile -ExecutionPolicy Bypass -File tools/validate_master6_failures.ps1 -Scenario BeforeStart
    powershell -NoProfile -ExecutionPolicy Bypass -File tools/validate_master6_failures.ps1 -Scenario OwnTurn
    powershell -NoProfile -ExecutionPolicy Bypass -File tools/validate_master6_failures.ps1 -Scenario OtherTurn

In Backend/CloudflareMultiplayerPoC:

    npm.cmd run check
    node --import tsx scripts/master6-local-worker.ts
    npm.cmd test

For serial backend repeat after a fresh native pretest build, set DOMINONLINE_NATIVE_TEST_OUTPUT to that new output directory and use:

    node --import tsx --test --test-concurrency=1 test/*.test.ts

Set DOMINONLINE_LIFECYCLE_TRACE to a new local JSONL path for socket/runtime traces. Keep normal concurrent failures visible.

Use UnrealEditor-Cmd.exe, -NullRHI, -Phase9Matches=25, the literal anchored names in RegressionTests.txt joined by +, report export and TestExit. For rendered drag acceptance use UnrealEditor.exe without -game/-NullRHI, with -d3d11 -DominoDragPIE and Automation RunTests ^Dominonline.P0.DragPreview.PIE$. It controls the desktop cursor.

MASTER 7.0 priorities:

1. Bind actual Cloudflare menu/lobby/remote state to the existing 3D presentation under a single authority mode; extend signed native tests to four clients and full results.
2. Define a verified active-session reconnect and versioned action-intent contract without altering domino rules.
3. Reconcile GAME-003 semantics and add actual cross-runtime fixtures.
4. Connect authoritative finalization to an idempotent trusted reward writer in an isolated database; verify win/loss/XP/Coins/levels and persistence failure/retry.
5. Resolve the intermittent local reset with correlated runtime/packet/resource evidence and a bounded concurrent soak.
6. Obtain real Android rendering, touch/cutout/background/resume and performance evidence before any separately authorized packaging or launch phase.

