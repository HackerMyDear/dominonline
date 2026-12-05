### Core Online Gameplay Audit Findings

---

#### 1. [P0] Inbound event validator rejects `mode` and `bot_seats` patches, crashing Friends vs Bots and partial QuickPlay starts
- **Location**:
  - [DominoTransportProtocol.cpp:720-731](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L720-L731) (vs [lines 291-296](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L291-L296))
  - [DominoTransportSubsystem.cpp:628](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L628), [793-797](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L793-L797)
  - [MatchEngine.ts:394-398](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L394-L398), [634-636](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L634-L636)
  - [MatchDurableObject.ts:91-104](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L91-L104), [644-651](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L644-L651), [953-961](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L953-L961)
- **Code involved**:
  - In `DominoTransportProtocol::ValidateInboundMessage` (`DominoTransportProtocol.cpp:720-730`), `PatchKeys[]` omits `TEXT("mode")` and `TEXT("bot_seats")` even though `ValidatePatch` (line 296) was updated to allow them:
    ```cpp
    static const TCHAR* PatchKeys[] = {
        TEXT("version"), TEXT("status"), ..., TEXT("vote"), TEXT("voteDeadline"), TEXT("placement")};
    for (const auto& Pair : Patch->Values)
    {
        bool bAllowed = false;
        for (const TCHAR* Key : PatchKeys) if (Pair.Key == Key) { bAllowed = true; break; }
        if (!bAllowed) { OutError = TEXT("unknown_patch_field"); return false; }
    }
    ```
  - The client always sends `X-Domino-Room-Modes: 1` on `/ws` (`DominoTransportSubsystem.cpp:628`), so `MatchDurableObject::broadcast` preserves `bot_seats` in `event.patch` (`MatchDurableObject.ts:646`).
- **Concrete failure scenario**:
  1. Two players enter a Friends vs Bots lobby (`botSeats` is initially `undefined`). Host presses Start (`start_match`).
  2. Server sets `n.botSeats = [1, 3]` (`MatchEngine.ts:395`), `difference()` includes `patch.bot_seats: [1, 3]`, and server broadcasts the `event` frame.
  3. **Wrong result**: Both Unreal clients fail `ValidateInboundMessage` with `unknown_patch_field`, call `FailClosedOnlineProtocolViolation()`, clear `MatchViewModel`, disable auto-recovery, and disconnect with `online_security_check_failed` ("Online room security verification failed"). The exact same disconnect hits all connected QuickPlay players whenever `startQuickPlay` replaces a no-show human with a bot (`MatchDurableObject.ts:955`).
- **Suggested fix**: Add `TEXT("mode"), TEXT("bot_seats")` to `PatchKeys[]` in `DominoTransportProtocol.cpp:720-724` (or remove the duplicated `PatchKeys[]` allowlist check since `ValidatePatch` already enforces `HasOnlyKeys` + `ValidateRoomMode` on the next line).

---

