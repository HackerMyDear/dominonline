# DOMINONLINE — MASTER 5.0 INTEGRATION REPORT

18 October 2026 · Unreal Engine 5.8.3 · Windows local development and QA

## 1. Verdict and scope

**NO-GO for production.** Focused reliability fixes and the available local validation are complete. The Cloudflare pilot remains disabled.

Results use PASS, FAIL, BLOCKED and NOT TESTED. Source inspection, mocked HTTP, rule simulation, actual loopback sockets and rendered PIE are identified separately. A passing unit test does not establish a working production service.

- PASS — Windows Editor builds; final expanded Unreal regression run: 124 passed, 0 failed, 0 not run, including three new routing/transport regressions.
- PASS — TypeScript check and final serial backend suite: 83 passed, 0 failed, 0 skipped.
- PASS — Four real Unreal processes: encrypted loopback UDP room, four seats, deal, four accepted placements, equal replicated board/turn and four menu returns.
- PASS — Final-binary rendered P0 drag acceptance: five deterministic tile values × both ends, with 30 fresh PIE screenshots.
- BLOCKED — Complete Cloudflare → Unreal menu/gameplay → trusted reward persistence workflow.
- NOT TESTED — Physical Android, external networks, production identities and services.

Initial audit and priority plan preceded implementation. The order was: preserve the checkout and inspect authority boundaries; reproduce backend input defects; harden routing/ownership/departure; build and run deterministic regressions; exercise actual local networking and PIE; assess Android and production gaps.

## 2. Architecture and authority

### Unreal

The runtime modules are Dominonline and DominonlineTransport. The game module depends on Engine, EnhancedInput, UMG/Slate, HTTP/JSON, WebSockets, SSL/Sockets, PacketHandler and the transport module. UnrealEd is conditional on Editor builds for the existing PIE interaction regression. Android adds Launch and the existing account/branding UPL integrations.

ADominoGameMode owns rules, seats, hands, turns, passes, timers, hand resolution and scores. ADominoGameState replicates public projections; ADominoPlayerState replicates the exact private hand with COND_OwnerOnly. Controller RPCs request actions; server rule functions decide whether they succeed.

Offline practice and encrypted UDP/listen-server friend rooms use this C++ domain. Supabase discovery/password grants and secure GameInstance travel material support player-hosted rooms. Managed tournament admission/routing and its server completion bridge are separate.

A player-hosted listen server is controlled by its host. Validation protects it against other clients inventing actions; it is not an independent trusted authority for competitive monetary rewards.

### Optional Cloudflare path

UDominoTransportSubsystem supplies a separate protocol-v1 WebSocket/LocalMock transport and remote view/action lifecycle. It does not replace UDP replication. The Cloudflare TypeScript rule engine has native C++ parity fixtures; the production Worker does not execute Unreal C++.

The PoC has signed authentication, allowlists, persistent gateway budgets, SQLite Durable Objects, private snapshots, versioned actions, duplicate receipts, one-use header tickets, connection leases, recovery, alarms and a finalization outbox. LocalMock and MockFinalizer are development fixtures.

**Integration gap:** the optional transport is not a complete main-menu create/join-to-3D application route. Its finalized match outbox is not wired to a trusted production reward writer. Existing Supabase account/reward clients and managed-server bridges do not make that Cloudflare integration complete.

## 3. Confirmed issues and root causes

### P1 — stale routing callbacks

Failure cleared busy state and started recovery without invalidating the old request generation. A delayed old failure could erase the newly recovered session; an old join callback could outlive menu departure. Failure/reset now cancel, unbind and invalidate requests before another operation starts.

### P1 — transport account isolation and cleanup

The GameInstance transport outlived maps without observing auth changes. Private hand/action state could survive logout, and external access-token arguments were not bound to the active account. It now observes account changes, checks the current credential without exposing it, gates actions while auth refresh is incomplete and disconnects on logout/account replacement. Recovery is scoped to the same endpoint, match and owner.

Explicit menu departure clears transport and routing state. Teardown invalidates queued callbacks and removes the private projection, pending selection, token, socket and ticket request.

### P1 — generic remote-client return

