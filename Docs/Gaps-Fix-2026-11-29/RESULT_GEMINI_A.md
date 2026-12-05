# Result — Gemini A: Return to an active online match (C5) + foreground liveness (I1)

## What changed

### Backend (Cloudflare Worker)
No new `wrangler.jsonc` bindings or migrations were needed; the user-to-active-match index lives in `PilotGuard`'s existing SQLite Durable Object.

- `Backend/CloudflareMultiplayerPoC/src/pilot/PilotGuard.ts`
  - Added `user_matches (user TEXT PRIMARY KEY, match_id TEXT NOT NULL, updated_at INTEGER NOT NULL)` table, automatically pruned in `clean(now)`, `cancel`, `finish`, and `alarm()`.
  - Updated `reserve`, `reserve_quickplay` (now accepts `users` roster), and `connect` to index active human members in `user_matches`.
  - Added control ops `my_active_match` (rate-limited at 30/min per user), `member_join`, `member_leave`, and `clear_active_match`.
- `Backend/CloudflareMultiplayerPoC/src/quickplay/QuickPlayQueue.ts`
  - Passed `users: selected.map((t) => t.userId)` in `reserve_quickplay` so every matched Quick Play human is indexed immediately.
- `Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts`
  - Updated `mutate()` to record `member_join` on `join_match`, clear `member_leave` on lobby `leave_match`, and require `!before.botSeats?.includes(p.seat!)` on `membershipResume`.
  - Updated `startQuickPlay()` to clear `member_leave` for humans replaced by bots after the 20 s join deadline.
  - Added private DO endpoints `GET /active-status` (advances expired `quickPlayJoinBy`, verifies match is live/non-terminal and caller holds a human seat, returns `{ active, matchId, mode, status, seat }`) and `POST /active-leave` (leaves an unstarted lobby via `leave_match` to release capacity immediately, and closes any lingering socket for the caller).
