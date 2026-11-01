# Phase 3 pilot gate

All protected endpoints additionally require the enabled server pilot and an allowlisted verified JWT subject. Missing/empty allowlist fails closed. The WSS ticket is now header-only, never a query credential. Persistent caps and rate limits are in [PHASE3_PILOT_REPORT.md](PHASE3_PILOT_REPORT.md). Additional errors: `pilot_disabled`/`pilot_config_invalid`/`pilot_unavailable` 503, `pilot_forbidden` 403, `rate_limited`/`active_match_limit`/`connection_limit`/`resource_limit` 429, `query_credentials_forbidden` 400. Account max one authenticated lease; same-match reconnect supersedes old session, another match is rejected. Socket expiry includes the two-hour match lifetime.

# Protocol v1

All production HTTP endpoints require `Authorization: Bearer <Supabase access token>` over HTTPS except `/health`; the WebSocket upgrade also requires a verified bearer token. The Worker verifies the token; the `sub` UUID is the only account identity used. Bodies are JSON and capped at 4096 bytes for actions. Times and deadlines are Unix milliseconds. Match IDs are 32 lowercase random hexadecimal characters. Errors have `{ "v":1, "type":"error", "error":"code", "serverTime":... }`; no hidden state is attached. The authenticated client joins with the unpredictable match ID supplied by its inviter. This prototype has no public directory or room password.

| Method / endpoint | Request | Response |
| --- | --- | --- |
| `POST /matches` | Empty body; bearer token | `created` with `matchId`, `stateVersion:0` |
| `POST /matches/{id}/action` | Action envelope below | `ack` with `stateVersion`, `moveId`, `duplicate` |
| `GET /matches/{id}/snapshot` | Bearer token | `snapshot` with public state plus only own `seat` and `hand` |
| `POST /matches/{id}/ticket` | Bearer token | Single-use random ticket and 60-second ticket expiry |
| `GET /matches/{id}/ws` | WebSocket upgrade with `X-WebSocket-Ticket: <ticket>` and `Authorization: Bearer <token>` | Initial private `snapshot`, then events |

The ticket is a short-lived header credential and should be kept out of client logs, telemetry and browser history. It is consumed once, only by the same verified account that requested it. Only one outstanding ticket per account per match is kept; requesting another invalidates the previous ticket. The WebSocket session expires with the verified access token, not with the ticket. Refresh Supabase login and request a new ticket before or after closure code 4001.

Action envelope, also accepted as a WebSocket text message:

```json
{"v":1,"type":"action","moveId":"unique-uuid-or-random-id","expectedVersion":12,"action":{"type":"play_tile","tileId":10,"side":"left"}}
```

`moveId` is 8–80 ASCII letters, digits, `_` or `-`. The same authenticated user and ID with the same action returns the prior acknowledgement; reuse with another action is rejected. Every accepted action increments `stateVersion`. Repeating the current seat or ready value with a new move ID is rejected as `no_state_change`. Envelope and action keys are strictly allowlisted. Legal action objects:

| Type | Fields | Rule |
| --- | --- | --- |
| `join_match` | none | Waiting lobby, maximum four accounts |
| `select_seat` | `seat: 0..3` | Unique and changeable until start; resets own ready flag |
| `set_ready` | `ready: boolean` | Assigned seat only |
| `start_match` | optional `target: 3, 5, 6` | Lobby owner and four ready seats |
| `play_tile` | `tileId`, `side: left/right` | Current turn, owned tile and legal placement |
| `pass_turn` | none | Current turn, no legal move, board opened |
| `start_next_round` | none | One acknowledgement per seated player; after all four, continue |
| `vote_extension` | `vote: boolean` | One vote per seat during extension phase |
| `leave_match` | none | Removes lobby membership; rejected with `invalid_phase` during active play (disconnect the socket to reconnect later) |

`tileId = minPip*7 + maxPip` for pips 0..6. Public board tiles have `id,left,right,side,sequence`. `left/right` are oriented pips. The public snapshot includes status, seats and ready flags, board, hand counts, turn, `deadline`, `setScores`, `matchWins`, target, round, last-round result and winner. Public `lastRound.players` entries contain exactly `{ seat, points, pips }`; raw hands remain in authoritative match state and are omitted even after a round resolves. Public projections omit account UUIDs and session or ticket material. The private snapshot adds only `seat` and `hand` for the verified member.

WebSocket `event` messages contain `matchId`, `stateVersion`, `moveId`, `serverTime`, and a `patch` of changed public fields. Normal plays include a single `placement` instead of retransmitting the board. New deals include a `private_snapshot` for each recipient. Obsolete `continued` and `vote` fields are explicitly cleared with `null`; clients must apply these clears. The client applies an event only if its version is exactly localVersion+1. On any gap, `stale_version` response, resume, app foreground, or reconnect, request `get_snapshot` as `{ "v":1,"type":"get_snapshot" }` over the socket or use the HTTP snapshot. A raw `ping` receives `pong` through the rate-limited handler; it counts toward the account message budget. `ack` may arrive before or after its `event`; version and move ID resolve ordering.

Common error codes: `unauthenticated`, `invalid_token`, `auth_unavailable`, `no_state_change`, `session_superseded`, `auth_expired`, `invalid_ticket`, `not_member`, `already_member`, `already_continued`, `not_seated`, `seat_taken`, `lobby_not_ready`, `owner_required`, `not_your_turn`, `tile_not_owned`, `required_double`, `illegal_placement`, `tie_lock_forbidden`, `legal_move_exists`, `turn_expired`, `stale_version`, `move_id_conflict`, `malformed_message`, `message_too_large`, `rate_limited`, `internal_error`. Auth dependency failure is HTTP 503, invalid/expired credentials are 401. HTTP stale version is 409; forbidden membership is 403; malformed actions are 400; oversized messages are 413. A WebSocket closes with 4001 on expired auth, 4002 when superseded by a newer login, and 4008 on rate limit.

This protocol uses WebSockets for turn events only. It does not tunnel Unreal replication.

Internal server/SQL failures return HTTP 500 with `internal_error`, without a database diagnostic or hidden state.