ReturnToMainMenu handled standalone and friend-room metadata but omitted a local NM_Client with no player-hosted metadata. That client now takes the local menu travel route and clears encryption material. The four-process fixture specifically removes seat 3's room metadata before exercising this route.

### P1 — QA restoration boundary

The network/drag fixtures could initialize the normal protected-store restore path before installing isolated test services. Their explicit Editor QA launch flags now skip creation/restoration of the owner's real session. This is a development fixture guard, not an authentication bypass in shipping builds.

### P2 — backend request validation

The action parser accepted any integer tile ID, including negative and noncanonical IDs, until later domain validation. The create endpoint ignored malformed/oversized bodies and could allocate a room for invalid input.

New tests reproduced both defects before correction. Canonical tile validation now happens at the protocol boundary. Create accepts a bounded empty body or empty JSON object; invalid UTF-8, malformed JSON, arrays, nonempty objects and oversized input are rejected before reservation/allocation.

## 4. Exact modified files and functions

All paths below are relative to this project. Existing unrelated dirty work remains in place.

- Source/Dominonline/DominoTransportSubsystem.h and .cpp: Initialize/Deinitialize, BindAccount, HandleAccountState, HasCurrentCloudOwner, BeginCloudflareConnection, DisconnectTransport, action/selection/retry entry points and LocalMock admission.
- Source/Dominonline/DominonlineMatchRoutingSubsystem.h and .cpp: InvalidateRequest, Reset, ClearLocalRouting and Failure; development test accessor declaration.
- Source/Dominonline/DominonlineAccountSubsystem.h and .cpp: IsCurrentAccessToken and Initialize's explicit local-QA restoration guard.
- Source/Dominonline/DominoPlayerController.cpp: ReturnToMainMenu cleanup and NM_Client departure.
- Source/Dominonline/DominoNetworkFixture.cpp: opt-in ObserveMaster5Turns, replicated evidence barrier and metadata-free client return. It drives real controller requests and never writes authoritative scores/hands/board.
- Source/Dominonline/DominoMaster5IntegrationTest.cpp: three new deterministic routing/transport tests with synthetic account HTTP and in-memory storage.
- Backend/CloudflareMultiplayerPoC/src/protocol/validation.ts: canonical play_tile validation and validateCreateRequest.
- Backend/CloudflareMultiplayerPoC/src/worker.ts: validate create body before room reservation.
- Backend/CloudflareMultiplayerPoC/test/master5-validation.test.ts: 28 valid canonical tiles plus malformed/noncanonical values.
- Backend/CloudflareMultiplayerPoC/test/pilot.test.ts: signed local-gateway invalid-create/no-allocation regression.
- tools/validate_master5_loopback.ps1: bounded loopback-only four-process workflow, evidence checks and cleanup of only its own processes.
- MASTER_5_0_INTEGRATION_REPORT.md: this report.

No Domino 101 rule, UDP wire format, Cloudflare protocol version, authored mesh/material/texture, map, camera, lighting, furniture or localization asset was changed by this pass.

## 5. Frontend reliability

Repeated routing fetch clicks issue one request; repeated join clicks issue one grant request. A network failure can recover without an older callback replacing the result. Clearing local routing makes an outstanding grant response inert.

Leaving gameplay clears persistent transport state before map reload. The existing world-owned widget/actor lifecycle and branded transition remain responsible for the visual return. The actual four-process test observed released lobby/gameplay overlays and input-ready menu state on all four processes.

Existing menu navigation, responsiveness, camera separation, local hand ordering, gesture classification and single-route drag tests were retained. The premium café visual identity was preserved.

The Cloudflare UI seam still lacks a complete user-facing connection/retry journey. Its recovery states are implemented/tested locally, but automatic mobile resume/reconnect and retry backoff require further integration.

## 6. Backend hardening and compatibility

PASS — baseline 81 tests, reproducing regressions, TypeScript check and final 83-test serial suite. Tests use Miniflare/workerd with isolated local storage and synthetic signed identities; they do not authenticate production users.

