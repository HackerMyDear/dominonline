# Phase 6A — Unreal handoff

Tarix: 15 oktyabr 2026 (Bakı).

## Status: UNREAL INTEGRATION NOT READY

This task did not edit Unreal C++, Blueprints, assets, config or Android packaging. Backend local protocol can be handed to the client team for a controlled integration branch, but no Unreal network module, token lifecycle, serialization, UI flow or packaged client was implemented or verified.

## Client contract

1. Use Supabase Auth to obtain current access token; never put it in logs. Send bearer token over HTTPS to protected HTTP routes and in WS upgrade authorization.
2. Create with POST /matches; invite only the returned opaque match ID. Other players POST join_match through action envelope.
3. Select a unique seat 0–3, set ready; owner starts four ready seats with target 3, 5 or 6.
4. Use snapshot as authoritative bootstrap. Display own hand only. Never derive or request teammate/opponent private hands.
5. Submit action envelope with v=1, fresh idempotent moveId, expectedVersion and current user's action. Handle ack/event in either order.
6. Open WS only after POST ticket and pass ticket in X-WebSocket-Ticket header. Do not place token/ticket in URL, analytics, crash dump or history.
7. Apply only event version +1. On gap, stale_version, disconnect, refresh or app resume, request snapshot or v1 get_snapshot message.
8. Handle auth expiry/relogin, reconnect as same identity, and close codes 4001/4002/4008. Do not assume creator owns match lifetime.
9. Implement PASS only when server permits it; timeout and scoring come from server state. Treat server result as authoritative.
10. On completion show public result/state. Persistence to Supabase is not asserted by this local backend proof.

For exact endpoint schemas, action types, event fields and error list use PHASE6A_PROTOCOL_SPECIFICATION.md and API_PROTOCOL.md. Before READY, implement and review Unreal client auth, HTTP/WS transport, strict payload serialization, seat/private-state model, state resync and device-based tests. No live pilot or APK is authorized by this handoff.
