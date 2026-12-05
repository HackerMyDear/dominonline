# Codex task: spectator mode ("İzlə") — SERVER ONLY

Goal: a signed-in player who opens a shared table link after the table is full or already playing can **watch** it instead of failing, and is offered the next table when the match ends (the existing `rematch_offer` social message). Client work is done by Claude separately; you only change `Backend/CloudflareMultiplayerPoC`.

## Files you own
Everything under `Backend/CloudflareMultiplayerPoC/src` and `Backend/CloudflareMultiplayerPoC/test`. Do NOT touch anything outside `Backend/`.
Note: `src/protocol/validation.ts`, `src/match/MatchEngine.ts` (`socialEvent`) and `src/match/MatchDurableObject.ts` were just changed by Claude for `rematch_offer` and `src/invite/TableInvite.ts` + route in `src/worker.ts` for `/t/<id>`; keep those changes.

## Behaviour
1. **Spectator ticket.** `POST /matches/<id>/ticket` with request header `X-Domino-Spectate: 1` (forward it from the Worker to the DO like other headers) issues a spectator ticket WITHOUT membership. Allowed only when: not a tournament object, not anonymous/guest, match exists and status is one of waiting / lobby_ready / playing / round_completed / extension_vote / completed (completed allowed so latecomers still get the rematch offer), and fewer than **6** spectator sockets are open. A member asking with the header just gets a normal member ticket (no downgrade). Store spectator-ness with the ticket (add a column with ALTER the same safe way `auth_expires` was added).
2. **Spectator socket.** `/ws` with a spectator ticket: accepted without membership; attachment gets `spectator: true`. Same pilot guard calls as members (connect lease, rate limits). Initial message is the normal `snapshot` with `privateState(m, user, ...)` — for a non-member this already yields `seat: null` and `hand: []`. NEVER send any hand, private tile or reward data to a spectator. Add a test that asserts the spectator never receives `hand` with any tile at any point of a full played round (deal, plays, round end, next deal).
3. **broadcast():** spectators must not be closed with `not_member`; they receive the same public `event` patches as members and, where members get `private_snapshot`, spectators get one built for a non-member (seat null, hand []). If a spectator later becomes a member (joins an open seat via normal `/join`), normal member rules apply.
4. **Spectator messages:** only `ping`, `get_snapshot` and `social_hello` are accepted. Any action or `social` send returns an error `not_member` (do not close the socket). Spectators never change gameplay, version, receipts, inactivity rules or the player list.
5. **Social:** `social_hello` from a spectator marks the socket social so it receives `social` broadcasts — but spectators must receive ONLY `rematch_offer` events (not reactions, not gifts) and never `social_state`. Update `socialSocket`/broadcast filtering accordingly.
6. **Ticket response** for spectators includes `"spectator": true`.

## Tests (red first)
- engine/DO tests covering 1–6, including: 7th spectator refused (`spectators_full`), guest refused, tournament refused, member header ignored, spectator action refused without close, spectator gets rematch offer but not reactions, no hand leakage across a whole round.
- Run `npx tsc --noEmit` and the full suite `node --import tsx --test test/*.test.ts`; everything must pass (currently 256 tests).
- Add any new error code to the DO/Worker safe-code lists.

## Rules
- Do not deploy, commit or push. Do not weaken any existing security check.
- Report to `CODEX_SPECTATOR_SERVER_RESULT.md` (repo root): files changed, the exact client contract (headers, ticket fields, error codes), test results.
