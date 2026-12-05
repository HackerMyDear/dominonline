Here is the review of the code-free **Friends vs Bots** invitations feature. There are **blockers (2 P0, 3 P1)** plus **3 P2** findings.

---

### Findings

#### 1. [P0] Friends-vs-bots push notifications are never delivered (dropped by `PushSender`) and Android deep-link parsing rejects `match:` targets
- **Location:**
  - [PushSender.ts](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/push/PushSender.ts#L113-L126)
  - [20261129120000_fvb_friend_invites.sql](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261129120000_fvb_friend_invites.sql#L152-L155)
  - [DominoPushSubsystem.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPushSubsystem.cpp#L198-L218)
- **Failure scenario:**
  1. `push_on_room_invite()` enqueues `kind = 'friend_invite'` with `target = 'match:' || new.match_id`.
  2. When the Cloudflare push worker claims the outbox row, `PushSender.ts:117` enforces `(row.kind === "friend_invite" && /^room:.+$/.test(target))`. Because `target` starts with `match:`, `validTarget` is `false` and `send()` returns `"retry"` without ever calling FCM.
  3. The row is retried 5 times across cron ticks and permanently marked `failed`, while still consuming the recipient's `5/hour` `friend_invite` quota in `dominonline_private.push_notices`. Zero push notifications are ever delivered for friends-vs-bots invites.
  4. Even after `PushSender.ts` is fixed, tapping the notification on Android passes `target = "match:<32hex>"` to `FDominoPushDeepLink::Parse()`, which only recognizes `daily`, `tournament:`, and `room:` and silently returns an invalid deep link.
- **Fix:**
  - In [PushSender.ts](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/push/PushSender.ts#L117), allow both `room:` and `match:` targets for `friend_invite` (e.g., `/^(room:[A-Z0-9]{6}|match:[0-9a-f]{32})$/.test(target)` or `/^(room|match):.+$/`).
  - In [DominoPushSubsystem.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPushSubsystem.cpp#L204-L217) (and [DominoMainMenuWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L2190-L2205)), add support for the `match:` prefix (validated as 32 lowercase hex) so tapping the push routes to the invite/friends flow.

---

#### 2. [P0] A failed invite join permanently leaves `UDominoTransportSubsystem` in `CloudflareWebSocket` mode on the Main Menu, locking the player out of all online modes
- **Location:**
  - [DominonlineSocialFriends.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L205-L213)
  - [DominoOnlineTransport.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L118-L134) and [DominoOnlineTransport.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L308-L320)
  - [DominoMainMenuWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1556-L1570)
  - [DominoPlayerController.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPlayerController.cpp#L384) and [DominoPlayerController.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPlayerController.cpp#L1322-L1360)
- **Failure scenario:**
  1. Friend B is on the Main Menu (not inside the `"Dostla botlara qarşı"` panel with `bFriendsVsBotsConnecting == true`) and taps **Join** on Friend A's invite banner.
  2. `AcceptInvite()` redeems the invite and calls `Account->BeginFriendsVsBots(MatchId, false)` -> `Transport->BeginOnlineRoom(...)`, which sets `Mode = EDominoTransportMode::CloudflareWebSocket`, `bFriendsVsBotsRoom = true`, and `State = Connecting`.
  3. The Worker rejects `POST /matches/<MatchId>/join` because Friend A left (`404 not_found`), another friend took seat 2 (`400 match_full`), the match started (`400 invalid_phase`), or the network fails. `StartOnlineRoomRequest()` sets `State = ConnectionFailed` (or `AuthenticationExpired`) **without resetting `Mode` back to `Udp`**.
  4. `DominoMainMenuWidget::NativeTick()` (`DominoMainMenuWidget.cpp:1556`) only calls `T->DisconnectTransport()` and surfaces `Status` when `bFriendsVsBotsConnecting && LastPanelName == TEXT("Dostla botlara qarşı")`. Neither is true for an invite-banner join, and `DominoPlayerController.cpp:384` never enters the lobby because `GetRemoteMatchView().bValid` is `false`.
  5. Result: No error is shown, `Mode` stays stuck at `CloudflareWebSocket`, and every subsequent `BeginOnlineRoom` (`:120`), `RefreshOnlineRooms` (`:51`), `BeginTournamentSession` (`:180`), and `StartVariantFromMainMenu` (`DominoPlayerController.cpp:1281`) rejects because `Mode != Udp`. The player cannot join another invite, browse/create online rooms, enter tournaments, or play variants until restarting the app (or opening `"ONLAYN OYUN"` and pressing Back).
  6. Additionally, while the invite join is still `Connecting`, tapping **Play vs Computer** calls `StartVsComputerFromMainMenu()` (`DominoPlayerController.cpp:1322-1360`), which does not check `!IsCloudOnline()` or disconnect transport — leaving `IsCloudOnline() == true` during a local vs-computer game so HUD actions route to `SubmitCloudAction`.
- **Fix:**
  - Observe `Transport->OnTransportStateChanged` for invite-initiated joins (or transition through `UDominoMainMenuWidget`'s FvB connecting state): when `State` becomes `ConnectionFailed` or `AuthenticationExpired` while still on the main menu (`!GetRemoteMatchView().bValid`), call `Transport->DisconnectTransport()` and display `Transport->GetTransportStatusText()` visibly.
  - Guard `StartVsComputerFromMainMenu()` (and other mode launches) to disconnect or block while `IsCloudOnline()` is active on the menu.

---

#### 3. [P1] Old clients break for *all* invites whenever they have any pending `friends_vs_bots` invite
- **Location:**
  - [20261129120000_fvb_friend_invites.sql](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261129120000_fvb_friend_invites.sql#L58-L88)
  - [DominonlineSocialTypes.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialTypes.cpp#L69-L100)
  - [DominonlineSocialFriends.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L228-L229)
- **Failure scenario:**
  1. Player A (updated client) invites Player B (older shipped client) to a friends-vs-bots match.
  2. `list_my_invites()` unconditionally includes the `kind = 'friends_vs_bots'` entry (which has `match_id` and **no `room_code`**) in the returned `invites` array alongside any normal `room` invites.
  3. Old clients' `DominonlineSocialProtocol::ParseInvites()` did not know `kind == "friends_vs_bots"` and unconditionally required a 6-character `room_code` on every row, returning `false` for the entire array on the first row without one.
  4. `FetchInvites()` (`DominonlineSocialFriends.cpp:228-229`) discards the entire response when `ParseInvites()` returns `false`. For the full 10-minute invite lifetime, the old client is completely unable to receive *any* invites — even regular player-hosted friend-room invites from other friends.
  5. Note that the updated `ParseInvites()` (`DominonlineSocialTypes.cpp:92`) still returns `false` for the whole array on any unknown `kind`, recreating the same cliff for future invite types.
- **Fix:**
  - Add an opt-in parameter with a backwards-compatible default to `list_my_invites` (e.g., `public.list_my_invites(include_match_invites boolean default false)` — old clients send `{}` and receive only `kind = 'room'` rows; new clients send `{"include_match_invites": true}`).
  - In [DominonlineSocialTypes.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialTypes.cpp#L90-L95), `continue` past unrecognized `kind` values instead of failing the whole list.

---

#### 4. [P1] Queued match invite is not scoped to a room-creation attempt (can invite the wrong friend/room) and is silently dropped during a silent token refresh
- **Location:**
  - [DominonlineSocialFriends.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L159-L165) and [DominonlineSocialFriends.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L245-L254)
  - [DominoMainMenuWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1447-L1453), [DominoMainMenuWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1556-L1570), and [DominoMainMenuWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1977-L1987)
  - [DominonlineAccountSubsystem.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineAccountSubsystem.cpp#L791-L801)
- **Failure scenarios:**
  1. **Sent to the wrong room:** Player A taps **Oyna** next to **Friend 1** (`HandlePlayFriendsVsBots`), which starts creating a room and sets `QueuedMatchInviteFriend = Friend1` for 60 s. Player A then taps **Back** (`DominoMainMenuWidget.cpp:1447-1453`) — or creation fails (`:1556-1570`) — which calls `DisconnectTransport()` **without clearing `QueuedMatchInviteFriend`**. Within 60 s, Player A taps **"Otaq aç"** (`HandleCreateFriendsVsBots`) to open a separate/code-only room. As soon as that new room enters `waiting`, `TickFriends()` (`DominonlineSocialFriends.cpp:249-253`) sees `CanInviteToMatch() == true` and silently invites **Friend 1** to the wrong room.
  2. **Silent drop on token refresh:** `TickFriends()` clears `QueuedMatchInviteFriend` *before* calling `SendMatchInvite()` and checks only `!Account->IsBusy()`. During a silent token refresh (`Session.NeedsRefresh()` is true while `Account->IsBusy()` is `false`), `Account->SendSocialRequest()` (`DominonlineAccountSubsystem.cpp:795-796`) fails synchronously with `{false, 0, ""}` without issuing an HTTP request. The queued invite is permanently lost, and because `SendMatchInvite`'s completion only writes to `SocialMessage` (not rendered in the lobby HUD — **UNSURE** whether `PrototypeHUDWidget` reads `Social->GetMessage()`, not checked), the host has no indication the invite failed.
- **Fix:**
  - Add `CancelQueuedMatchInvite()` on `UDominonlineSocialSubsystem` and call it on Back, FvB connection failure, and transport disconnect — or bind the queued invite to `Transport`'s `ConnectionGeneration` so it cannot fire on a later room.
  - In `TickFriends()`, do not clear `QueuedMatchInviteFriend` until `SendSocial()` actually starts a request (non-null `SocialRequest`), or check that the session does not need refresh before dispatching.

---

#### 5. [P1] `AcceptInvite()` consumes `accepted_at` before verifying transport/menu readiness, and all invite-banner errors (including "already in a room") are invisible
- **Location:**
  - [DominonlineSocialFriends.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L185-L219)
  - [DominonlineSocialWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialWidget.cpp#L387-L406)
  - [DominoOnlineTransport.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L120)
- **Failure scenarios:**
  1. **Already in a room / invisible banner errors:** `CanShowInvites()` returns `true` inside any seat-selection lobby (`bSeatSelectionLobby && WaitingForPlayers`), so `UDominonlineSocialInviteWidget` shows the `friends_vs_bots` banner with an enabled **Join** button. Tapping Join hits line 198 (`Notify("Dəvəti qəbul etmək üçün əvvəlcə bu otaqdan çıx.")`), but `UDominonlineSocialInviteWidget` (`DominonlineSocialWidget.cpp:387-399`) **never displays `Social->GetMessage()`** (only `UDominonlineSocialWidget`, the Friends sheet, does). Nothing visibly happens on tap, the un-joinable banner stays on screen (hiding any joinable `room` invite behind it because `Refresh()` only shows the first non-expired invite), and the same silent-failure UX happens for *every* `AcceptInvite()` error triggered from the banner on the Main Menu.
  2. **Invite consumed & lost on local precondition mismatch/race:** `AcceptInvite()` only checks `PC->IsShowingMainMenu()` before calling `RoomInviteAccept` — not `Transport->GetTransportMode() == EDominoTransportMode::Udp` or `GetWorld()->GetNetMode() == NM_Standalone`. If the player is on the Main Menu with `Transport` already busy/failed, or navigates away during the `RoomInviteAccept` HTTP round-trip, Supabase sets `accepted_at = checked_at` (permanently removing the invite from `list_my_invites()`), and then `Account->BeginFriendsVsBots(MatchId, false)` returns `false`. The failure message is invisible on the banner, and the next 10 s poll removes the invite so the player cannot retry.
  3. **QuickPlay race:** While QuickPlay is searching on the Main Menu (`IsShowingMainMenu() == true`, `Mode == Udp`), accepting a `friends_vs_bots` invite starts `BeginFriendsVsBots` without cancelling QuickPlay, leaving matchmaking active in the background.
  4. **Bypass of the pre-check if `Invites` updated:** If `Pending` is null at line 196 (e.g., `FetchInvites()` raced with the tap), line 198 is skipped and the invite is redeemed on the server before line 209 fails `!Controller->IsShowingMainMenu()`.
- **Fix:**
  - Either omit `friends_vs_bots` invites from `InviteBanner` while not on the Main Menu (showing any joinable `room` invite instead), or render `Social->GetMessage()` / a transient status line inside `UDominonlineSocialInviteWidget` for all banner failures.
  - Require `Pending != nullptr` before calling `RoomInviteAccept`, and for `Pending->bFriendsVsBots` also check `Transport->GetTransportMode() == EDominoTransportMode::Udp && GetWorld()->GetNetMode() == NM_Standalone` (and cancel any active QuickPlay search) *before* redeeming the invite on Supabase.

---

#### 6. [P2] `send_match_invite` is non-idempotent for the same `(caller, friend_id, match_id)`, invalidating in-flight accepts and allowing push-quota exhaustion
- **Location:**
  - [20261129120000_fvb_friend_invites.sql](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261129120000_fvb_friend_invites.sql#L38-L51)
- **Failure scenario:**
  1. Player A invites Friend B to match `M` -> inserts row `id1`, triggers push `invite:<id1>`.
  2. Player A re-invites Friend B to the *same* match `M` (double-tap, retry, or spam). Lines 45-46 **delete `id1`** and insert a new row `id2`, consuming another `social_invite_sends` slot and firing a second push with a new dedupe key `invite:<id2>`.
  3. If Friend B taps Join on the banner holding `id1` before the next 10 s poll, `accept_room_invite(id1)` fails with `social_invite_denied` ("This invitation has expired or the room has closed") even though the room is still open and A just re-invited them.
  4. Because `send_match_invite` cannot verify Cloudflare match existence, an abusive accepted friend can also send up to 5 fake invites in seconds (even with the same bogus 32-hex string) to exhaust Friend B's entire `5/hour` `friend_invite` push quota (`20261122140000_push_notifications.sql:200-202`), silencing real invite pushes from all of B's other friends for an hour.
- **Fix:**
  - Before deleting/inserting in `send_match_invite`, check for an existing row where `from_user = caller and to_user = friend_id and match_id = clean_match and accepted_at is null and expires_at > checked_at`; if found, return its `id` and `expires_at` idempotently without deleting it, burning `social_invite_sends`, or triggering another push.

---

#### 7. [P2] `supabase/tests/fvb_invites.sql` fails during Baku quiet hours (23:00–09:00) and omits key regression coverage
- **Location:**
  - [fvb_invites.sql](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/tests/fvb_invites.sql#L54-L56)
  - [20261122140000_push_notifications.sql](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261122140000_push_notifications.sql#L197-L215)
- **Failure scenario:**
  1. `push_on_room_invite()` calls `enqueue_push()` with default `p_now = clock_timestamp()`.
  2. Between 23:00 and 09:00 Asia/Baku time (19:00–05:00 UTC), `enqueue_push()` sets `blocked := 'quiet_hours'`, writes a `suppressed` row to `push_notices`, and returns without inserting into `dominonline_private.push_outbox`.
  3. `fvb_invites.sql:54-56` selects `data->>'target'` from `push_outbox` and expects `'match:' || repeat('b', 32)`, which evaluates to `NULL` and fails the test suite every night.
  4. The suite also does not test `list_my_invites()` returning both a `room` and a `friends_vs_bots` invite together (the `UNION ALL` + `ORDER BY 2 desc, 1` path), `accept_room_invite()` for a `room` invite, or the shared 30/hour `social_invite_limit`.
- **Fix:**
  - Assert on `push_outbox` when outside Baku quiet hours and on `push_notices` (`status = 'suppressed', reason = 'quiet_hours'`) during quiet hours (or additionally call `enqueue_push` directly with a fixed daytime `p_now`), and add tests for mixed `room` + `friends_vs_bots` listing, regular `room` invite acceptance, and the 30/hour rate limit.

---

#### 8. [P2] `match_id` is exposed before acceptance in `list_my_invites()` and after invite expiry via direct `SELECT` on `public.room_invites`
- **Location:**
  - [20261105120000_social_friends.sql](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L49) and [20261105120000_social_friends.sql](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L52-L53)
  - [20261129120000_fvb_friend_invites.sql](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261129120000_fvb_friend_invites.sql#L76-L85)
  - [DominonlineSocialTypes.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialTypes.cpp#L84-L89)
- **Failure scenario:**
  1. Unlike player-hosted rooms (where `room_invites` only stores `room_code`, not the password/encryption key), `match_id` is the entire join capability for a Cloudflare `friends_vs_bots` room.
  2. `list_my_invites()` includes `'match_id', i.match_id` before the recipient redeems the invite (even though `AcceptInvite()` never uses `Invite.MatchId` and takes `match_id` from `accept_room_invite()`).
  3. Direct `SELECT` on `public.room_invites` is granted to `authenticated` with RLS `auth.uid() = from_user or auth.uid() = to_user` (no `expires_at` filter), so a recipient can read `match_id` directly via PostgREST even after the 10-minute invite expires (until the sender sends another invite) and join the Worker room directly while the Worker room is still alive, bypassing `accept_room_invite`'s expiry check. (Also note: once a recipient has `match_id`, they can forward it to a third party via `send_match_invite` since the Worker only checks mode/capacity/expiry — consistent with bearer match IDs.)
- **Fix:**
  - Omit `match_id` from `list_my_invites()` (and drop the `match_id` requirement from `ParseInvites()`), so `match_id` is only handed out on valid redemption in `accept_room_invite()`.
  - Restrict `public.room_invites` direct `SELECT` (revoke `SELECT` on `match_id` from `authenticated`, or tighten the RLS policy with `expires_at > clock_timestamp()` — **UNSURE** whether any external client or Realtime listener queries `public.room_invites` directly; no C++ endpoint in `DominonlineAccountServices.cpp` does).

---

### Verified OK
- **PL/pgSQL parameter vs. column scoping (`send_match_invite`):** `i.match_id` is table-qualified in the `DELETE` (`:46`), `match_id` in the `INSERT` column list (`:48`) cannot conflict in PostgreSQL, and `VALUES` uses `clean_match`.
- **`UNION ALL` / `ORDER BY` (`list_my_invites`):** Disjoint `i.match_id is null` / `is not null` branches, matching column types `(uuid, timestamptz, jsonb)`, valid combined `order by 2 desc, 1 limit 50`.
- **Constraints vs. existing rows:** Existing rows have `match_id IS NULL`, `room_id IS NOT NULL`, `room_code IS NOT NULL`, satisfying both `room_invites_match_id_format` and `room_invites_one_target`.
- **Deadlocks:** `send_match_invite`, `accept_room_invite`, and `remove_friend` all lock both `public.profiles` rows in `order by p.id for update` before touching `room_invites` or calling `enqueue_push` (which re-locks the already-locked `friend_id` profile).
- **Strangers & anonymous guests:** `social_caller()` blocks `anon` and anonymous users (both DB flag and JWT claim); `send_match_invite`, `list_my_invites`, and `accept_room_invite` enforce accepted friendship; `remove_friend` deletes `room_invites`.
- **Worker enforcement (`MatchEngine.ts`, `MatchDurableObject.ts`, `worker.ts`):** `BeginOnlineRoom` sends `X-Domino-Expected-Mode: friends_vs_bots` on join (and `worker.ts` only forwards it on `/matches/<id>/*`, not create); `MatchDurableObject.ts:1027-1028` rejects non-`friends_vs_bots` rooms with `404`; `MatchEngine.ts:339-354` enforces expiry, `waiting`/`lobby_ready` phase, and 2-human capacity.
