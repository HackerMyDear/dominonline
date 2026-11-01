# MASTER 9.6 — Cloudflare Online Multiplayer Menu

Prepared 2026-10-20 (Asia/Baku). This report records source integration and local validation. No Cloudflare Worker was deployed or changed, no Supabase resource was changed, no Android APK was built or installed, and production plus the dominonline-secure-pilot resources were not touched.

## Result

| Area | Result | Evidence |
|---|---|---|
| Unreal Editor Development compile | **PASS** | DominonlineEditor Win64 Development compiled successfully after the menu, lobby, transport, and privacy changes. |
| Online/LAN/computer menu routes | **PASS** | PremiumMenu2.Navigation, PremiumMenu2.Responsive, and MainMenu passed in Saved/Master9_6/Regression-07ab2072606145538a00edcba37d0e1b/index.json. |
| Online invite grammar and isolated admission route | **PASS** | Online join accepts only the Worker contract's lowercase 32-character hexadecimal match id before any request. ProtocolValidation and the menu regression passed. |
| Four-player lobby seats, ready/start state, and private-hand projection | **PASS — local contract** | Master9_6.Unit.PublicRoundPrivacy, Master6.Unit.SocketDiagnostics, MobileUsability.SeatAuthority, and transport tests passed. |
| Lobby leave | **PASS — local contract** | The client submits leave_match only in waiting or lobby_ready, recognizes the documented authenticated 4003/not_member leave close only for its own pending leave, clears transport state, and returns to the main menu. Socket diagnostic regressions passed. |
| Azerbaijani online errors | **PASS — source/local UI** | Authentication, unavailable service, full/expired room, seat/ready/start, rate capacity, connection, security-check, and leave messages have Azerbaijani catalog entries. |
| Guest restriction | **PASS** | Offline guest can use computer play; online and LAN admission controls remain disabled. OfflineGuest and OfflineGuestNavigation passed. |
| Staging endpoint and provider isolation | **PASS — static/config validation** | tools/tests/test_master94_android_isolation.ps1 passed 25 checks for the staging Worker endpoint, Supabase project hlqwjmijgnodkrzsabpm, and isolated Android storage aliases. |
| P0 drag preview | **PASS — rendered local regression** | D3D11 PIE test passed with 30 screenshots and actual Slate mouse capture/down/move/up: Saved/Master8/P0PIE-e04406bda6524d1cb4f912191a947dd1/Automation/index.json. |
| Existing LAN UDP path | **PASS — local loopback regression** | Four local encrypted UDP fixture processes completed 9 hands, 6 disconnect/reconnect cycles, 943 observed states, private-hand isolation, and four menu returns: Saved/Master8/UDPReconnect-09578af01a5d4c4dac51d3486257f25a/summary.json. |
| Backend TypeScript and local Durable Object suite | **PASS** | npm run check passed; npm test passed 111/111 in Backend/CloudflareMultiplayerPoC/.verification/master96-a32033dfdfff48ba87ac6bd2d51868e8. |
| PowerShell 5.1 compatibility | **PASS** | tools/validate_master96_regressions.ps1 parsed and ran in Windows PowerShell 5.1; the 20-test suite passed with 2 guest-cleanup warnings and 0 failures. tools/tests/verify_master92_stdin_compat.ps1 also passed on PowerShell 5.1.26100.9711. |
| Current Worker round-completion privacy | **BLOCKED** | The Worker source currently puts raw final hands in lastRound.players[*].hand and forwards lastRound unchanged through publicState(). The client now rejects those frames fail-closed, but cannot remove a disclosure already sent over the network. |
| Real authenticated Unreal online lobby | **NOT TESTED** | The MASTER 9.2 scripted remote acceptance passed 13/13 checks, including four real staging logins, but this menu build has not yet been exercised by four real Unreal clients. |
| Independent-network four-player gameplay, 101 completion, real reconnect, latency, and Android touch | **NOT TESTED** | These require separate real-client/device evidence. |

The two Master 9.6 warnings come from the intentional offline-guest protected-session-cleanup rejection scenario. Both affected tests completed successfully; no automation test failed.

## Implemented flow

The main menu now has three distinct routes:

