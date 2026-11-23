# Wave 6 Codex results

The Worker type check (`npm run check`) and serial test suite passed. The suite ran 246 tests with zero failures and zero skips. The new Unreal automation is ready for the separate Unreal compile and test run.

On this Windows runner, the sandbox blocked Node's `os.userInfo()` call while loading `tsx`. The serial run used a temporary preload outside the repository that supplied a fallback only for that failure. The commands ran from `Backend/CloudflareMultiplayerPoC`. The serial command used `node --import tsx --test --test-concurrency=1` with all `test/*.test.ts` files explicitly enumerated for Windows.

## C-K1 — Online match rewards

- **Done** — Completed Worker matches use the authoritative match ID for reward lookup. The client converts the Worker ID to UUID form and retries a missing event after 2, 5, 10, and 20 seconds. It opens the reward presentation and claims the normal award when the event is enabled and no rewarded alternative is available. Quick Play uses authoritative bot seats to show the no-reward message.
- **Files** — `DominoMatchEndWidget.cpp`, `DominonlineRewardSubsystem.{h,cpp}`, `DominonlineAccountTest.cpp`.
- **Tests** — `Dominonline.Reward.Wave6.AuthorityAndRetry` covers UUID conversion, missing-event retries, and repeat rendering. Unreal execution is pending.
- **User steps** — Complete a standard Worker match and Quick Play matches with one and with multiple humans. Verify the messages, claim receipt, and refreshed balances. The tournament client uses the same lookup, but the current tournament finalizer only records bracket results. To award tournament match coins and XP, the SQL owner needs to register an idempotent tournament reward event keyed by the Worker session UUID in the trusted tournament result path.

## C-K3 — Quick Play presence and no-shows

- **Done** — Status polling renews a 15-second presence lease. The match has a 20-second connection deadline. It fills missing seats with bots when a human is connected, and frees the active slot when the room is empty. Cancellation reports `already_matched` with the room ID when assignment won the race. The client cancels from either Back control, obtains current credentials per request, attempts refresh after a 401, bounds search to 90 seconds, and handles a rejected transport handoff.
- **Files** — `src/quickplay/QuickPlayQueue.ts`, `src/match/MatchDurableObject.ts`, `src/match/MatchEngine.ts`, `test/quickplay.test.ts`, `DominoQuickPlaySubsystem.{h,cpp}`, `DominoMainMenuWidget.cpp`, `DominoQuickPlayTest.cpp`.
- **Tests** — The serial suite passed the lease expiry, cancellation race, partial no-show, empty-room capacity, and legacy room tests. Existing timed matching tests now send a live status poll before advancing to bot fill. `Dominonline.QuickPlay.Wave6.Admission` covers timeout, failed refresh, and failed handoff. Unreal execution is pending.
- **User steps** — Enable `QUICKPLAY` in staging, check touch and Android Back, then leave assigned seats unconnected and verify bot fill or immediate capacity release.

## C-K4 — Worker ban enforcement

- **Done** — Worker admission checks M1 with a cache per user of up to 60 seconds. Banned users receive `403 player_banned`. RPC failures log and fail open. Active sockets recheck on the Durable Object alarm, close with code `4003` and reason `player_banned`, and release their connection lease.
- **Files** — `src/auth/PlayerAccess.ts`, `src/worker.ts`, `src/match/MatchDurableObject.ts`, `test/player-access.test.ts`, `test/quickplay.test.ts`, `DominoTransportSubsystem.cpp`.
- **Tests** — The serial suite passed cache expiry, per-user cache isolation, fail-open, blocked admission, and active-socket closure tests.
- **User steps** — Apply the SQL owner's M1 migration and configure the Worker service-role secret. Ban an account with an open socket in staging and verify both admission denial and socket closure after cache renewal.

## C-Y1 — AdMob signed fields

- **Done** — Reward fields come exclusively from the signed parameter block. The parser requires the final `signature` and `key_id` pair and rejects appended fields, reserved names in the signed block, and repeated decoded names.
- **Files** — `src/ads/AdMobSsv.ts`, `test/admob-ssv.test.ts`.
- **Tests** — The serial suite passed the appended `custom_data` and duplicate-name regressions, signed grant verification, and signed console probe tests.
- **User steps** — Run the AdMob console probe and a staging test reward after rollout.

## C12 + G16 — Dostla botlara qarşı

