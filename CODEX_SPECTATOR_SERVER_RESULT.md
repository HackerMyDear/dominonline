# Spectator server result

Implemented server spectator mode within `Backend/CloudflareMultiplayerPoC`. Existing rematch-offer, shared table-link and other in-progress changes were preserved. No deploy, commit or push was performed.

## Files changed by this task

- `Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts`: spectator ticket migration/admission, bounded socket admission, read-only message handling, safe projections, membership promotion, social filtering and completed-table rematch replay.
- `Backend/CloudflareMultiplayerPoC/src/pilot/PilotGuard.ts`: spectator connections/messages/disconnects can preserve inactivity and registry membership while retaining lease checks and rate budgets. Completed matches retain bounded leases for rematch delivery; connecting to the next table replaces that lease and preserves active-table connection fencing. Added an idempotent `matches.completed` migration, with legacy completed-row repair that changes neither retention nor activity.
- `Backend/CloudflareMultiplayerPoC/src/worker.ts`: forwards the spectate header, avoids spectator ticket/upgrade activity touches, recognizes `spectators_full`.
- `Backend/CloudflareMultiplayerPoC/test/gateway.test.ts`: verifies authenticated Worker header forwarding and spectator upgrade without another spectate header.
- `Backend/CloudflareMultiplayerPoC/test/spectator.test.ts`: eleven spectator integration/regression tests.
- `Backend/CloudflareMultiplayerPoC/test/spectator-worker.ts`: local-only test fixture, accelerated round deadlines and Guard inspection.
- `Backend/CloudflareMultiplayerPoC/test/windows-account-preload.cjs`: test-only fallback for this sandbox's failing Windows account lookup; no dependency or production changes.
- `CODEX_SPECTATOR_SERVER_RESULT.md`: this report.

## Exact client contract

### Ticket

Use the existing authenticated endpoint:

```http
POST /matches/<32-hex-match-id>/ticket
Authorization: Bearer <signed-in-account-JWT>
X-Domino-Spectate: 1
```

For a non-member, a successful response has the existing ticket fields plus `spectator: true`:

```json
{"v":1,"type":"ticket","spectator":true,"ticket":"<64-hex-token>","expiresAt":1234567890000,"social":true}
```

`expiresAt` is the existing 60-second ticket expiry. The existing optional `tableProps: true` response field remains available when requested. A human member using the spectate header receives the normal member ticket, without `spectator: true`.

Spectating does not join, claim a seat or register the watcher as an active player. Tickets are bound to the authenticated account, single-use and retain the original authentication expiry. Ticket spectator status is stored in SQLite using an idempotent `ALTER TABLE ... spectator INTEGER NOT NULL DEFAULT 0`; existing tickets remain member tickets.

Spectators are admitted only to non-tournament, unexpired matches in `waiting`, `lobby_ready`, `playing`, `round_completed`, `extension_vote` or `completed`. Anonymous/guest accounts cannot spectate, including guest-enabled friends-versus-bots rooms. At most six spectator sockets may be open; capacity is checked both when issuing a ticket and atomically when upgrading, so pre-issued tickets cannot exceed the limit.

### WebSocket and snapshots

Use the existing authenticated upgrade:

```http
GET /matches/<id>/ws
Authorization: Bearer <same-account-JWT>
Upgrade: websocket
X-WebSocket-Ticket: <ticket>
```

The spectate header is unnecessary on the upgrade: the ticket carries its permission. Initial `snapshot` and subsequent `private_snapshot`/requested `snapshot` frames use the normal protocol with `payload.seat: null` and `payload.hand: []` while watching. Public `event` patches continue normally. No reward/result payload is sent or made accessible to a non-member. Bot-seat identities also cannot expose a hand through a spectator ticket.

Only these spectator messages are accepted:

- Literal string `ping`, answered with literal `pong`.
- `{"v":1,"type":"get_snapshot"}`.
- `{"v":1,"type":"social_hello"}`.

Any action, including socket `join_match`, or `social` send receives the normal `{"v":1,"type":"error","error":"not_member","serverTime":...}` frame without closing the socket. Existing malformed-message, frame-size, authentication, pilot-policy and rate-limit behavior remains enforced. Watchers use the same Guard admission budgets for ping/snapshot/action traffic and the same lease checks/connect limits as members, without extending inactivity or changing gameplay revisions, receipts or players.

Use the existing authenticated HTTP `/join` flow to become a member when a seat is available. The existing spectator socket then follows normal member permissions and snapshots; it no longer consumes a spectator slot.

### Social and the next table

Send `social_hello` to subscribe. Spectators receive only the existing social envelope:

```json
{"v":1,"type":"social","matchId":"<finished-table-id>","seat":0,"social":{"type":"rematch_offer","roomId":"<next-table-id>"}}
```

They receive neither reactions nor paid gifts nor `social_state`. On a completed table, previously stored rematch offers are also replayed to spectators on social hello and on a subscribed `get_snapshot`, covering late arrivals. Clients should tolerate repeated offers for the same room. Watching the completed table does not block connecting to the offered next table; a new connection replaces the old completed-table lease, and the old lease can no longer pass message admission.

### Relevant errors

- **New: `spectators_full` (HTTP 429)** when six spectator sockets are open, at ticket issuance or upgrade. Added to DO/Worker safe error handling.
- `not_member` (HTTP 403) for non-member tickets without the header and tournament membership denial; socket action/social denial uses the same error without closing.
- `guest_friend_room_only` (HTTP 403), reused for guest spectator denial.
- `not_found` (HTTP 404) for missing, abandoned or expired spectator targets.
- Existing `tournament_unavailable` (HTTP 503) when tournament hosting is unavailable; spectating does not bypass tournament admission.
- Existing authentication, invalid/expired ticket, pilot-policy, connection-limit and rate-limit errors remain unchanged.

## Verification

- `npx tsc --noEmit`: PASS (exit 0).
- Full suite: **267 tests passed, 0 failed, 0 skipped** (exit 0; approximately 90.45 seconds).
- Focused spectator plus gateway suite: **15 passed, 0 failed**.
- `git diff --check` for the changed tracked implementation/test files: PASS.

Exact full-suite invocation from `Backend/CloudflareMultiplayerPoC`:

```powershell
$env:NODE_OPTIONS='--require="./test/windows-account-preload.cjs"'
node --import tsx --test test/*.test.ts
```

The full suite includes the original 256 tests plus eleven new spectator tests. The existing gateway test was extended without changing its test count.

The sandbox's ordinary `node --import tsx --test ...` initially failed before loading tests because `os.userInfo()` throws `uv_os_get_passwd ENOMEM`. Tests run with a narrowly scoped test-only preload via `NODE_OPTIONS`; it catches only that failed system lookup. All real Worker/DO/SQLite/WebSocket logic remains exercised by Miniflare/workerd.

Regression cases were observed failing before their fixes, including completed-table lease admission, bot-seat hand exposure, late rematch replay, shared rate budgets and next-table lease fencing. An independent review found no remaining material issues after fixes.