#### 2. [P0] Locked ("balıq") hand gives the next round's opening turn to the losing team
- **Location**:
  - [MatchEngine.ts:251-252](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L251-L252)
  - [DominoRules.ts:28](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/DominoRules.ts#L28)
- **Code involved**:
  ```ts
  // DominoRules.ts:28
  export const team = (seat: number): 0 | 1 => (seat % 2) as 0 | 1;

  // MatchEngine.ts:251-252
  if (kind === "normal" || kind === "tie") m.previousWinner = actor;
  else m.previousWinner = team(actor) === winner ? actor : (actor + 2) % 4;
  ```
- **Concrete failure scenario**:
  1. Seat 0 (Team 0) plays the tile that locks the board (`kind === "locked"`).
  2. Team 0 has 30 remaining points, Team 1 has 12 -> `winner = 1` (Team 1 wins the locked hand).
  3. `team(actor) === winner` (`0 === 1`) is false, so `m.previousWinner` is set to `(0 + 2) % 4 = 2`.
  4. **Wrong result**: Seat 2 is `actor`'s partner on **Team 0 (the losing team)** (`(actor + 2) % 4 % 2 === actor % 2`). On the next hand, `beginRound` (`MatchEngine.ts:177-181`) gives the opening turn to the losing team instead of a winning-team player.
- **Suggested fix**: Change `(actor + 2) % 4` to `(actor + 1) % 4` (the next player in turn order, who is on the opposing/winning team `1 - team(actor)`).

---

#### 3. [P0] WebSocket ticket validation permanently locks out devices with > 5 seconds of clock skew
- **Location**:
  - [DominoTransportSubsystem.cpp:77-80](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L77-L80), [607-619](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L607-L619)
  - [MatchDurableObject.ts:1257](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1257)
  - [DominoOnlineTransport.cpp:417-425](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L417-L425)
- **Code involved**:
  ```cpp
  // DominoTransportSubsystem.cpp:77-80
  int64 UnixMillis() { return FDateTime::UtcNow().ToUnixTimestamp() * 1000; }

  // DominoTransportSubsystem.cpp:611-619
  !TicketJson->TryGetNumberField(TEXT("expiresAt"), ExpiresAt) ||
  ExpiresAt <= static_cast<double>(UnixMillis()) || ExpiresAt > static_cast<double>(UnixMillis() + 65000)
  // -> LastNetworkErrorCode = TEXT("ticket_response_invalid"); ConnectionFailed (terminal)
  ```
  Server sets `expires = ticketNow + 60000` (`MatchDurableObject.ts:1257`) using Cloudflare server time.
- **Concrete failure scenario**:
  1. An Android user's device clock is 6 seconds slow (or even 4.1 seconds slow combined with `UnixMillis()` truncating milliseconds), or 60+ seconds fast.
  2. Client requests `POST /ticket` and receives a valid 60-second server ticket.
  3. **Wrong result**: `ExpiresAt > UnixMillis() + 65000` (or `<= UnixMillis()`) triggers, setting non-retryable terminal error `ticket_response_invalid` ("Online room security verification failed"). The user cannot connect to any online match, QuickPlay, Friends vs Bots, or tournament.
- **Suggested fix**: Have `/ticket` include `serverTime` (or `ttlMs`) and validate `expiresAt - serverTime` (e.g. `1..65000 ms`) instead of comparing server wall-clock `expiresAt` against local `FDateTime::UtcNow()`.

---

#### 4. [P1] Mid-match JWT expiration strands players permanently in `AuthenticationExpired` even after token refresh
- **Location**:
  - [MatchDurableObject.ts:1150](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1150), [1658-1664](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1658-L1664)
  - [DominoTransportSubsystem.cpp:206-215](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L206-L215), [572-579](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L572-L579), [765-771](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L765-L771), [821](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L821)
  - [DominoOnlineTransport.cpp:467-472](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L467-L472), [533](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L533)
- **Code involved**:
  - Server binds the initial JWT's `exp` onto the WebSocket (`expiresAt: Math.min(auth.auth_expires, expiresAt, m.expiresAt)`) and closes the socket with `4001 session_expired` in `alarm()` when it expires (`MatchDurableObject.ts:1660-1663`).
  - Client `HandleWebSocketClosed` sets `State = EDominoTransportState::AuthenticationExpired` and returns without scheduling recovery (`DominoTransportSubsystem.cpp:767-770`).
  - `TickOnlineRecovery` ignores `AuthenticationExpired` (`DominoOnlineTransport.cpp:533`), `CanRetryOnlineConnection` returns `false` (`469-471`), and `HandleAccountState` does not reconnect when `Account` emits `Ready` for the same `ConnectionOwner` (`DominoTransportSubsystem.cpp:206-215`).
- **Concrete failure scenario**:
  1. Player logs in, plays for ~45 minutes, then starts a 20-minute match.
  2. Mid-match, the original JWT expires (even if `UDominonlineAccountSubsystem` has already silently refreshed `Session.AccessToken`).
  3. Server closes the WebSocket with `4001`.
  4. **Wrong result**: Client enters `AuthenticationExpired` ("Session expired; sign in again"), never reconnects with the refreshed token, disables `CanRetryOnlineConnection()`, and strands the player out of their active match while auto-moves play out their hand.
- **Suggested fix**: On `4001` / `auth_expired`, if `Account` already has a newer valid access token (or once `HandleAccountState(Ready)` fires for `ConnectionOwner`), transition from `AuthenticationExpired` to `MatchRecoveryPending` and reconnect via `BeginCloudflareConnection` (with a retry cap if the refreshed token also fails 401).

---

#### 5. [P1] Uncaught `PilotError` / `auth_expired` inside `/ws` `blockConcurrencyWhile` resets the Durable Object, and stale `PilotGuard` connection leases lock players out of new matches
- **Location**:
  - [MatchDurableObject.ts:1073-1132](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1073-L1132) (cf. comment at [lines 666-667](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L666-L667))
  - [PilotGuard.ts:301-305](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/pilot/PilotGuard.ts#L301-L305)
- **Code involved**:
  ```ts
  // MatchDurableObject.ts:1111-1117 (inside ctx.blockConcurrencyWhile)
  } catch (e) {
    if (tournament && e instanceof PilotError)
      return response({ v: 1, type: "error", error: e.code, serverTime: this.now() }, e.status);
    throw e;
  }
  ...
  authorize(this.env, user);
  if (Math.min(auth.auth_expires, expiresAt) <= Date.now())
    throw Error("auth_expired");

  // PilotGuard.ts:304-305
  if (existing && existing.match_id !== data.matchId)
    throw new PilotError("connection_limit", 429, 5);
  ```
- **Concrete failure scenario**:
  1. Player A's Android app is killed or loses cellular signal mid-Match 1 (no clean TCP FIN reaches Match 1's DO; Match 1 stays active with the other 3 players).
  2. Player A reopens the app and joins QuickPlay Match 2 (or Friend Match 2). `POST /quickplay/join` and `POST /ticket` succeed.
  3. Client opens `/ws` to Match 2. `PilotGuard` sees the stale `connections` row for Match 1 and throws `PilotError("connection_limit", 429, 5)`.
  4. **Wrong result**: Because `!tournament`, `MatchDurableObject.ts:1116` rethrows `PilotError` out of `blockConcurrencyWhile()`, resetting Match 2's Durable Object instance (dropping in-memory state such as `socialRosterEnabled` and `verifiedGiftReceipts` for all other players in Match 2). Furthermore, Player A cannot connect to Match 2 until Match 1 ends or their old JWT expires (up to 1 hour).
- **Suggested fix**:
  1. In `MatchDurableObject.ts`, return JSON `error(...)` responses instead of throwing `PilotError`, `pilot_forbidden`, or `auth_expired` inside `blockConcurrencyWhile` for all match types (not just `tournament`).
  2. In `PilotGuard.ts` (`connect`), consider allowing a user's new authenticated connection to supersede their own prior lease across matches (the old match's socket will then fail `lease_check` with `session_superseded` and close cleanly), or expose a server-side disconnect on match switch.