- **Done** — The Worker creates a private two-player room. It seats the host at 0 and the partner at 2. Starting fills seats 1 and 3 with the existing Worker bots. The finalization carries `mode`, `bot_seats`, and human participants. The client presents the invite and start controls, displays Bot seats, shows the 60-second no-show message, and reports the unrated match and the caller's daily award limit when applicable. It sends `fvb_start`, `fvb_friend_joined`, and `fvb_end` through the existing Firebase Analytics bridge and its consent settings. The feature flag defaults to off. Room protocol fields are sent only to clients that request them.
- **Files** — `wrangler.jsonc`, `src/worker.ts`, `src/protocol/validation.ts`, `src/match/Match{Engine,DurableObject}.ts`, `src/results/ResultForwarder.ts`, `test/quickplay.test.ts`, `DominoMainMenuWidget.{h,cpp}`, `DominoCafeMenu.cpp`, `DominoCafeHUD.cpp`, `DominoSeatLobbyWidget.cpp`, `DominoPrototypeHUDWidget.h`, `DominoPresentationState.cpp`, `DominoMatchViewModel.{h,cpp}`, `DominoTransportProtocol.cpp`, `DominoOnlineTransport.cpp`, `DominoTransportSubsystem.{h,cpp}`, `DominoMatchEndWidget.cpp`, `DominoMaster8Test.cpp`.
- **Tests** — Worker tests passed for flag-off 404, private listing behavior, a guest partner, third-player rejection, bot seating, and the C12 finalization payload. `Dominonline.Worker.Wave6.FriendsVsBotsProjection` covers host start and the bot projection. Unreal execution is pending.
- **User steps** — Apply the economy migrations before enabling `FRIENDS_VS_BOTS=on` in staging. Use **Dostu dəvət et** to copy the code and paste it into the other client's mode panel. The existing in-app invite and `friend_invite` push require a Supabase friend-room row. The SQL owner needs to extend that invite contract to carry private Worker rooms before in-app or push invites can work for this mode.

## C-GUEST — Guest friend rooms

- **Done** — Guests can open and join the player-hosted friend-room directory and the Worker friends-versus-bots mode. The client acquires an in-memory anonymous Supabase session only when entering a friend-room flow and keeps the guest UI and account-only features gated. The guest completion message explains that the match awards no coins. The Worker rejects guest access to Quick Play, tournament sessions, and ordinary Worker rooms.
- **Files** — `DominonlineAccountSubsystem.{h,cpp}`, `DominonlineFriendRoomSubsystem.{h,cpp}`, `DominoPlayerController.cpp`, `DominoMainMenuWidget.cpp`, `DominoOnlineTransport.cpp`, `DominoTransportSubsystem.{h,cpp}`, `DominoMatchEndWidget.cpp`, `src/auth/SupabaseTokenVerifier.ts`, `src/worker.ts`, `src/match/MatchDurableObject.ts`, `DominonlineAccountTest.cpp`, `test/quickplay.test.ts`.
- **Tests** — Worker guest admission passed. `Dominonline.Account.Wave6.GuestFriendSession` covers lazy anonymous signup, guest state, friend-only credentials, no persistence, and no reward RPC. Unreal execution is pending.
- **User steps** — Enable Anonymous sign-ins in Supabase Auth after applying the guest and M2 migrations. Use an open-access staging pilot for fresh anonymous Worker accounts. Verify guest create and join for both room types, and guest completion with a registered partner.

## C-VIS — Main menu mode visibility

- **Done** — The main menu exposes Sürətli oyun, Dostla botlara qarşı, and Təlim. The menu checks Worker availability and keeps disabled modes visible with Tezliklə when their flag endpoint returns 404. The existing interactive tutorial opens from the main row.
- **Files** — `DominoCafeMenu.cpp`, `DominoMainMenuWidget.{h,cpp}`, `DominoQuickPlaySubsystem.h`, `DominoTextCatalogWave4.inl`, `DominoPremiumMenuTest.cpp`, `src/worker.ts`.
- **Tests** — `Dominonline.Menu.Wave6.ModeAvailability` covers mode presence, 404 captions, disabled actions, and portrait/landscape layout. Unreal execution is pending.
- **User steps** — On an Android test build, inspect the menu with both features off and on, then launch the tutorial from the primary row.

## C-Y2 — Deleted-player forwarding

- **Done** — A legacy `result_unknown_player` response is recorded as a terminal rejection in the Worker outbox. The original finalization remains available for inspection and later results in the batch can proceed. Transient failures retain the existing retry behavior.
- **Files** — `src/results/ResultForwarder.ts`, `test/result-forwarder.test.ts`.
- **Tests** — The serial suite passed the terminal rejection, subsequent forwarding, transient retry, and duplicate-receipt tests.
- **User steps** — Apply the SQL owner's M2 migration before rolling out the Worker. That migration is responsible for paying remaining eligible players when one account has been deleted. Review any legacy `DOMINO_FINALIZATION_UNKNOWN_PLAYER` entries that remain from staging.
