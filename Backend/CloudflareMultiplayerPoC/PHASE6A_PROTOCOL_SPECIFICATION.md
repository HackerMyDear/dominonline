# Phase 6A — protocol specification

Tarix: 15 oktyabr 2026 (Bakı). This is a source-derived summary of API_PROTOCOL.md and current route/engine types; it does not add a schema.

## Authentication and routes

- HTTPS HTTP except public GET /health requires Authorization: Bearer <Supabase access token>.
- POST /matches creates a private match and returns matchId/stateVersion.
- POST /matches/{id}/action takes v1 action envelope: type, moveId (8–80 ASCII letters/digits/_/-), expectedVersion, action. Body capped at 4096 bytes. Success ack contains version, move ID and duplicate result.
- GET /matches/{id}/snapshot returns public match state plus only caller seat and hand.
- POST /matches/{id}/ticket returns a one-use ticket valid 60 seconds.
- GET /matches/{id}/ws upgrades with bearer auth and X-WebSocket-Ticket header; ticket is not a query parameter.

## Actions

join_match; select_seat with seat 0–3; set_ready boolean; start_match with target 3/5/6; play_tile with tileId and left/right; pass_turn; start_next_round; vote_extension boolean; leave_match in lobby. Seat pairs 0+2 vs 1+3 are team assignments, not public hand visibility.

Tile ID is min pip × 7 + max pip for pips 0–6. Only the turn owner with owned/legal tile may play. PASS only when no legal move and board is opened. Stale state is rejected; same user+moveId+same action returns prior ack; conflicting reuse is rejected.

## Snapshots and WebSocket events

Public snapshot fields include status, seat occupancy/readiness, board, hand counts, turn/deadline, set scores, match wins, target, round and result/winner fields. Private payload adds caller seat/hand only. Event envelope includes matchId, stateVersion, moveId, serverTime, and changed-public-field patch; normal play can carry placement rather than full board. Deal event can include recipient private_snapshot.

Client accepts only exact next version; on version gap, reconnect, app foreground, resume or stale response fetch fresh snapshot. ACK/event order is not guaranteed; version+moveId identify applied action. Raw ping returns pong under message limit. Auth expiry closes socket with 4001, superseded session 4002, rate limit 4008.

## Error families

Protocol/source errors include unauthenticated, invalid_token, auth_unavailable, pilot_disabled, pilot_config_invalid, pilot_unavailable, pilot_forbidden, rate_limited, active_match_limit, connection_limit, resource_limit, query_credentials_forbidden, stale_version, move_id_conflict, malformed_message, message_too_large, not_member, not_your_turn, tile_not_owned, required_double, illegal_placement and internal_error. Full contract remains API_PROTOCOL.md.

## Wire-level message names and status

- POST /matches success is created with matchId and stateVersion 0.
- Action success is ack with stateVersion, moveId and duplicate. A repeated identical user/moveId/action can return the prior acknowledgement; an action conflict is rejected.
- HTTP GET snapshot returns the snapshot envelope containing the public state and caller-only seat/hand. A non-member is rejected; no other account hand or UUID is included.
- Ticket response contains the single-use ticket; its lifetime is 60 seconds. The upgrade ticket is passed in X-WebSocket-Ticket, never in the URL.
- Socket server frames include event patches, recipient private_snapshot on a deal, ack, error, and pong for ping. Clients must apply explicit null clears for obsolete continued/vote fields and accept only localVersion + 1.
- Snapshot resync over WebSocket request is v=1, type=get_snapshot. A client can instead call the HTTP snapshot endpoint.
- Additional common errors from the source contract: no_state_change, session_superseded, auth_expired, invalid_ticket, already_member, already_continued, not_seated, seat_taken, lobby_not_ready, owner_required, legal_move_exists and turn_expired.
- HTTP stale version is 409; forbidden membership is 403; malformed input is 400; oversized message is 413; auth dependency outage is 503. WebSocket close codes are 4001 for expired auth, 4002 for a superseded session and 4008 for rate limit.

The exact current contract, including status envelopes and patch behavior, is API_PROTOCOL.md. If code and this summary differ, follow the API_PROTOCOL.md and implementation.