Existing tests cover signed JWKS/legacy-auth rejection paths, issuer/audience/role/expiry, allowlists, rate limits, capacity, unauthorized requests, private hand visibility, wrong-turn/ownership/illegal moves, action replay/version conflicts, header-ticket replay, reconnect leases, storage restart, disabled-pilot alarms, outbox behavior and bounded cleanup. The four-synthetic-identity gateway scenario actually exercises WebSocket frames and private snapshots; a separate ws client exercises the loopback socket/lease boundary.

The valid bodiless/empty-object create contract and canonical action payloads are preserved. Previously tolerated invalid requests now receive 400/413 before allocation. UDP and protocol versions are unchanged. The Unreal connection API additionally requires a Ready account and that account's current credential.

Remaining backend concerns:

- Create-room POST has no client request-id replay contract; ambiguous create retries need reconciliation rather than blind resubmission. Gameplay action move IDs do have duplicate protection.
- MockFinalizer does not persist genuine player rewards.
- Live account revocation/allowlist behavior, deployed storage behavior and real operating limits were not tested here.
- One normal concurrent suite repeat had a local fetch ECONNRESET in an existing receipt-ceiling cleanup test: 82 passed, 1 failed. The preserved log is Saved/Master5/backend-tests-intermittent.log. A subsequent complete run with test-concurrency=1 passed 83/83. The transient runtime failure is not erased or represented as a clean soak result.

## 7. Multiplayer validation and E2E boundary

PASS — real encrypted UDP on 127.0.0.1 using one Unreal listen host and three Unreal clients. The script fixes the listener port explicitly at 19877 and refuses to run over an occupied fixture port.

Observed on all four processes:

- Seats 0–3 and alternating teams 0/1/0/1.
- Four occupants, ready/lobby transitions and seven own tiles after deal.
- Four real controller-requested legal placements, including the required opening double.
- Identical board pips, orientation/sequence/side and current turn across the replicated projections.
- Six remaining own tiles per player: 24 remaining plus four on the board.
- Main menu restored with transition inactive and room metadata cleared.
- Seat 3 succeeds through the generic NM_Client departure route.

The directory, identities and encryption grant are local fixtures. This does not verify Supabase room discovery/password RPCs. The generated local grant is not copied into this report.

First attempt: FAIL at the fixture setup boundary because the listener used 7777 while clients targeted 19877. The PowerShell launch now supplies -port=19877. The corrected run passed and preserves separate evidence.

Evidence: [loopback summary](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/Loopback-250a70dd83ec48439808d8b924188d31/summary.json>), with seat/played/return JSON and process logs in the same folder.

**Complete requested workflow:** BLOCKED across Cloudflare/menu/trusted persistence. A complete network hand/match and results-screen cycle is NOT TESTED by this four-placement fixture. Hand completion, score update, match completion, rejected actions, bots and reconnect control are separately verified in isolated GameMode simulations; they are not one connected multi-process E2E pass.

## 8. Automated regression evidence

- PASS — first Editor build and acceptance build. [Acceptance build log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/editor-build-acceptance.log>).
- PASS — new routing/ownership/departure tests, 3/3. Mock HTTP deliberately replies out of order; no real account service is contacted.
- PASS — first expanded and final-binary Unreal regression runs: 124 passed, 0 failed, 0 not run each. [Final automation JSON](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/RegressionAcceptance/index.json>), [log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/regression-acceptance.log>).
- PASS — 25/25 seeded full-match simulations within that run: 29,168 actions, 3,667 passes, 262 blocked hands, 4,922 doubles, one injected rejection and three reconnect-control cycles. Seed replay is compared for determinism. These are transient authoritative GameMode worlds without persistent reward services.
- PASS — backend final serial suite 83/83; [test log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/backend-tests-final.log>), [TypeScript check](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/backend-check-final.log>).
- PASS — final-binary real PIE drag test, 1 passed, 0 failed, 0 not run. [PIE automation JSON](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/PIEAutomation/index.json>), [log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/p0-pie.log>).
- FAIL, corrected — the initial broad Automation invocation escaped dots as regular expressions. UE's command filter uses anchored text matching, so zero tests ran. The corrected invocation uses literal dotted names; zero matched tests are not counted as a pass.

The expanded set includes account persistence/session refresh/role/progression, friend-room validation and secure material, managed server admission/seat mapping, tournament replay/late callbacks, gift/inventory serialization, reward receipts and preview isolation, rules/dealer/lobby/turn/score, HUD/gesture/mobile layout, premium furniture/navigation, preview pooling and transport view/action lifecycle.

