# Gemini B — Block and report players, invite clock skew, social strings

Read COMMON_RULES.md first.

## Problems (verified)
1. No way to block or report a player. A declined/removed harasser can re-send friend requests and invites forever. Google Play expects block/report in social games.
2. I6: invites are dropped when the phone clock is fast: the client compares server `expires_at` with local `FDateTime::UtcNow()` (DominonlineSocialTypes.cpp ParseInvites, DominonlineSocialFriends.cpp TickFriends, DominonlineSocialWidget.cpp).
3. Some social/FvB strings bypass the catalog (literals or FText::AsCultureInvariant for UI text) in the social files.

## Goal
SQL — new migration `supabase/migrations/20261129160000_block_report.sql`:
- `public.player_blocks(blocker, blocked, created_at)` unique pair, RLS self-only read; RPCs `block_player(target uuid)` (also deletes any friendship and pending invites between them), `unblock_player(target uuid)`, `list_blocked_players()` → `{"blocked":[{"user_id","display_name","player_number"}]}`.
- `public.player_reports` (reporter, target, reason text check in ('abuse','cheating','name','spam','other'), details ≤ 300 chars, created_at); RPC `report_player(target uuid, reason text, details text)`; max 10 reports per reporter per day and 1 per target per day; no client read access.
- Blocking in either direction must stop: send_friend_request, send_friend_request_by_number (latest definition is in 20261129140000_invite_push_night_and_id_limit.sql), send_room_invite, send_match_invite (20261129120000_fvb_friend_invites.sql), send_table_gift (find its latest migration). Return error `social_blocked` (do not reveal to the blocked player who blocked them — use the same `social_user_not_found` for by-number/by-name lookups). Recreate those functions with `create or replace`, copying the latest bodies exactly and adding only the block check.
- Tests: `supabase/tests/block_report.sql`, added to `supabase/tests/run-local-social.cjs`. Run `node supabase/tests/run-local-social.cjs Saved/GoogleSignin/pglite-deps` — Claude runs this; write tests so all suites pass.

Client:
- Social subsystem: BlockPlayer / UnblockPlayer / ReportPlayer / FetchBlocked using Account->SendSocialRequest with the pre-added request kinds; blocked list state; error message for `social_blocked`.
- Friends sheet (DominonlineSocialWidget): on each friend and incoming-request row add a compact "..." or "Blokla" action; a report flow with the 5 reasons (simple choice buttons, no free text needed); a third tab "Bloklananlar" listing blocked players with "Blokdan çıxar". Keep the landscape layout fitting without scrolling for 2 rows per page (see the existing pager) — the rendered test Dominonline.Social.Visual.Preview must still pass.
- Clock skew: make invite expiry use the HTTP `Date` response header or remaining seconds computed at parse time with FPlatformTime (monotonic), not the phone's wall clock.
- Move UI literals in the social files to the catalog (DominoTextCatalogSafety.inl).

## Your files
supabase/migrations/20261129160000_block_report.sql, supabase/tests/block_report.sql, supabase/tests/run-local-social.cjs, Source/Dominonline/DominonlineSocialTypes.h/.cpp, DominonlineSocialSubsystem.h, DominonlineSocialFriends.cpp, DominonlineSocialWidget.h/.cpp, DominoSocialFriendsTest.cpp, DominoSocialWidgetTest.cpp, DominoTextCatalogSafety.inl.

## Result
Write Docs/Gaps-Fix-2026-11-29/RESULT_GEMINI_B.md.

## Tooling (important)
You have NO shell: any terminal command is denied and ends your run. Do not spawn subagents. Read files with the file viewer, edit with the edit tool. Claude builds and runs all tests afterwards.
