# Audit 2026-11-28 — online / friends mode (Gemini 4 Neon High + Claude verification)

Sources: RESULT_GEMINI_FRIENDS.md (11 findings), RESULT_GEMINI_CORE.md (15 findings).
Every fix below was checked against the code by Claude before changing it.

## Fixed (uncommitted)

| # | Problem | Fix | Files |
|---|---------|-----|-------|
| 1 | P0: "Başla (botlarla)" kicked both players out. The server sends `bot_seats` in an event patch; a second, stale allowlist in the client rejected it as `unknown_patch_field`, so the client failed closed ("security check failed"). It also hit Quick Play whenever a bot filled a missing seat. | Added `mode` and `bot_seats` to the event allowlist + regression test `Dominonline.Master9_6.Unit.RoomModePatchAccepted` | DominoTransportProtocol.cpp, DominoMaster96ProtocolTest.cpp |
| 2 | P1: The client never sent a keepalive. The Worker abandons a room after 3 minutes without client traffic, so a lobby waiting for a friend to type the invite code died. | Client sends `ping` every 60 s while the WebSocket is connected | DominoTransportSubsystem.h/.cpp |
| 3 | P0: The ticket expiry was checked against the phone clock. A phone clock about 5 s slow (or 60 s fast) rejected every ticket, so no online mode could connect. | Check against the server's HTTP `Date` header, falling back to the local clock | DominoTransportSubsystem.cpp |
| 4 | P1: When the JWT expired mid-match (close code 4001), the player was stranded on "session expired" even after the token had refreshed. | The recovery tick refreshes the token if needed and reconnects with the fresh token (max 3 tries) | DominoOnlineTransport.cpp, DominoTransportSubsystem.h |
| 5 | P1: When the friends-vs-bots host left (or the room expired), the friend was stuck in a dead lobby with "Connecting…" and a disabled Leave button. | Leave stays enabled when the room is lost and returns to the menu; the hint shows the transport status | DominoSeatLobbyWidget.cpp, DominoPlayerController.cpp |
| 6 | P2: With carry > 0, playing the LAST tile could be rejected as `tie_lock_forbidden`. | `wouldLock` returns false when the hand empties (normal win). Fixed in both the Worker and the C++ rules + Worker test | DominoRules.ts, engine.test.ts, DominoImmediateLockRules.cpp |
| 7 | P1: Social error codes in the client did not match the SQL, so players always saw the generic error. | Mapped the real SQL codes | DominonlineSocialFriends.cpp |

Verification: editor build OK; automation 31/32 + 8/8 rules/simulation (only the known headless failure `FriendRooms.Visual.Menu`); Worker tsc OK, 247/247 tests.

## Needs the user

- Deploy the Worker (fix 6 is server-side). Client fixes 1–5 and 7 need a new Play build.
- **Rule question:** after a locked hand ("balıq"), the next hand currently starts with the locking player's partner when the locker's team lost — that is, the LOSING team (MatchEngine.ts settle). Gemini calls this a P0 bug. It is still the open rule question from 2026-11-23.

## Known, not fixed yet

- Player-hosted rooms ("Otaq aç / Dosta qoşul") advertise the host phone's LOCAL IP and listen on UDP 7777, so they only work on the same Wi-Fi/LAN. Joining from another network fails. Proposal: move friend rooms onto the Cloudflare rooms.
- Friends 2: accepting an invite while inside an online lobby races with the leave confirmation (needs a delegate).
- Friends 4: no "invite friends" button inside the hosted lobby; `CanInvite` ignores closed/full/started rooms.
- Friends 5: the room list is capped at 2 (ROOM_LIST_LIMIT, pending flip to 20) and ordered by id.
- Friends 8 / Core 7: friends-vs-bots `unpaid` flag lost on duplicate retry, and `/result` can be read before finalization.
- Core 5, 6, 13: PilotGuard errors inside the DO (connection_limit after a crash, parked-room 503 for the room list, `finish` failure).
- Core 9, 10, 11: client view model replay/redeal edge cases; `abandoned` status shown as the lobby.
- Core 14: one expired Quick Play ticket expires the whole group.
- Friends 9–11: lobby heading, Back button disabled during guest-session setup, banned players shown "session expired".