1. KOMPÜTERƏ QARŞI starts the existing offline guest/computer flow.
2. ONLAYN OYUN opens authenticated Cloudflare room controls:
   - ONLAYN OTAQ YARAT calls POST /matches.
   - ONLAYN OTAĞA QOŞUL calls POST /matches/{matchId}/join with the strict join_match action envelope.
   - The input is checked as a lowercase 32-character hexadecimal match id. LAN room codes cannot reach the authenticated Worker path.
3. YERLİ ŞƏBƏKƏ (LAN) opens only the existing LAN create and join controls. Its UDP implementation is unchanged.

The online lobby presents the authoritative Worker room id, member/seat state, ready state, host-only start state, and an online-only leave button. It routes select_seat, set_ready, start_match, gameplay actions, reconnect recovery, and the existing authoritative table projection through the Cloudflare transport. No local bots or fabricated room members are used for online state.

The leave operation is limited to pre-match waiting and lobby_ready states. The Durable Object removes a leaver before broadcasting, so its normal socket result is 4003/not_member; the client treats that as a successful leave only when it already has a locally pending authenticated leave_match. Every other close remains a failure path.

Guest mode remains offline-only. It cannot create, join, receive a ticket for, or enter an online room.

## Privacy and protocol defense

The Unreal client now accepts resolved-round public summaries only in this shape:

    { "seat": number, "points": number, "pips": number }

It rejects a public snapshot or event containing lastRound.players[*].hand, clears the remote projection and token-bearing transport state, stops recovery, returns the transport mode to neutral UDP, and keeps an Azerbaijani security error visible. The local regression covers safe four-player snapshots/events and rejection of synthetic raw-hand frames.

This is a client-side containment measure. It does not make the current Worker safe at round completion. The smallest required staging-only Worker fix is to retain complete hands internally for scoring while redacting the public projection:

    lastRound.players -> [{ seat, points, pips }]

Apply that transformation in publicState(), add snapshot and WebSocket-event regressions that prove no other player's final tiles are emitted, then deploy only dominonline-multiplayer-staging after separate approval. Until then, do not run a live match through round completion or claim online gameplay completion as PASS.

## Relevant files

- Source/Dominonline/DominoMainMenuWidget.cpp and .h — separate computer, online, and LAN routes; invite validation; guest gating; Android input-panel behavior.
- Source/Dominonline/DominoCafeMenu.cpp — responsive café menu treatment for the online input panel.
- Source/Dominonline/DominoSeatLobbyWidget.cpp and DominoPrototypeHUDWidget.h — Cloudflare lobby leave control and touch/mouse binding.
- Source/Dominonline/DominoPlayerController.cpp and .h — leave request and confirmed-leave return to the main menu.
- Source/Dominonline/DominoOnlineTransport.cpp and DominoTransportSubsystem.* — authenticated create/join/leave lifecycle, constrained close handling, safe error classification, and fail-closed protocol cleanup.
- Source/Dominonline/DominoTransportProtocol.cpp, DominoMatchViewModel.*, and DominoPresentationState.cpp — public resolved-round validation and no opponent final-tile presentation.
- Source/Dominonline/DominoMaster96ProtocolTest.cpp and DominoMaster6Test.cpp — resolved-round privacy, leave envelope, close handling, and fail-closed regressions.
- tools/validate_master96_regressions.ps1 — Windows PowerShell 5.1-compatible local validation runner.

## Re-run commands

Run the local Master 9.6 regression set:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\validate_master96_regressions.ps1

Run the rendered drag-preview regression separately:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\validate_master8_p0.ps1

Run the local four-client LAN regression separately:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\validate_master8_loopback.ps1

For future real Windows staging validation, use four distinct staging accounts and the Development command recorded in MASTER_9_3_INDEPENDENT_NETWORK_GAMEPLAY_REPORT.md, including -DominonlineStaging. Enter credentials only through the in-game UI. Keep room ids, tickets, tokens, emails, passwords, and private hands out of evidence.

## Unchanged external resources

No production Supabase project, production balances, staging secrets, Cloudflare account setting, billing setting, Worker version, Durable Object namespace, existing pilot Worker/namespace, Android artifact, signing material, installation, or Google Play resource was modified by this work.