---

#### 6. [P1] `resumeIfParked` runs before `/lobby-preview` and `/join`, causing a single parked match to break `GET /matches` (503) for all players
- **Location**:
  - [MatchDurableObject.ts:679-681](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L679-L681), [1029-1032](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1029-L1032), [1187-1198](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1187-L1198)
  - [worker.ts:122-129](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/worker.ts#L122-L129)
- **Code involved**:
  ```ts
  // MatchDurableObject.ts:1032 (runs BEFORE /lobby-preview at line 1187 and /join at line 1200)
  await this.resumeIfParked(user, expiresAt);

  // MatchDurableObject.ts:679-681
  const pausedMatch = this.read();
  if (pausedMatch) {
    this.ensureMember(pausedMatch, user); // throws 403 not_member for non-members!

  // worker.ts:123-126
  const preview = await env.MATCHES.getByName(id).fetch("https://internal/lobby-preview", ...);
  if (!preview.ok) throw new PilotError("pilot_unavailable", 503);
  ```
- **Concrete failure scenario**:
  1. A normal room is created by Player A (`status: "waiting"`). `PILOT_ENABLED` is briefly toggled off (parking the room's DO with `PAUSED_ALARM`) and then turned back on.
  2. Any other player B opens the Room Browser (`GET /matches`).
  3. `worker.ts` queries `/lobby-preview` on Player A's DO with `x-user: PlayerB`. `resumeIfParked` throws `403 not_member`.
  4. **Wrong result**: `worker.ts:126` aborts the entire `GET /matches` call with HTTP 503 (`pilot_unavailable`), breaking the Room Browser for every non-member until Player A reconnects or the match expires. (The same 503 outage happens if `FRIENDS_VS_BOTS` is toggled off while any `friends_vs_bots` match is still active in `PilotGuard`, because line 1029 returns 404 before `/lobby-preview`.)
- **Suggested fix**: Handle `/lobby-preview` before `resumeIfParked` (returning `{ joinable: false, players: 0, resume: false }` if parked or mode-disabled), and in `worker.ts:126` skip individual non-OK room previews instead of failing the entire room list with 503.

---

#### 7. [P1] Friends vs Bots `/result` races `forwardFinalizations` and loses `unpaid_users` on duplicate retries, falsely showing rewards as paid
- **Location**:
  - [MatchDurableObject.ts:888-892](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L888-L892), [1220-1238](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1220-L1238), [1751-1759](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1751-L1759)
  - [ResultForwarder.ts:78-83](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/results/ResultForwarder.ts#L78-L83)
  - [20261123120000_online_result_m2.sql:58-61](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261123120000_online_result_m2.sql#L58-L61)
  - [DominoOnlineTransport.cpp:355-380](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L355-L380)
- **Code involved**:
  ```ts
  // MatchDurableObject.ts:888-891 (and 1752-1759 in alarm)
  this.broadcast(before, after, envelope.moveId); // sends status="completed" FIRST
  this.updateSocialRoster();
  if (before.version !== after.version) await this.finish(after); // forwards to Supabase AFTER
  ```
  ```sql
  -- 20261123120000_online_result_m2.sql:59-61
  if exists (select 1 from dominonline_private.online_match_results r where r.match_id = match_uuid) then
      return jsonb_build_object('duplicate', true); -- omits unpaid_users!
  end if;
  ```
- **Concrete failure scenario**:
  1. Two friends finish their 16th Friends vs Bots match of the day (exceeding the 15-match daily cap) or play with an anonymous guest.
  2. Server broadcasts `status: "completed"` before `finish(after)` finishes calling Supabase `record_online_match_result`.
  3. Client immediately calls `RequestFriendsVsBotsRewardStatus()` (`GET /matches/:id/result`).
  4. **Wrong result**: `finalization_unpaid` is not yet written, so `/result` returns `200 OK` with `unpaid` omitted, and `DominoOnlineTransport.cpp:373-377` defaults `bUnpaid = false` (telling the player they were rewarded). Even on a delayed retry, if the initial forward timed out after Supabase committed, the duplicate RPC response omits `unpaid_users`, so `finalization_unpaid` is never populated.
- **Suggested fix**: In `GET /result` for `mode === "friends_vs_bots"`, either await any in-flight/pending finalization before returning (or return a distinct pending status so the client polls), and update `record_online_match_result`'s duplicate branch to return stored `unpaid_users` (reconstructed from `fvb_match_players` / match results) so retries still populate `finalization_unpaid`.

---

#### 8. [P1] Client never sends WebSocket `"ping"` keepalives, causing active lobbies to be abandoned after 3 minutes
- **Location**:
  - [MatchDurableObject.ts:300-311](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L300-L311), [1478-1486](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1478-L1486), [1683-1700](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1683-L1700), [1753-1758](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1753-L1758)
  - [policy.ts:13](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/pilot/policy.ts#L13)
  - [DominoTransportSubsystem.h:141-225](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.h#L141-L225), [DominoTransportSubsystem.cpp:141-146](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L141-L146)
- **Code involved**:
  - `INACTIVITY_TTL = 3 * 60000` (3 minutes). `MatchDurableObject` handles `"ping"` by calling `this.touchActivity(currentMatch, this.now())` and replying `"pong"`.
  - `UDominoTransportSubsystem` has no ping timer or method that sends `"ping"` over `WebSocket` (`RecoveryTickerHandle` only calls `TickOnlineRecovery` and `TickTableProps`).
- **Concrete failure scenario**:
  1. Host creates a private room or Friends vs Bots room, shares the room code externally, and waits 3 minutes on the lobby screen for friends to join/ready up.
  2. No WebSocket `"ping"` or gameplay action is sent during those 180 seconds.
  3. **Wrong result**: `alarm()` triggers `terminatedByInactivity`, marks the match `"abandoned"`, and closes the host's WebSocket with `4004 inactivity_timeout`. The client clears the room and displays "Online room is unavailable or has expired".
- **Suggested fix**: Send a `"ping"` frame periodically (e.g. every 45–60s) from `UDominoTransportSubsystem` while connected in lobby/active states (and note in `MatchDurableObject.ts:1445` that `"ping"` should use `lease_check` rather than consuming `admit_gameplay` budget).

---

#### 9. [P2] First-response redeal breaks `bNewDeal` detection on the opening player's client, triggering spurious recovery and action replay
- **Location**:
  - [DominoMatchViewModel.cpp:366-398](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMatchViewModel.cpp#L366-L398)
  - [MatchEngine.ts:305-318](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L305-L318)
- **Code involved**:
  ```cpp
  // DominoMatchViewModel.cpp:390-397
  const bool bNewDeal = IncomingStatus == TEXT("playing") &&
      NextPublic->TryGetArrayField(TEXT("board"), IncomingBoard) && IncomingBoard && IncomingBoard->IsEmpty() &&
      (IncomingRound > View.Round || !View.Board.IsEmpty() || View.Status == TEXT("round_completed"));
  ...
  if (View.LocalSeat != INDEX_NONE && (*IncomingHandCounts)[View.LocalSeat]->AsNumber() != UpdatedHand.Num() && !bNewDeal)
      return EDominoMatchViewApplyResult::NeedsSnapshot;
  ```
- **Concrete failure scenario**:
  1. Round 2 begins (`View.Status == "playing"`, `View.Round == 2`, `View.Board` is **empty**, `View.bOpening == true`, `firstOfSet == false`, `initial13.active == false`).
  2. Seat 0 plays an opening tile that neither opponent can match. Server executes a first-response redeal (`m.round--`; `beginRound(...)`), leaving `round = 2`, `board = []`, `handCounts = [7,7,7,7]`, and broadcasts `event` followed by `private_snapshot`.
  3. **Wrong result**: Seat 0's `ApplyEvent` optimistically removes the played tile from `UpdatedHand` (`Num() == 6`). Because `IncomingRound == View.Round` and `View.Board` was already empty, `bNewDeal` is `false`. Line 396 returns `NeedsSnapshot`, flashing `MatchRecoveryPending` ("Restoring match…"), sending a redundant `get_snapshot`, keeping `PendingAction` in `Recovering`, and causing `TickOnlineRecovery()` to replay the already-applied `play_tile` after `private_snapshot` arrives.
- **Suggested fix**: Include `View.bOpening` (when `IncomingBoard->IsEmpty()` and `IncomingStatus == TEXT("playing")`, since an opening move that leaves the board empty can only be a first-response redeal) in `bNewDeal`, and avoid removing `PlayedId` from `UpdatedHand` when `bNewDeal` is true.

---

#### 10. [P2] `HandleAcknowledgement` never clears `PendingAction`/`PendingMoveId`, causing old actions to replay on future disconnects
- **Location**:
  - [DominoMatchViewModel.cpp:434-468](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMatchViewModel.cpp#L434-L468), [580-588](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMatchViewModel.cpp#L580-L588), [613-622](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMatchViewModel.cpp#L613-L622)
- **Code involved**:
  ```cpp
  // DominoMatchViewModel.cpp:580-588
  void FDominoMatchViewModel::HandleAcknowledgement(const TSharedPtr<FJsonObject>& Message)
  {
      if (!Message.IsValid() || ActionLifecycle == EDominoRemoteActionLifecycle::Rejected) return;
      FString MoveId; int64 Version = INDEX_NONE;
      if (!Message->TryGetStringField(TEXT("moveId"), MoveId) || MoveId != PendingMoveId || !ReadInt64(Message, TEXT("stateVersion"), Version)) return;
      AcknowledgedVersion = Version;
      SetActionLifecycle(EDominoRemoteActionLifecycle::Accepted); // PendingAction/PendingMoveId NOT cleared!
  }
  // DominoMatchViewModel.cpp:620-621
  if (ActionLifecycle == EDominoRemoteActionLifecycle::PendingServer || ActionLifecycle == EDominoRemoteActionLifecycle::Accepted)
      SetActionLifecycle(EDominoRemoteActionLifecycle::Recovering);
  ```
- **Concrete failure scenario**:
  1. Player submits a move at v10, disconnects before receiving `event`/`ack`, and reconnects at v11 (move already applied on server).
  2. `TickOnlineRecovery()` replays the move; server recognizes the duplicate `moveId` and replies with `ack (duplicate: true, stateVersion: 11)` and no `event`.
  3. `HandleAcknowledgement` sets `ActionLifecycle = Accepted` while leaving `PendingAction`, `PendingMoveId`, and `PendingExpectedVersion = 10` populated.
  4. **Wrong result**: If another brief disconnect occurs before the player submits a new action (e.g. at v25), `BeginRecovery()` transitions `Accepted -> Recovering` and replays the v10 move again. Similarly, if an `ack` is ever processed before its `event`, `ApplyEvent` skips clearing `PendingAction` because line 434 only checks `PendingServer || Recovering`.
- **Suggested fix**: Clear `PendingAction`, `SelectedAction`, `PendingMoveId`, and `PendingExpectedVersion` inside `HandleAcknowledgement` once `Version <= View.StateVersion` (and in `ApplySnapshotInternal` / `ApplyEvent` whenever `ActionLifecycle == Accepted` and `View.StateVersion >= AcknowledgedVersion`).

---

#### 11. [P2] Online presentation state maps `"abandoned"` to Lobby UI (while DO leaves sockets open on TTL expiry) and leaves timer/bot/set flags unset
- **Location**:
  - [DominoPresentationState.cpp:93-95](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPresentationState.cpp#L93-L95), [126-133](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPresentationState.cpp#L126-L133) (vs `FromUdp` at [lines 29, 34, 60](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPresentationState.cpp#L29-L60))
  - [MatchDurableObject.ts:1751-1758](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1751-L1758)
  - [MatchEngine.ts:466-478](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L466-L478)
- **Code involved**:
  ```cpp
  // DominoPresentationState.cpp:93-95
  GameplayPhase = bMatchComplete ? EDominoGameplayPhase::MatchComplete
      : bExtensionVoteActive ? EDominoGameplayPhase::ExtensionVote
      : V.Status == TEXT("round_completed") ? EDominoGameplayPhase::ResolvingHand
      : bHandActive ? (V.bOpening ? EDominoGameplayPhase::WaitingForOpeningMove : EDominoGameplayPhase::TurnInProgress)
      : EDominoGameplayPhase::WaitingForPlayers;
  ```
- **Concrete failure scenario**:
  1. An active match reaches `MATCH_TTL` (2 hours). `onDeadline` sets `status = "abandoned"`. Because `terminatedByInactivity` is `false`, `MatchDurableObject.ts:1753` does **not** close connected WebSockets; it broadcasts `status: "abandoned"` and leaves sockets open.
  2. **Wrong result**: `FromWorker` maps `V.Status == "abandoned"` to `EDominoGameplayPhase::WaitingForPlayers`, dumping players into a non-functional lobby screen where any action fails with `invalid_phase`.
  3. Additionally, in `FromWorker`:
     - `CurrentTimerDurationSeconds` is never assigned (stays `0`, breaking timer progress bars);
     - `bCurrentPlayerBotControlled` is never assigned (stays `false`, even when `V.BotSeats.Contains(V.Turn)` in QuickPlay / Friends vs Bots);
     - `bSetComplete` is never assigned (stays `false` even when `V.Status == "round_completed"` and a team reached 101);
     - Line 129 iterates `V.PrivateHand` without checking `V.bPrivateHandSynchronized`, briefly computing wrong `CurrentTimerMode` (`Pass`) between a new-round `event` and `private_snapshot`.
- **Suggested fix**: In `MatchDurableObject.ts:1753`, close WebSockets with `4004` whenever `after.status === "abandoned"` (not only `terminatedByInactivity`). In `DominoPresentationState::FromWorker`, set `bCurrentPlayerBotControlled = V.BotSeats.Contains(V.Turn)`, derive `CurrentTimerDurationSeconds` (`5`/`15`/`30` or `15` for vote), derive `bSetComplete`, and guard line 129 with `V.bPrivateHandSynchronized`.

---

#### 12. [P2] `wouldLock` treats emptying your last tile as a board lock when `carry > 0`, rejecting a legal winning play
- **Location**:
  - [DominoRules.ts:112-139](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/DominoRules.ts#L112-L139)
  - [MatchEngine.ts:203-210](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L203-L210), [297-301](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L297-L301)
- **Code involved**:
  ```ts
  // DominoRules.ts:112-123
  export function wouldLock(board: BoardTile[], hands: TileId[][], seat: number, id: TileId, side: Side): boolean {
    const next = place(board, id, side, board.length),
      copy = hands.map((h) => [...h]);
    copy[seat].splice(copy[seat].indexOf(id), 1);
    return !copy.some((h) => hasMove(next, h));
  }
  ```
- **Concrete failure scenario**:
  1. Previous round ended in a locked tie (`m.carry > 0`).
  2. Next round, Seat 0 holds 1 remaining tile `[2|5]`, and board ends are `[2, 5]`. Playing `[2|5]` on `"left"` yields ends `[5, 5]` (no other player has a `5`), while playing on `"right"` yields ends `[2, 2]` (Seat 1 has `[2|1]`).
  3. Seat 0 plays `[2|5]` on `"left"` to empty their hand and win normally (`kind = "normal"`).
  4. **Wrong result**: `wouldLock` sees `copy[0] = []` and no moves for seats 1–3, returns `true`. Because `"right"` has `wouldLock === false`, `allowedByTieGate` returns `false` and the server rejects Seat 0's winning move with `tie_lock_forbidden`.
- **Suggested fix**: In `wouldLock`, return `false` immediately if `copy[seat].length === 0` (emptying your hand ends the round as a normal win, never a lock).

---

#### 13. [P2] Uncaught `PilotGuard` `finish` failure after match completion closes the winner's socket and leaks active match slots
- **Location**:
  - [MatchDurableObject.ts:397-414](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L397-L414), [888-892](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L888-L892), [1564-1574](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1564-L1574), [1751-1760](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1751-L1760)
- **Code involved**:
  - After committing `after.status = "completed"` and broadcasting the final `event`, both `mutate()` (line 891) and `alarm()` (line 1759) `await this.finish(after)` without `try/catch`, which calls `await guard(this.env, { op: "finish", ... })`.
- **Concrete failure scenario**:
  1. Final winning move commits and broadcasts. `PilotGuard` has a transient 503 (`pilot_unavailable`).
  2. **Wrong result**: In `mutate()`, `webSocketMessage` catches `PilotError`, sends `pilot_unavailable`, and closes the winning player's socket with `1013` instead of sending `ack`. In `alarm()`, the alarm retries, sees `before.status === "completed"` (`after === null`), and never calls `finish()` again—keeping an `active = 1` match slot occupied in `PilotGuard` until expiry.
- **Suggested fix**: Wrap `guard({ op: "finish", ... })` inside `finish()` in a `try/catch` (logging failure and relying on alarm/TTL reconciliation) so a transient `PilotGuard` error never aborts `mutate()` or `alarm()` after gameplay state has already committed.

---

#### 14. [P2] One expired player in `QuickPlayQueue::completeAssignment` expires all healthy players in the matched group
- **Location**:
  - [QuickPlayQueue.ts:199-205](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/quickplay/QuickPlayQueue.ts#L199-L205), [241-251](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/quickplay/QuickPlayQueue.ts#L241-L251)
- **Code involved**:
  ```ts
  if (
    assignment.expiresAt <= now ||
    selected.some((t) => t.expiresAt <= now || presenceUntil(t) <= now || !permitted(this.env, t.userId))
  ) {
    await cancelReservation();
    result = "expired";
  }
  ...
  for (const ticket of selected) {
    ticket.result = join ? { ... } : { status: result! };
  ```
- **Concrete failure scenario**:
  1. 4 searching players are selected into `state.pending`. A transient bootstrap retry delays `completeAssignment` by a couple seconds, during which Player 4's `presenceUntil` or JWT expires.
  2. **Wrong result**: All 4 tickets—including the 3 healthy searching players—receive `{ status: "expired" }` and are kicked out of matchmaking instead of only dropping Player 4 and re-queuing Players 1–3.
- **Suggested fix**: Only mark the expired/unpermitted ticket(s) as `expired` (when `assignment.expiresAt > now`) and leave still-valid tickets with `result = undefined` so the next `match()` pass immediately re-matches them.

---

#### 15. [P2] `TrustedResult::canonical` is incompatible with `friends_vs_bots` and omits `mode`/`bot_seats` from HMAC signatures
- **Location**:
  - [TrustedResult.ts:15-44](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/results/TrustedResult.ts#L15-L44)
  - [MatchEngine.ts:672-690](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L672-L690)
- **Code involved**:
  - `finalResult(m)` filters out bot seats for `mode === "friends_vs_bots"` (`players.length === 2`), whereas `TrustedResult::canonical` requires `p.players.length === 4` and `new Set(p.players.map(x => x.seat)).size === 4` (lines 15, 25), and drops `mode` and `bot_seats` from the signed canonical JSON (lines 32–44).
- **Concrete failure scenario**:
  1. Calling `attestAuthorityMatch` / `attestAuthorityFinalization` on a completed `friends_vs_bots` match throws `invalid_authoritative_result`. Calling it on a QuickPlay match with bots produces a signature that does not bind `bot_seats`. *(Note: `TrustedResult.ts` is not currently invoked by `ResultForwarder.ts`, so this is latent until wired in.)*
- **Suggested fix**: Align `canonical()` with `record_online_match_result` (`20261123120000_online_result_m2.sql:69-108`) by validating `mode` and `bot_seats`, allowing `4 - bot_seats.length` to `4` players, and including `mode` and `bot_seats` in the signed canonical object.

---

### Xülasə (Azərbaycan dilində)

Audit nəticəsində **Google Play closed testing** mərhələsində buraxılışı birbaşa bloklayan **3 kritik (P0)** və bir neçə ciddi (**P1/P2**) xəta aşkarlandı: (1) Unreal müştərisinin `DominoTransportProtocol::ValidateInboundMessage` funksiyası `event` patch-lərində `mode` və `bot_seats` sahələrini rədd etdiyi üçün hər **Friends vs Bots** oyununun startı və oyunçusu gecikən **QuickPlay** startları bütün müştəriləri dərhal `online_security_check_failed` ilə ayırır; (2) `MatchEngine.ts` "balıq" (kilidlənmiş) əli uduzan komandanın ortağına (`(actor + 2) % 4`) növbəti əlin ilk gedişini verir; (3) müştəri WebSocket biletinin müddətini cihazın yerli saatı ilə cəmi 5 saniyəlik fərq həddi ilə yoxladığı üçün saatı 5 saniyədən çox geri qalan Android cihazları onlayn oyuna ümumiyyətlə qoşula bilmir. Bundan əlavə, oyun ortasında JWT müddəti bitdikdə (`4001`) yenilənmiş tokenlə avtomatik bərpanın olmaması, `/ws` içində `blockConcurrencyWhile`-dan `PilotError` atılmasının Durable Object-i sıfırlaması, park edilmiş otağın bütün istifadəçilər üçün otaq siyahısını (`GET /matches`) 503 xətası ilə sıradan çıxarması, `Friends vs Bots` `/result` sorğusunun `forwardFinalizations` ilə yarışaraq ödənilməmiş oyunları ödənilmiş kimi göstərməsi və müştərinin `"ping"` göndərməməsi səbəbindən lobbidə 3 dəqiqə gözləyən otaqların bağlanması relizdən əvvəl mütləq düzəldilməlidir.
