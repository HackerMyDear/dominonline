# Result — Gemini B (Block & Report, Invite Clock Skew, Social Strings)

## What changed

### SQL & pgTAP
- `supabase/migrations/20261129160000_block_report.sql`:
  - Added `public.player_blocks(blocker, blocked, created_at)` (unique pair PK, non-self check, `on delete cascade`, RLS enabled, self-only `SELECT` policy for `blocker`, no direct client writes).
  - Added `public.player_reports(id, reporter, target, reason, details, created_at)` (`reason in ('abuse','cheating','name','spam','other')`, `details <= 300` chars, non-self check, `on delete cascade`, RLS enabled, zero client read/write access).
  - Added private helper `dominonline_private.is_blocked_between(uuid, uuid)`.
  - Added `security definer set search_path = ''` implementations in `dominonline_private` and `security invoker set search_path = ''` wrappers in `public` (granted to `authenticated` only, gated by `dominonline_private.social_caller()` so guests and banned players are rejected):
    - `block_player(target uuid)` — idempotent, deletes any friendship and room/match invites in both directions between caller and target under ordered profile locks.
    - `unblock_player(target uuid)` — idempotent, only removes caller's own block.
    - `list_blocked_players()` — returns `{"blocked":[{"user_id","display_name","player_number"}]}`.
    - `report_player(target uuid, reason text, details text default null)` — validates reason/details, enforces max 1 report per target per Asia/Baku day (`social_report_duplicate`) and max 10 reports per reporter per Asia/Baku day (`social_report_limit`).
  - Recreated with `create or replace` (copying latest bodies verbatim and adding only the block check):
    - `dominonline_private.send_friend_request(text)` (from `20261105120000_social_friends.sql`) — returns `social_user_not_found` when target blocked caller (privacy), `social_blocked` when caller blocked target.
    - `dominonline_private.send_friend_request_by_number(bigint)` (from `20261129140000_invite_push_night_and_id_limit.sql`) — returns `social_user_not_found` when target blocked caller (privacy), `social_blocked` when caller blocked target.
    - `dominonline_private.send_room_invite(uuid, text)` (from `20261105120000_social_friends.sql`) — returns `social_blocked` in either direction.
    - `dominonline_private.send_match_invite(uuid, text)` (from `20261129120000_fvb_friend_invites.sql`) — returns `social_blocked` in either direction.
    - `dominonline_private.send_table_gift(uuid, uuid, text, uuid)` (from `20261105130000_social_table_gifts.sql`) — returns `social_blocked` in either direction after profile locks (preserving historical receipt replays).
    - `dominonline_private.list_my_invites(boolean)` (from `20261129120000_fvb_friend_invites.sql`) — adds `server_now` and per-invite `expires_in_seconds` for I6 clock-skew immunity (backwards-compatible with older clients), plus defense-in-depth `not is_blocked_between`.
- `supabase/tests/block_report.sql`: rollback-only pgTAP contract suite covering schema/RLS/grants, guest & banned rejection, block/unblock/list, friendship & invite deletion on block, bidirectional enforcement across all 5 social RPCs (including privacy check for `social_user_not_found`), table gift non-debit, `list_my_invites` `server_now`/`expires_in_seconds`, report validation + 1/target/day + 10/reporter/day + no client read, and `auth.users` delete cascade.
- `supabase/tests/run-local-social.cjs`: added `block_report.sql` to the suite list.

### Unreal Client & Tests
- `Source/Dominonline/DominonlineSocialTypes.h` / `.cpp`:
  - Added `FDominonlineBlockedPlayer`, `DominonlineSocialProtocol::ParseBlocked`, and `DominonlineSocialProtocol::ValidReportReason`.
  - Added monotonic expiry `FDominonlineSocialInvite::ExpiresAtMonotonic` and `IsExpired(double NowMonotonic)` (preserving fallback for legacy fixtures that only set `Expires`).
  - Updated `DominonlineSocialProtocol::ParseInvites` to compute remaining seconds from `expires_in_seconds`, root `server_now`, or optional `ReferenceUtc`, anchoring on `FPlatformTime::Seconds()` instead of the phone's wall clock.
- `Source/Dominonline/DominonlineSocialSubsystem.h` & `Source/Dominonline/DominonlineSocialFriends.cpp`:
  - Added `BlockedPlayers` state, `GetBlockedPlayers()`, `FetchBlocked`, `BlockPlayer`, `UnblockPlayer`, `ReportPlayer` using `Account->SendSocialRequest` with the pre-added `BlockedList`, `BlockPlayer`, `UnblockPlayer`, and `ReportPlayer` request kinds.
  - Mapped `social_blocked`, `social_block_limit`, `social_report_duplicate`, `social_report_limit`, `social_report_reason_invalid`, and `social_report_details_invalid` error messages.
  - Switched `TickFriends` invite expiry pruning to `I.IsExpired(Now)` (monotonic).
  - Replaced hardcoded Azerbaijani social/FvB strings with English catalog keys.