### P0 drag-preview preservation — real rendering

PASS — the final Editor module routed native desktop mouse down/move/capture/up to the actual PIE hand surface. It did not call the hand pointer handlers directly. Deterministic 0|0, 1|5, 2|6, 3|3 and 6|6 fixtures tested free drag, left/right endpoint pose, final authoritative placement, endpoint switching, illegal release and capture-loss cancellation. Identity/pips/scale/orientation and final board values were asserted.

Thirty screenshots were captured at actual 1286×760 window dimensions on 18 October 2026, 16:05 Baku time, and copied to Saved/Master5/PIEScreens. These are new Windows D3D11 PIE evidence. The 1|5 free drag, 2|6 endpoint, 6|6 free drag and 6|6 placed PNGs were opened for visual inspection; no generic blank or oversized nonzero tile was observed.

Three different placement-preview values: [1|5 held drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/PIEScreens/After_15_Left_FreeDrag.png>), [2|6 endpoint](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/PIEScreens/After_26_Right_Endpoint.png>), [6|6 held drag](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master5/PIEScreens/After_66_Left_FreeDrag.png>).

## 9. Account, XP and Coins

PASS — mocked client protocol/state tests exercise XP/level-up receipts, normal/rewarded choice boundaries, duplicate claims, offline retry, fresh profile refetch after historical receipts and logout/late-callback isolation. New transport departure tests preserve the fixture's XP=95 and Coins=7.

The client sends match/event identity and an allowed choice, not client-selected reward amounts or user IDs. Server receipts and fresh own-profile reads drive display. Local GameMode completion is not evidence of a trusted reward event.

Source inspection found server SQL reward rules and claim functions, but no isolated PostgreSQL/Supabase instance was run here. Victory/defeat reward calculation, row locking/idempotency and persistent recovery in the deployed database are NOT TESTED. The online completion/win rule definitions must be confirmed against the active trusted authority in an isolated environment.

There is no normal local persistent XP/Coin SaveGame pipeline or disposable QA reward account slot. Existing developer preview tests assert no account/profile/store writes. The current fixtures skip protected session restoration and use memory services; real player progression was not edited.

## 10. Android readiness

### Configuration/source review

PASS (source/configuration review only) — Android starts portrait; gameplay requests the saved portrait or sensor-landscape choice at runtime. The responsive code uses actual viewport dimensions, not just the requested orientation. Menu/HUD use USafeZone and scaled content; account and brand overlays have safe-area containers.

Primary touch capture, movement thresholds, single-finger selection and camera gesture suppression exist. The shared authored 3D tile preview path remains common; an Android shader/device capture has not verified its output.

Foreground handlers reset camera touch candidates, inertia/double-tap state and gyroscope neutral; account foreground handling resumes pending OAuth work. The transport has no complete OS suspension/resume recovery orchestration. Background network loss, auth refresh and pending moves need device tests.

The installed engine's UEDeployAndroid source generates INTERNET and ACCESS_NETWORK_STATE permissions. A final generated manifest, target/min SDK, ABI/plugin compatibility and permissions on an APK were NOT TESTED; no packaging was run.

### Executed versus unavailable

PASS — Windows automation checks orientation preference, actual-dimension state switching, responsive geometry, control math and sleeve asset assumptions. The layout test includes a requested 720×1280 geometry case.

BLOCKED — actual full 720×1280 rendered acceptance in this display environment. Prior PNGs and reports explicitly show the Windows request constrained to 720×1070; that old capture is not a new 720×1280 pass.

NOT TESTED — real Android appearance, notches/cutouts, hit testing, native finger drag/cancel, gyroscope, keyboard/deep links, app background/resume, thermal behavior, GPU frame time and memory limits. adb devices -l returned no devices.

No claim of Android compatibility or minimum device memory is made.

## 11. Performance and stability

Source review confirms bounded preview actors reused across selections and destroyed on widget teardown; no new material-per-frame or actor-per-tick path was introduced. Request invalidation and departure cleanup reduce stale operations without changing visual quality.

