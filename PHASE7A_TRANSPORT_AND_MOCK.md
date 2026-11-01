# Phase 7A — Transport and Local Mock

## IMPLEMENTED

Added:

- `Source/Dominonline/DominoTransportProtocol.h/.cpp` — backend-v1 match/move ID checks, exact action allowlists, action serialization, WebSocket snapshot request and strict inbound JSON validation.
- `Source/Dominonline/DominoMockMatch.h/.cpp` — a deterministic four-seat fixture that emits a valid snapshot, legal placement event, PASS turn/deadline event, round score update, next-round event and private deal snapshot.
- `Source/Dominonline/DominoTransportSubsystem.h/.cpp` — GameInstance subsystem with UDP (default), Cloudflare WebSocket and standalone-only LocalMock modes.
- `Source/Dominonline/DominoTransportTest.cpp` — protocol and mock automation coverage.
- `WebSockets` private module dependency in `Dominonline.Build.cs`.

The Cloudflare mode requests `POST /matches/{id}/ticket` with a bearer header, then opens `wss://.../matches/{id}/ws` with `Authorization` and `X-WebSocket-Ticket` headers. Tokens/tickets are not put in a URL or UI/log message; temporary application token strings are cleared after request/socket setup. Connection attempts are explicit, duplicate in-flight attempts are rejected, and the subsystem does not run an automatic reconnect loop.

Inbound frames are restricted to protocol v1 `snapshot`, `private_snapshot`, `event`, `ack`, `error`, and raw `pong`. Events must be exactly the next state version; a gap requests one fresh snapshot and withholds the stale event from native listeners. Snapshot validation rejects public `hand`/`hands` fields. PASS is represented by the backend's turn/deadline patch because protocol v1 has no public pass marker. Team mapping stays local: seats 0/2 are Team A and 1/3 are Team B; no team field was added to backend messages.

The mock only replays fixed protocol fixtures. It is rejected unless the current world is `NM_Standalone` and does not create rooms, sockets or production requests.

## COMPILED

- UE 5.8.3 `DominonlineEditor Win64 Development` build succeeded, including UHT, compile, link and target metadata.

## TESTED

- `Dominonline.Transport.ProtocolValidation` — valid/invalid IDs, team mapping, sequential versions, action allowlists, required ack/error envelope validation and malformed JSON.
- `Dominonline.Transport.LocalMockProtocolFlow` — private/public hand isolation, four seats/team mapping, legal placement frame, PASS patch, score update, round transition and private snapshot.
- Both new tests passed in the final post-validation run.
- Cloudflare backend `npm run check` and `npm test` also passed; backend results are recorded in `PHASE7D_TEST_RESULTS.md`.

## BLOCKED

- A live WebSocket handshake and authenticated match session require the unavailable authorized Supabase/Cloudflare pilot environment. No live endpoint was contacted.
- Existing account token storage is intentionally private. The transport has an explicit native token argument but no account-to-transport login bridge or UI action is wired yet.

## NOT VERIFIED

- End-to-end Cloudflare gameplay, reconnection against a real server, Android WebSockets compilation and behavior in a rendered Editor session.
- The transport relays validated frames but does not yet map them into the legacy replicated `ADominoGameState` or replace existing UDP gameplay.