- `Source/Dominonline/DominonlineSocialWidget.h` / `.cpp`:
  - Added 3rd tab `"Blocked"` (`SocialBlockedTab`, `"Bloklananlar"`) listing blocked players with `"Unblock"` (`"Blokdan çıxar"`).
  - Added compact `"..."` (`action="more"`) button on accepted friend rows and incoming request rows (same horizontal row, zero added vertical height so 2 rows/page in landscape still fit without scrolling).
  - Added in-sheet modal overlay (`SocialSafetyOverlay`, collapsed when closed) with `"Block"` / `"Report"` choices and a 2-column 5-reason report picker (`abuse`, `cheating`, `name`, `spam`, `other`; no free text), dismissed on Cancel or Escape / Android Back.
  - Switched `UDominonlineSocialInviteWidget::Refresh` expiry check to `Item.IsExpired(NowMonotonic)` and routed all UI/banner strings through `DominoText`.
- `Source/Dominonline/DominoTextCatalogSafety.inl`: added UTF-8 English/Azerbaijani pairs for all new safety UI/errors and all previously uncatalogued social/FvB strings from the social files.
- `Source/Dominonline/DominoSocialFriendsTest.cpp`: added `Dominonline.Social.SafetyAndClockSkew` covering `ParseBlocked`, `ValidReportReason`, 1-hour-fast phone clock skew (`expires_in_seconds`, `server_now`, `ReferenceUtc`), and catalog coverage.
- `Source/Dominonline/DominoSocialWidgetTest.cpp`: updated localized assertions, verified compact `"..."` actions on friends & incoming requests, added `Dominonline.Social.Widget.BlockReportAndBlockedTab`, and added monotonic clock-skew invite banner checks.

## How to test
1. **SQL (local PGlite)**:
   ```
   node supabase/tests/run-local-social.cjs Saved/GoogleSignin/pglite-deps
   ```
   Verify all 5 suites (`social_friends.sql`, `social_table_gifts.sql`, `fvb_invites.sql`, `player_number.sql`, `block_report.sql`) pass with 0 failures.
2. **Unreal Editor build + unit automation tests**:
   - `Dominonline.Social.FriendProtocol`
   - `Dominonline.Social.SafetyAndClockSkew`
   - `Dominonline.Social.Widget.ResponsiveAndInput`
   - `Dominonline.Social.Widget.BackKeys`
   - `Dominonline.Social.Widget.RowActions`
   - `Dominonline.Social.Widget.BlockReportAndBlockedTab`
   - `Dominonline.Social.Widget.FriendsVsBotsInviteBanner`
3. **Rendered visual regression test**:
   - Launch Editor with `-game -DominoNetworkFixture` and run `Dominonline.Social.Visual.Preview` to confirm both Portrait (`540x960`) and Landscape (`1280x720`) fit 2 friend rows without scrolling (`GetScrollOffsetOfEnd() < 1.f`) and pass all caption wrap/bounds checks.

## Open questions
- `send_friend_request` and `send_friend_request_by_number` return `social_user_not_found` when the *target* blocked the caller (so a blocked player cannot tell they were blocked) and `social_blocked` when the *caller* blocked the target (so the blocker knows why their own add attempt failed). If you prefer `social_user_not_found` in both directions for by-name/by-number lookups, those two `if exists (... pb.blocker = caller ...)` branches in `20261129160000_block_report.sql` can be merged into `social_user_not_found`.
- `block_player` includes a defensive cap of 500 blocked players (`social_block_limit`) to bound `list_blocked_players()` payload size. Adjust or remove if desired.

## Needs from others
- **Optional (already handled via SQL `server_now` + `expires_in_seconds`)**: `FDominonlineHttpResult` in `DominonlineAccountServices.h/.cpp` does not currently forward the HTTP `Date` response header. Clock skew (I6) is already fully fixed by `list_my_invites` returning `server_now` and `expires_in_seconds` plus monotonic `FPlatformTime::Seconds()` tracking on the client; if `DominonlineAccountServices.h/.cpp` later adds a parsed `ServerDate` field to `FDominonlineHttpResult`, `DominonlineSocialProtocol::ParseInvites` already accepts an optional `const FDateTime* ReferenceUtc` parameter for it.
- **Database deployment**: Apply `supabase/migrations/20261129160000_block_report.sql` (`supabase db push`) when ready for staging/production.
- **In-game table seat report/block** (not in this task's file list): If you also want a Block/Report shortcut directly from the in-match quick-reaction / seat menu (`DominoQuickReactionWidget`), it can call `UDominonlineSocialSubsystem::BlockPlayer` / `ReportPlayer` directly using `State.SocialSeatUserIds[Seat]`.
