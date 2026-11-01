# Phase 9E — Lifecycle and reconnect safety

**Status: TESTED for local teardown/state paths; asynchronous live-service teardown is NOT VERIFIED.** No use-after-free or stale-state failure was observed in the executed suites.

## Source audit

- `DominoTransportSubsystem::Deinitialize` stops transport, clears the LocalMock, removes its view-model bindings, clears delegates, and clears the match view (`Source/Dominonline/DominoTransportSubsystem.cpp`).
- `StopActiveTransport` advances a connection generation, unbinds/cancels a ticket request, clears WebSocket callbacks, closes the socket, and releases it.
- WebSocket callbacks capture `TWeakObjectPtr` and the generation, marshal to the game thread, and check object validity, shutdown state, and generation before touching the subsystem.
- `ADominoGameMode::EndPlay` clears hand-presentation and gameplay timers. Seat/controller ownership uses weak controller references.

## Executed lifecycle coverage

- The 100-match batch reinitializes the authoritative match state 100 times in a dedicated world and completes three disconnect/reconnect cycles in seed 900005.
- The reconnect path verifies that a disconnected seat becomes bot-controlled for recovery, then returns to human control after reconnect.
- The same simulation checks inventory, turn owner, and public hand privacy after every action; seed 900006 checks rejected out-of-turn input leaves state unchanged.
- `Dominonline.Transport` and `Dominonline.HandEnd.Unit` passed, including LocalMock view/action lifecycle and hand-result UI/state flow. `Dominonline.Domino3DPrototype` exercises board/hand actor refresh and reset. The simulation world is explicitly cleaned up at test end.
- The local backend suite passed 81/81, including local signed-identity, WebSocket reconnect, lease fencing, snapshot, and restart tests; this is local test infrastructure, not a production connection.

## Remaining limits

The automation did not destroy a world while a real WebSocket or HTTP request was in flight, inject late production backend events after disconnect, measure timer/delegate counts over hours, or measure memory growth. Authentication expiry is covered by local protocol/backend tests and source handling, not a live Supabase session. Those cases remain **NOT VERIFIED**; no lifecycle defect was confirmed that justified a speculative product-code change.
