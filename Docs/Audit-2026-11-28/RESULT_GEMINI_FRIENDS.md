Here are the verified bugs found in the online **Dostlar** (friends) mode, ordered from most severe to least severe.

---

### 1. [P0] Starting a `friends_vs_bots` match fails closed and disconnects both players (`online_security_check_failed`)

* **Files:**
  * [DominoTransportProtocol.cpp:720-731](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L720-L731) (vs. [DominoTransportProtocol.cpp:291-296](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L291-L296) and [414](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L414))
  * [DominoTransportSubsystem.cpp:628](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L628), [793-796](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L793-L796)
  * [MatchEngine.ts:394-398](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L394-L398)
  * [MatchDurableObject.ts:91-97](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L91-L97), [646](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L646)
* **Exact code:**
  * Client opts into room-mode fields via `Headers.Add(TEXT("X-Domino-Room-Modes"), TEXT("1"));` ([DominoTransportSubsystem.cpp:628](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L628)), which the Worker forwards ([worker.ts:171](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/worker.ts#L171)).
  * When `start_match` runs in `friends_vs_bots`, the server populates `n.botSeats = [1, 3]` ([MatchEngine.ts:394-398](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L394-L398)). `difference(before, after)` emits `patch.bot_seats = [1, 3]` ([MatchDurableObject.ts:91-97](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L91-L97)) and `broadcast()` sends it unmodified to sockets with `a.roomModes === true` ([MatchDurableObject.ts:646](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L646)).
  * `ValidateInboundMessage` runs a **duplicate** `PatchKeys[]` allowlist check *before* calling `ValidatePatch`:
    ```cpp
    static const TCHAR* PatchKeys[] = {
        TEXT("version"), TEXT("status"), TEXT("ownerSeat"), TEXT("players"), TEXT("board"), TEXT("ends"), TEXT("handCounts"),
        TEXT("turn"), TEXT("deadline"), TEXT("requiredDouble"), TEXT("opening"), TEXT("setScores"), TEXT("matchWins"),
        TEXT("target"), TEXT("round"), TEXT("lastRound"), TEXT("continued"), TEXT("winner"), TEXT("completedAt"),
        TEXT("vote"), TEXT("voteDeadline"), TEXT("placement")};
    for (const auto& Pair : Patch->Values)
    {
        bool bAllowed = false;
        for (const TCHAR* Key : PatchKeys) if (Pair.Key == Key) { bAllowed = true; break; }
        if (!bAllowed) { OutError = TEXT("unknown_patch_field"); return false; }
    }
    if (!ValidatePatch(Patch, StateVersion)) { OutError = TEXT("invalid_event_patch"); return false; }
    ```
    `TEXT("mode")` and `TEXT("bot_seats")` were added to `ValidatePatch` ([line 296](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L296)) and `ValidatePublicState` ([line 414](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L414)), but omitted from `PatchKeys[]` ([lines 720-724](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L720-L724)).
* **Failure scenario:**
  1. Host creates a `friends_vs_bots` room; friend joins with the room code.
  2. Host taps **Başla (botlarla)** (`start_match`).
  3. Server assigns `botSeats = [1, 3]` and broadcasts an `event` frame containing `patch.bot_seats: [1, 3]`.
  4. Both clients reject the frame as `unknown_patch_field` and call `FailClosedOnlineProtocolViolation()` ([DominoTransportSubsystem.cpp:795](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L795)), immediately closing the WebSocket, clearing `MatchViewModel`, disabling auto-recovery, and displaying `"Online room security verification failed"`. (The same bug also hits Quick Play whenever an absent human is backfilled with a bot in `startQuickPlay` at [MatchDurableObject.ts:955](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L955).)
* **Suggested fix:** Add `TEXT("mode"), TEXT("bot_seats")` to `PatchKeys[]` at [DominoTransportProtocol.cpp:720-724](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp#L720-L724), or delete the redundant `PatchKeys[]` loop since `ValidatePatch()` already enforces `HasOnlyKeys(...)`.

---

### 2. [P1] Accepting a friend's room invite while in a Cloudflare online lobby fails due to leave-confirmation race and stale transport mode

* **Files:**
  * [DominonlineFriendRoomSubsystem.cpp:155](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L155), [323-333](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L323-L333), [354-366](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L354-L366), [400-411](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L400-L411)
  * [DominoTransportSubsystem.cpp:275-281](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L275-L281), [384-389](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L384-L389), [714-722](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L714-L722), [893-898](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L893-L898)
  * [DominoPlayerController.cpp:378-382](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPlayerController.cpp#L378-L382)
  * [MatchDurableObject.ts:639-641](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L639-L641), [889](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L889), [1520](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1520)
* **Exact code:**
  * In [MatchDurableObject.ts:889](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L889), `mutate()` runs `this.broadcast(...)` *before* `webSocketMessage` sends the `ack` at [line 1520](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1520). `broadcast()` immediately executes `ws.close(4003, "not_member")` ([line 640](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L640)).
  * On the client, `HandleWebSocketClosed` ([DominoTransportSubsystem.cpp:718-721](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L718-L721)) calls `CompleteOnlineLobbyLeave()` ([lines 384-389](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L384-L389)), which sets `Mode = Udp` and `bOnlineLobbyLeaveConfirmed = true` **without** broadcasting `OnProtocolMessageReceived`.
  * `ADominoPlayerController::Tick` runs every frame ([DominoPlayerController.cpp:378-382](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPlayerController.cpp#L378-L382)):
    ```cpp
    if(Transport->ConsumeOnlineLobbyLeaveConfirmed())
    {
        ReturnToMainMenu();
        return;
    }
    ```
  * Meanwhile, `UDominonlineFriendRoomSubsystem::Pulse()` runs on a **1.0-second** timer ([DominonlineFriendRoomSubsystem.cpp:155](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L155)), and `HandleSocialLeaveFrame` ([lines 354-366](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L354-L366)) is only wired to `OnProtocolMessageReceived`.
  * Even if an `ack` frame arrives first ([DominoTransportSubsystem.cpp:893-898](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L893-L898)), `HandleActionLifecycleChanged(Accepted)` sets `bOnlineLobbyLeaveConfirmed = true` **while `Mode` is still `CloudflareWebSocket`** ([lines 275-281](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L275-L281)). Then `HandleSocialLeaveFrame` consumes the flag and calls `JoinWithSocialGrant(Grant)` ([DominonlineFriendRoomSubsystem.cpp:364](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L364)), which re-enters the `Mode == EDominoTransportMode::CloudflareWebSocket` branch ([line 324](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L324)) and calls `RequestOnlineLobbyLeave` a second time, failing and dropping the invite grant.
* **Failure scenario:**
  1. Player B is sitting in a Cloudflare online lobby (`WaitingForPlayers`) and receives an invite banner to Player A's player-hosted friend room.
  2. Player B clicks **Join** (`AcceptInvite` -> `JoinWithSocialGrant` -> `RequestOnlineLobbyLeave`).
  3. **Normal server order (close `4003` before `ack`):** `CompleteOnlineLobbyLeave()` does not fire `OnProtocolMessageReceived`, so `HandleSocialLeaveFrame` never runs. On the next frame, `ADominoPlayerController::Tick` consumes `bOnlineLobbyLeaveConfirmed` and calls `ReturnToMainMenu()` (`UGameplayStatics::OpenLevel`), tearing down the world and racing with `Pulse()`'s 1 s tick — if `Pulse()` runs during level transition when `PC` or `State` is null/not ready, `JoinWithSocialGrant` returns `false` and discards the grant with `"Could not join the invited room. Request a new invitation."`
  4. **If `ack` arrives before close:** `HandleSocialLeaveFrame` calls `JoinWithSocialGrant` while `Transport->GetTransportMode()` is still `CloudflareWebSocket`, triggering a second `RequestOnlineLobbyLeave` which fails and immediately aborts with `"Could not join the invited room. Request a new invitation."`
* **Suggested fix:** Broadcast a dedicated `OnOnlineLobbyLeaveConfirmed` delegate from `CompleteOnlineLobbyLeave()` (and `HandleActionLifecycleChanged` after calling `DisconnectTransport()`), let `UDominonlineFriendRoomSubsystem` handle it synchronously *before* `ADominoPlayerController::Tick`, and ensure `Transport->DisconnectTransport()` is called before re-entering `JoinWithSocialGrant(Grant)`.

---

### 3. [P1] Friend is trapped in a dead lobby with a disabled Leave button when the `friends_vs_bots` host leaves (or on any terminal WebSocket close 4002/4003/4004)

* **Files:**
  * [MatchEngine.ts:436-444](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L436-L444)
  * [MatchDurableObject.ts:639-641](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L639-L641)
  * [DominoTransportSubsystem.cpp:728-764](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L728-L764)
  * [DominoSeatLobbyWidget.cpp:162-167](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L162-L167), [185](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L185), [240-247](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L240-L247)
* **Exact code:**
  * When the `friends_vs_bots` host leaves, [MatchEngine.ts:437-440](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts#L437-L440) clears `n.players = []`, so [MatchDurableObject.ts:639-641](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L639-L641) closes the friend's WebSocket with `4003 "not_member"`.
  * On the friend's client, [DominoTransportSubsystem.cpp:754-764](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L754-L764):
    ```cpp
    if (StatusCode == 4003 || StatusCode == 4004)
    {
        LastNetworkErrorCode = StatusCode == 4004 ? TEXT("online_room_unavailable")
            : Reason == TEXT("player_banned") ? TEXT("player_banned")
            : Reason == TEXT("not_member") ? TEXT("not_member") : TEXT("online_access_unavailable");
        MatchViewModel.Clear();
        bOnlineFlow=false;
        bOnlineSessionAutoRecover=false;
        SetState(EDominoTransportState::ConnectionFailed);
        return;
    }
    ```
    Notice `Mode` remains `EDominoTransportMode::CloudflareWebSocket` and `bOnlineLobbyLeaveConfirmed` is not set.
  * In [DominoSeatLobbyWidget.cpp:166](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L166) and [243](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L243):
    ```cpp
    LobbyLeaveButton->SetIsEnabled(DominoGameState->bCloudflare&&DominoGameState->bInputSynchronized);
    ...
    const TCHAR* Reason = bFriendsVsBots ? TEXT("") : !DominoGameState->bInputSynchronized ? TEXT("Connecting to the room…")
        : Local == INDEX_NONE ? TEXT("Choose a seat first.") : TEXT("");
    ```
* **Failure scenario:**
  1. Host and Friend are in a `friends_vs_bots` lobby.
  2. Host taps **LEAVE ONLINE ROOM**.
  3. Friend receives `4003 "not_member"`. `MatchViewModel` is cleared (`bValid = false`, `bFriendsVsBots = false`, `bInputSynchronized = false`), `bOnlineFlow = false`, `State = ConnectionFailed`, but `Mode` is still `CloudflareWebSocket` and the player stays in the lobby map.
  4. The lobby UI morphs into a broken 4-player lobby showing `0/4 seated · 0/4 ready` and `"Connecting to the room…"` forever, with all seat buttons disabled and **LEAVE ONLINE ROOM** permanently disabled (`bInputSynchronized == false`). The same trap happens on `4002` (`session_superseded`), `4003` (`player_banned`), and `4004` (`not_found` / room expired).
* **Suggested fix:** When `Transport->GetTransportState() == EDominoTransportState::ConnectionFailed` (and `!CanRetryOnlineConnection()`), either automatically return to the main menu with the failure banner, or keep `LobbyLeaveButton` enabled to call `ReturnToMainMenu()` locally and display `Transport->GetTransportStatusText()` instead of `"Connecting to the room…"`.

---

### 4. [P1] In-game friend-invite UI ("Dostlarım" -> Invite) is unreachable while hosting a friend room, and `CanInvite()` stays true after room close / start / full

* **Files:**
  * [DominoMainMenuWidget.cpp:1139-1144](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1139-L1144)
  * [DominonlineSocialWidget.cpp:231-236](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialWidget.cpp#L231-L236)
  * [DominonlineSocialFriends.cpp:134-146](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L134-L146)
  * [DominonlineFriendRoomSubsystem.h:59](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.h#L59), [DominonlineFriendRoomSubsystem.cpp:241](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L241), [460-465](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L460-L465)
  * [DominoSeatLobbyWidget.cpp:125-126](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L125-L126)
* **Exact code:**
  * `Social->ShowFriends()` is only invoked from `UDominoMainMenuWidget::HandleMyFriendsClicked()` ([DominoMainMenuWidget.cpp:1143](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1143)). Neither `DominoSeatLobbyWidget.cpp` nor `DominoCafeHUD.cpp` opens `ShowFriends()` (`LobbyInviteButton` at [DominoSeatLobbyWidget.cpp:125-126](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L125-L126) only copies text to clipboard).
  * `CanInvite()` ([DominonlineSocialFriends.cpp:134-138](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L134-L138)):
    ```cpp
    bool UDominonlineSocialSubsystem::CanInvite() const
    {
        const auto* Rooms = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>() : nullptr;
        return IsAvailable() && !bSocialBusy && Rooms && Rooms->IsHosting();
    }
    ```
    where `IsHosting()` is `bHosting && !CurrentRoom.Id.IsEmpty()` ([DominonlineFriendRoomSubsystem.h:59](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.h#L59)). When the directory closes the room, [DominonlineFriendRoomSubsystem.cpp:462](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L462) sets `bDirectoryClosed = true; CurrentRoom.Code.Empty();` without clearing `CurrentRoom.Id` or `bHosting`.
* **Failure scenario:**
  1. In the Main Menu, the player opens **Dostlar -> Dostlarım**. Because they are not hosting a room yet (`IsHosting() == false`), every friend's **Invite** button is disabled (`"Host a friend room to invite friends"`).
  2. The player hosts a friend room (`CreateRoom` -> `StartPreparedPlayerHostedRoom` -> `OpenLevel("listen...")`). The Main Menu is destroyed and replaced by the lobby HUD, which has no button to open **Dostlarım**. As a result, a player can never send a `send_room_invite` invitation through the UI.
  3. Furthermore, once a button is added, if the directory closes (`bDirectoryClosed`), the match starts (`bLastAdvertisedPlaying`), or the room hits 4 players, `CanInvite()` still returns `true` and `InviteFriend()` sends an empty `room_code` (or invites to a full/in-progress room).
* **Suggested fix:** Add a button in the player-hosted seat lobby HUD to open `UDominonlineSocialSubsystem::ShowFriends()`, and tighten `CanInvite()` to also check `!bDirectoryClosed && !CurrentRoom.Code.IsEmpty() && !bLastAdvertisedPlaying && LastAdvertisedPlayers < 4`.

---

### 5. [P1] Online room browser (`GET /matches`) hard-caps results to 2 rooms in arbitrary UUID order with no invite-code join UI

* **Files:**
  * [worker.ts:117-130](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/worker.ts#L117-L130)
  * [PilotGuard.ts:177-179](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/pilot/PilotGuard.ts#L177-L179)
  * [DominoOnlineTransport.cpp:25](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L25)
  * [DominoMainMenuWidget.cpp:542-561](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L542-L561), [1739-1756](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1739-L1756)
* **Exact code:**
  * [worker.ts:117-129](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/worker.ts#L117-L129):
    ```ts
    const configuredLimit = Number(env.ROOM_LIST_LIMIT);
    // Released clients reject a room list longer than two rows
    // (Source/Dominonline/DominoOnlineTransport.cpp:24).
    const roomLimit = Number.isSafeInteger(configuredLimit) && configuredLimit > 0
      ? configuredLimit : 2;
    ```
    Meanwhile, [DominoOnlineTransport.cpp:25](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L25) already allows `Rows->Num() <= 20`.
  * [PilotGuard.ts:177-179](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/pilot/PilotGuard.ts#L177-L179):
    ```ts
    "SELECT id FROM matches WHERE active=1 AND expires>? ORDER BY id LIMIT ?"
    ```
  * In [DominoMainMenuWidget.cpp:542-561](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L542-L561), `OnlineControls` only creates `OnlineCreateButton`, `OnlineJoinButton` (`REFRESH ROOMS`), and `OnlineRoomList` — `OnlineMatchInput` (used by `HandleOnlineJoin` at [line 1739](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1739)) is never constructed or added to `OnlineControls`.
* **Failure scenario:**
  1. Three or more players create public online rooms (with `ROOM_LIST_LIMIT` unset in Worker env).
  2. A friend opens **ONLAYN OYUN -> REFRESH ROOMS**.
  3. Because `GET /matches` breaks after 2 rooms ordered by random hex UUID (`ORDER BY id`), any room whose UUID sorts 3rd or later is invisible. There is no invite-code input in **ONLAYN OYUN**, so friends cannot join each other's room — and a disconnected player whose active match sorts 3rd+ cannot even see their own `resume` room to rejoin.
* **Suggested fix:** Raise the default `roomLimit` in [worker.ts:120-121](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/worker.ts#L120-L121) (up to 20, matching the client parser), sort caller `resume: true` matches first (and newest rooms next instead of random `id`), and/or expose `OnlineMatchInput` in `OnlineControls` so friends can join by match code directly.

---

### 6. [P1] Social RPC error-code mismatches break user-facing error messages for friend search, self-add, and invites

* **Files:**
  * [DominonlineSocialFriends.cpp:18-29](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L18-L29)
  * [20261105120000_social_friends.sql:85](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L85), [88](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L88), [94](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L94), [189](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L189), [196](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L196), [200-203](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L200-L203), [244](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L244), [251-265](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261105120000_social_friends.sql#L251-L265)
* **Exact code:**
  * Client ([DominonlineSocialFriends.cpp:22-28](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineSocialFriends.cpp#L22-L28)):
    ```cpp
    if (Code == TEXT("social_name_ambiguous")) return TEXT("Several players have that name. Ask your friend to use a unique display name.");
    if (Code == TEXT("social_not_found")) return TEXT("Player not found. Check the exact display name.");
    if (Code == TEXT("social_self_request")) return TEXT("You cannot add yourself.");
    if (Code == TEXT("social_friend_limit") || Code == TEXT("social_pending_limit")) return TEXT("Friend or pending request limit reached.");
    if (Code == TEXT("social_invite_limit")) return TEXT("Invite limit reached. Try again later.");
    if (Code == TEXT("social_invite_unavailable")) return TEXT("This invitation has expired or the room has closed.");
    return TEXT("Could not complete the social request. Refresh and try again.");
    ```
  * SQL returns completely different error codes:
    * `social_user_not_found` (lines 85, 94) instead of `social_not_found`
    * `social_self_denied` (lines 88, 189) instead of `social_self_request`
    * `social_invite_denied`, `social_invite_expired`, `friend_room_unavailable`, `friend_room_playing`, `friend_room_full`, `social_room_owner_required`, `social_friend_required` (lines 196, 200-203, 244, 251-265) — SQL **never** returns `social_invite_unavailable`.
* **Failure scenario:**
  1. Player searches a misspelled display name, tries to add themselves, or accepts an expired/closed/full/started room invite.
  2. None of the mismatched `if` branches match, so the UI always falls through to `"Could not complete the social request. Refresh and try again."` instead of telling the player why it failed.
* **Suggested fix:** Update `DominonlineSocialFriendsPrivate::Error()` to match `social_user_not_found`, `social_self_denied`, `social_invite_denied`, `social_invite_expired`, `friend_room_unavailable`, `friend_room_playing`, `friend_room_full`, `social_room_owner_required`, and `social_friend_required`.

---

### 7. [P2] Anonymous guest session refresh in `friends_vs_bots` never triggers WebSocket reconnection after `4001 auth_expired`

* **Files:**
  * [DominoTransportSubsystem.cpp:765-771](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L765-L771)
  * [DominoOnlineTransport.cpp:493-504](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L493-L504), [533](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L533)
  * [DominonlineAccountSubsystem.cpp:215-239](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineAccountSubsystem.cpp#L215-L239)
* **Exact code:**
  * On WS close `4001`, [DominoTransportSubsystem.cpp:767-771](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp#L767-L771) sets `State = EDominoTransportState::AuthenticationExpired`.
  * In `TickOnlineRecovery()` ([DominoOnlineTransport.cpp:493-504, 533](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp#L493-L504)):
    ```cpp
    if (bFriendsVsBotsRoom && Account && Account->IsOfflineGuest())
    {
        if (!Account->HasGuestFriendSession())
        {
            if (!Account->bGuestFriendRequestPending && Now >= OnlineRetryNotBefore)
            {
                OnlineRetryNotBefore = Now + 5.;
                Account->EnsureGuestFriendSession([](bool) {});
            }
            return;
        }
    }
    ...
    if(State!=EDominoTransportState::MatchRecoveryPending||TicketRequest)return;
    ```
* **Failure scenario:**
  1. An anonymous guest is in a long-running `friends_vs_bots` lobby or match when their Supabase JWT expires.
  2. The server closes the socket with `4001 auth_expired`; the client sets `State = AuthenticationExpired`.
  3. `TickOnlineRecovery()` refreshes `GuestFriendSession` with an empty callback `[](bool) {}`, but `State` stays `AuthenticationExpired`, so line 533 returns early on every subsequent tick and the client never reconnects to the match.
* **Suggested fix:** When `bFriendsVsBotsRoom && Account->IsOfflineGuest() && State == EDominoTransportState::AuthenticationExpired && Account->HasGuestFriendSession() && HasCurrentCloudOwner()`, transition `State` to `MatchRecoveryPending` (with `ScheduleAutoRecovery(Now)`) so `TickOnlineRecovery()` requests a fresh ticket and reconnects.

---

### 8. [P2] `friends_vs_bots` daily-limit `unpaid` flag is lost on outbox retry (`duplicate: true`)

* **Files:**
  * [20261123120000_online_result_m2.sql:59-61](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261123120000_online_result_m2.sql#L59-L61)
  * [ResultForwarder.ts:78-83](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/results/ResultForwarder.ts#L78-L83)
  * [MatchDurableObject.ts:1220-1226](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts#L1220-L1226)
* **Exact code:**
  * [20261123120000_online_result_m2.sql:59-61](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261123120000_online_result_m2.sql#L59-L61):
    ```sql
    if exists (select 1 from dominonline_private.online_match_results r where r.match_id = match_uuid) then
        return jsonb_build_object('duplicate', true);
    end if;
    ```
  * [ResultForwarder.ts:78-83](file:///D:/Games/Unreal%20Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/results/ResultForwarder.ts#L78-L83):
    ```ts
    if (!response.ok || !body || !(body.recorded || body.duplicate)) break;
    if (Array.isArray(body.unpaid_users)) {
      sql.exec("CREATE TABLE IF NOT EXISTS finalization_unpaid(id TEXT PRIMARY KEY, users TEXT NOT NULL)");
      sql.exec("INSERT OR IGNORE INTO finalization_unpaid(id,users) VALUES(?,?)",
        row.id, JSON.stringify(body.unpaid_users.filter((user) => typeof user === "string")));
    }
    ```
* **Failure scenario:**
  1. A player finishes their 16th `friends_vs_bots` match of the day (over the 15/day reward limit).
  2. The first `record_online_match_result` call commits in Postgres (marking the player unpaid), but the HTTP response times out or drops before reaching the Worker.
  3. On retry, Postgres returns `{ "duplicate": true }` **without** `unpaid_users`. `ResultForwarder` marks the finalization forwarded without writing `finalization_unpaid`.
  4. `GET /result` omits `unpaid`, so `RequestFriendsVsBotsRewardStatus` receives `false` and the player sees a generic reward-unavailable failure instead of `"Bugünkü mükafat limiti doldu"`.
* **Suggested fix:** Persist `unpaid_users` on `dominonline_private.online_match_results` (or reconstruct it from `completed_play_record` / `match_rewards` on duplicate) and include `unpaid_users` in the `{ duplicate: true }` response.

---

### 9. [P2] `friends_vs_bots` lobby header stays `"Four-player room"` and never displays the room invite code

* **Files:**
  * [DominoSeatLobbyWidget.cpp:39-41](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L39-L41), [201-224](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L201-L224)
* **Exact code:**
  * `SeatLobbyHeading` is hardcoded once in `BuildSeatSelectionLobby`:
    ```cpp
    Heading->SetText(DominoText::Text(TEXT("Four-player room")));
    ```
    and is never updated in `UpdateSeatSelectionLobby()`.
  * In `if (bFriendsVsBots)` ([lines 201-224](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L201-L224)), `RoomInvitation` is overwritten with `"Dostunu dəvət et və qoşulmasını gözlə."` / `"İki dost eyni komandada oynayır."` and never renders `View->MatchId` (the invite code).
* **Failure scenario:**
  1. Host creates a `friends_vs_bots` room.
  2. The lobby modal displays `"Four-player room"` at the top (conflicting with the `1/2` player chip) and never shows the room invite code on screen — the host cannot read it aloud or type it on another device without copying to clipboard first.
* **Suggested fix:** Store `SeatLobbyHeading` as a member and update it to `"Dostla botlara qarşı"` when `bFriendsVsBots` is true; also display the match invite code (`View->MatchId`) in `SeatLobbyInvite` for the host.

---

### 10. [P2] `FetchRooms` locks the Back button while an anonymous guest opens a guest session

* **Files:**
  * [DominonlineFriendRoomSubsystem.cpp:187-202](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L187-L202), [247-253](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L247-L253), [298-300](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L298-L300)
  * [DominoMainMenuWidget.cpp:711](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L711)
* **Exact code:**
  * `FetchRooms` ([DominonlineFriendRoomSubsystem.cpp:250-252](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L250-L252)):
    ```cpp
    if (WaitForGuestSession([this, Search]() { FetchRooms(Search); })) return;
    auto Payload = MakeShared<FJsonObject>(); Payload->SetStringField(TEXT("p_search"), Search.TrimStartAndEnd().Left(40));
    bListingRooms = true; bBusy = true; SetMessage(TEXT("Otaqlar yüklənir…"));
    ```
  * `WaitForGuestSession` sets `bBusy = true` ([line 190](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L190)) while `bListingRooms` is still `false`.
  * `RefreshFriendRoomControls` ([DominoMainMenuWidget.cpp:711](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L711)) disables `PanelBackButton` unless `!bBusy || FriendRoomSubsystem->CanCancelRoomListRequest()` (`bBusy && bListingRooms`).
* **Failure scenario:**
  1. An offline guest opens **Yerli şəbəkə -> Otağa qoşul** for the first time, triggering `FetchRooms()`.
  2. While `EnsureGuestFriendSession` is in flight (e.g., on a slow/offline network), `bBusy == true` and `bListingRooms == false`, so `PanelBackButton` is disabled and the guest cannot back out until the HTTP request times out.
* **Suggested fix:** Set `bListingRooms = true` before calling `WaitForGuestSession(...)` in `FetchRooms()` (and clear it in the failure branch of `WaitForGuestSession` and in `CancelRoomListRequest()`).

---

### 11. [P2] Banned players calling friend-room RPCs get a misleading `"Account session expired"` error

* **Files:**
  * [20261123110000_ban_and_guest_access.sql:93-99](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261123110000_ban_and_guest_access.sql#L93-L99), [119-121](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261123110000_ban_and_guest_access.sql#L119-L121), [181-183](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261123110000_ban_and_guest_access.sql#L181-L183), [217-219](file:///D:/Games/Unreal%20Projects/Dominonline/supabase/migrations/20261123110000_ban_and_guest_access.sql#L217-L219)
  * [DominonlineFriendRoomSubsystem.cpp:127](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L127)
* **Exact code:**
  * `dominonline_private.friend_room_caller()` returns `null` for **both** unauthenticated and banned users (`where u.id = auth.uid() and not dominonline_private.is_user_banned(u.id)`). Every friend-room RPC converts `caller is null` into `friend_room_auth_required`, which [DominonlineFriendRoomSubsystem.cpp:127](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominonlineFriendRoomSubsystem.cpp#L127) maps to `"Hesab sessiyası bitib. Yenidən daxil olun."`
* **Failure scenario:**
  1. A banned player attempts to create, list, or join a friend room.
  2. Instead of a ban/restriction notice, the game tells them their session expired and asks them to sign in again, causing a confusing sign-in loop.
* **Suggested fix:** Check `dominonline_private.is_user_banned(auth.uid())` explicitly and return `player_banned`, then map `player_banned` in `DominonlineFriendRoomProtocol::ErrorMessage()` to the account-restricted message.

---

**Xülasə:** Onlayn "Dostlar" rejimində ən kritik (P0) xəta "Dostla botlara qarşı" (`friends_vs_bots`) matçına başlayanda baş verir: klientin protokol yoxlayıcısındakı təkrarlanan `PatchKeys[]` siyahısında `"mode"` və `"bot_seats"` sahələri unudulduğundan server `bot_seats` patch-ini göndərən kimi hər iki oyunçu `online_security_check_failed` xətası ilə dərhal oyundan atılır. Bundan əlavə, onlayn lobbidə olarkən dost dəvətini qəbul etmə mexanizmində yarış vəziyyəti (race condition) və transport rejiminin yenilənməməsi dəvətə qoşulmanı pozur; `friends_vs_bots` hostu çıxanda və ya terminal WebSocket bağlanması baş verəndə qalan dost çıxış düyməsi deaktiv olan ölü lobbidə ilişib qalır; dost otağına hostluq edərkən "Dostlarım" dəvət göndərmə pəncərəsinə keçid UI-da mövcud deyil; onlayn otaq siyahısı susmaya görə təsadüfi UUID sırası ilə yalnız 2 otaqla məhdudlaşır və kodla qoşulma xanası yoxdur; həmçinin sosial RPC xəta kodları klientlə uyğunlaşmır, qonaq sessiyasının yenilənməsi `4001` sonrası yenidən qoşulmanı bərpa etmir və gündəlik mükafat limiti təkrar göndərişdə (`duplicate: true`) itir.