- `Backend/CloudflareMultiplayerPoC/src/worker.ts`
  - Added `GET /my-active-match` (full HTTPS/IP/JWT/allowlist/ban/rate-limit gates; queries `PilotGuard` then confirms live human membership with `MatchDurableObject`; returns `200 { v: 1, type: "active_match", matchId, mode, status, seat }` or `204 No Content` and clears stale entries).
  - Added `POST /my-active-match/leave` (optional `{ matchId }` body; clears `user_matches` and forwards `/active-leave` only for the caller's own indexed match; returns `200 { v: 1, type: "active_match_left", cleared }`).
- `Backend/CloudflareMultiplayerPoC/test/active-match.test.ts` (new)
  - Covers auth/allowlist/ban/204 checks, Quick Play rejoin after socket drop + 204 for missed joiners, Friends-vs-Bots rejoin for host/friend + intentional leave isolation, unstarted-lobby dismissal freeing capacity, and online room lobby `leave_match`.

### Client (Unreal Engine 5.8 C++)
- `Source/Dominonline/DominoTransportSubsystem.h`
- `Source/Dominonline/DominoTransportSubsystem.cpp`
- `Source/Dominonline/DominoOnlineTransport.cpp`
  - **Foreground liveness probe (I1)**: `HandleApplicationEnteredForeground()` now probes live non-terminal Cloudflare matches while `Connected` or `MatchRecovered` by sending `"ping"` + `{"v":1,"type":"get_snapshot"}` and arming a 5 s `ForegroundProbeDeadline` (or immediately reconnecting if the socket is already closed). Any valid inbound server frame clears `ForegroundProbeDeadline`; expiring the 5 s deadline in `TickOnlineRecovery()` calls `ReconnectOnline()`.
  - **Active-match bridge & intentional leave**: Added `SendAuthenticatedWorkerRequest(...)` and `RejoinActiveMatch(MatchId, Mode)` (delegating to `BeginOnlineRoom` with `bFriendsVsBots = (Mode == "friends_vs_bots")`) so tokens stay private to `UDominoTransportSubsystem`. In `DisconnectTransport()`, leaving a live non-tournament Cloudflare match without a confirmed lobby leave notifies `UDominoActiveMatchSubsystem::MarkMatchDismissed(...)` and sends `POST /my-active-match/leave` so no banner appears after returning to the main menu on purpose.
- `Source/Dominonline/DominoActiveMatchSubsystem.h` (new)
- `Source/Dominonline/DominoActiveMatchSubsystem.cpp` (new)
  - New `UGameInstanceSubsystem` that queries `GET /my-active-match` when the account becomes `Ready` on the main menu, on main-menu entry, and on foreground return while on the main menu.
  - Strictly validates responses (`ParseActiveMatchResponse`), suppresses dismissed match IDs across racing responses, monitors pending rejoins so failures clean up `DisconnectTransport()` instead of stranding the transport, and manages viewport mounting of `UDominoActiveMatchBannerWidget` (Z-order `178`).
- `Source/Dominonline/DominoActiveMatchBannerWidget.h` (new)
- `Source/Dominonline/DominoActiveMatchBannerWidget.cpp` (new)
  - Non-modal safe-area top glass banner (styled after `UDominonlineSocialInviteWidget`, with gold accent rim) displaying `"Davam edən matçın var"` with **"Qayıt"** (`RejoinActiveMatch`) and **"İmtina"** (`DismissActiveMatch`) buttons.
- `Source/Dominonline/DominoTextCatalogRejoin.inl`
  - Added UTF-8 English/Azerbaijani entries for the active-match banner and status messages (`You have an active match`, `Return`, `Dismiss`, `Returning to match…`, `Could not return to match.`).
- `Source/Dominonline/DominoActiveMatchTest.cpp` (new)
  - `IMPLEMENT_SIMPLE_AUTOMATION_TEST` (`ProductFilter`) unit tests covering response parsing, subsystem check/rejoin/dismiss/suppression/logout lifecycle, foreground liveness probe (`ping` + `get_snapshot`, `pong` clear, 5 s timeout -> `MatchRecoveryPending`, completed-match skip), and UTF-8 Azerbaijani localization lookup.

## How to test

1. **Worker typecheck & tests** (from `Backend/CloudflareMultiplayerPoC`):
   ```bash
   npm run check
   node --import tsx --test --test-concurrency=1 test/*.test.ts
   ```
   Verify `test/active-match.test.ts` and all existing Worker tests (`pilot.test.ts`, `quickplay.test.ts`, etc.) pass, and `npm run pilot:check` succeeds.
2. **Unreal build & automation tests**:
   - Build the Dominonline Editor target and run automation filter:
     `Dominonline.ActiveMatch.Unit`
   - Confirm all 4 tests pass (`ParseResponse`, `LifecycleAndDismiss`, `ForegroundLivenessProbe`, `LocalizationCatalog`).
3. **Manual E2E checks (Android / Desktop)**:
   - **Quick Play & FvB kill-and-rejoin (C5)**: Start a Quick Play or Friends-vs-Bots match until cards are dealt -> force-kill the app -> relaunch -> wait for sign-in on Main Menu -> verify top banner `"Davam edən matçın var"` with `"Qayıt"` and `"İmtina"` -> tap `"Qayıt"` -> verify you land back in your exact seat with your current hand.
   - **Intentional leave (C5)**: Inside an active online match, open Settings -> double-tap `"ANA MENYUYA QAYIT"` -> verify no rejoin banner appears on the Main Menu.
   - **Dismiss (C5)**: Force-kill mid-match -> relaunch -> tap `"İmtina"` -> verify banner disappears and stays gone after background/foreground cycle.
   - **Foreground liveness (I1)**: Mid-match on Android, switch networks / drop Wi-Fi while screen is locked -> unlock phone -> verify transport either syncs a fresh snapshot immediately or enters `"Matç bərpa olunur…"` within ~5 s instead of staying frozen for 60 s.

## Open questions
- None blocking. Note that anonymous offline guests in Friends-vs-Bots do not have a persisted session across app kills (`GuestFriendSession` is in-memory only), so the client rejoin banner intentionally runs only for signed-in accounts (`Account->IsReady()`).

## Needs from others
- None required for compilation or functionality (`DominoText.cpp` already includes `DominoTextCatalogRejoin.inl`, and `UDominoTransportSubsystem` already bridges `UDominonlineAccountSubsystem` credentials).
- Reminder for deploy: deploy the updated Cloudflare Worker before testing `GET /my-active-match` and `POST /my-active-match/leave` against staging/production.