The first 25-match rule batch took 0.121 seconds and averaged 0.000629 ms per bot decision on this Windows host. This is domain CPU work, not rendered FPS or a mobile benchmark.

Four headless Unreal processes used roughly 1.6 GB working set each during initial loading. Asset compilation logs warned about memory estimates/availability. Windows has 16 GB RAM and Intel UHD Graphics 770; concurrent Editor builds and several workerd processes can stress this host. This is an observation, not a measured memory leak.

Logs also contain installed Editor/toolset Python registration failures in -game mode, optional profiler DLL notices and an HTTP-listener port conflict. They were not treated as gameplay PASS evidence or repaired by changing unrelated plugins. No gameplay automation assertion/crash is hidden by these observations.

NOT TESTED — long-duration reconnect soak, leak profiling, packet-loss WAN tests and physical Android performance. No speculative lighting/asset quality reduction was made.

## 12. Reproduction and Windows PIE/manual steps

Use the project directory:
C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline

Build the existing Editor target with the installed UE_5.8 Build.bat, DominonlineEditor Win64 Development, -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=2.

Run the bounded local network workflow:

    powershell -NoProfile -ExecutionPolicy Bypass -File tools/validate_master5_loopback.ps1

It creates a new Saved/Master5/Loopback-* folder, binds only loopback, validates JSON evidence, and stops only its four processes. It requires a built development Editor module. No production account, directory or backend is used.

For exact regression selection, Saved/Master5/RegressionTests.txt lists the 124 full names. Join literal ^Name$ entries with + for Automation RunTests; do not regex-escape dots. Use UnrealEditor-Cmd.exe with -NullRHI, -unattended, -Phase9Matches=25, -ReportExportPath and -TestExit="Automation Test Queue Empty". No Live tests belong to this selection.

Backend:

    cd Backend/CloudflareMultiplayerPoC
    npm.cmd run check
    npm.cmd test

For a serial runtime repeat after the native pretest build, set DOMINONLINE_NATIVE_TEST_OUTPUT to that freshly built test directory, then run:

    node --import tsx --test --test-concurrency=1 test/*.test.ts

Each fresh native pretest must use a new DOMINONLINE_NATIVE_TEST_OUTPUT directory. The script refuses to overwrite an existing output.

Rendered P0 acceptance uses UnrealEditor.exe without -game or -NullRHI, with -d3d11 -DominoDragPIE -NoAutoSave and:

    -ExecCmds="Automation RunTests ^Dominonline.P0.DragPreview.PIE$"
    -TestExit="Automation Test Queue Empty"

The fixture opens a real New Editor Window PIE world and routes desktop mouse down/move/capture/release using Slate's desktop cursor pointer index. It controls the cursor while running. The explicit QA launch skips real credential restoration.

For a later human repeat: inspect the menu/back/loading states; start local practice; select 0|0, 1|5, 2|6, 3|3 and 6|6 using deterministic QA fixtures; inspect held drag, each legal endpoint and placed pips/orientation; change selection, cancel, attempt an illegal endpoint and return to menu. Human repeat after this build is NOT TESTED until performed.

## 13. Remaining blockers and next phase

1. Implement the optional Cloudflare create/join/seat/start route through the actual Unreal menu and shared 3D board, with explicit lifecycle/error/retry ownership. Preserve UDP compatibility.
2. Connect authoritative completion/outbox delivery to an idempotent trusted reward writer in an isolated Supabase environment; verify actual victory/defeat and duplicate claims there.
3. Add an isolated signed four-user Unreal/backend full match, hand/score/results/menu E2E and delayed/duplicate/disconnect recovery under packet loss.
4. Validate exact 720×1280 on a suitable display/device, physical touch/cutouts, OS background/resume and representative Android GPU/RAM budgets.
5. Investigate the intermittent local workerd reset and installed Editor plugin warnings before a sustained load/soak gate.

Production remains **NO-GO**. No deployment, pilot activation, production data/secret change, Android build/cook/package/signing, public listener, Git staging or commit was performed. Seven protected configuration files compare unchanged by SHA-256 in Saved/Master5/ProtectedHashComparison.json; the staged diff remains empty. Baseline status and touched-source backups are preserved under Saved/Master5.

