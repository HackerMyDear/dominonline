# Codex task: "Dördüncünü gətir" (bring-a-friend reward)

Goal: when a NEW player and an existing player are accepted friends and finish **3 online matches together** (same table, any teams), **both** can claim a one-time reward of **100 coins**. It rewards bringing a real friend to the table.

## Anti-abuse rules (server-side, all required)
- "New" = the friend's `public.profiles.created_at` is at most 14 days before their FIRST shared match with the caller.
- Shared matches come from `dominonline_private.online_match_participants` (added in `supabase/migrations/20261201100000_friend_rivalry.sql`; it only has matches recorded after that migration — fine).
- Each new player can be "brought" only once (by the first existing friend who qualifies). Each existing player can earn the reward at most 5 times total.
- Anonymous/guest accounts never qualify (check how other RPCs detect anonymous users, e.g. `is_anonymous` in auth.users or profiles flags; follow the existing pattern).
- Claims are idempotent; coins only through `dominonline_private.apply_coins(...)` with a unique event reference like `bring_friend:<pair>:<side>`. Check which `award_source` values apply_coins accepts (see `supabase/migrations/20261105150000_rewarded_ads.sql` and later economy migrations) and add a new allowed source only if needed, in the same style.

## Files you own (edit ONLY these)
- NEW `supabase/migrations/20261201130000_bring_friend_reward.sql`
- NEW `supabase/tests/run-local-bring-friend.cjs` (model on `run-local-friend-rivalry.cjs`)
- `Source/Dominonline/DominonlineSocialSubsystem.h/.cpp`, `Source/Dominonline/DominonlineSocialFriends.cpp`
- `Source/Dominonline/DominonlineSocialWidget.h/.cpp`, `Source/Dominonline/DominonlineSocialTypes.h/.cpp`
- `Source/Dominonline/DominonlineAccountServices.h/.cpp` (add enum values INSIDE the social range: after `FriendRivalries`, before `TableGiftSend`; and their endpoint paths)
- `Source/Dominonline/DominoTextCatalogSocial.inl`, `Source/Dominonline/DominoSocialFriendsTest.cpp`, `Source/Dominonline/DominoSocialWidgetTest.cpp`

Do NOT touch anything else (Claude is editing match-end, HUD, rematch, share, push, menu, Backend files now).

## Backend
1. `public.get_bring_friend_rewards()` → jsonb array of `{friend_id, shared_matches, needed: 3, claimable: bool, claimed: bool}` for the caller's accepted friends where a bring-friend relation is possible (either side is the new player). Authenticated only.
2. `public.claim_bring_friend_reward(p_friend_id uuid)` → `{claimed: true, coins: 100, coin_balance}` or `{already_claimed: true}` or `{error: ...}` (`bring_friend_not_eligible`, `bring_friend_limit`, ...). Persist the brought relation in a private table with unique(new_user) and per-side claim rows.
3. PGlite tests, red first: 3 shared matches → both sides can claim once; 2 matches → not eligible; old account (>14 days) → not eligible; second inviter for same new player → not eligible; 6th reward for one inviter → limit; non-friend → not eligible; anon caller → error; double claim → already_claimed and no double coins. Also re-run `run-local-friend-rivalry.cjs`, `run-local-online-rating.cjs` and `run-local-economy-audit.cjs` and keep them green.

## Client
- After friends + rivalries load, also fetch `get_bring_friend_rewards` (same silent-failure pattern as rivalries in `RefreshFriends`).
- In the friend row: if claimable, a small gold button "Hədiyyəni al (100)" that calls the claim RPC and then refreshes; if in progress, a hint line "Birlikdə 1/3 oyun — hədiyyə üçün" ; if claimed, nothing. Keep the no-scroll layout (see `DominoNoScrollPagesTest.cpp`).
- Also on the friends sheet header area, one short hint: "Yeni dostunu gətir: 3 oyundan sonra ikiniz də 100 coin alırsınız." (English source in code, Azerbaijani in `DominoTextCatalogSocial.inl`).
- Parse tests for both RPC responses.

## Rules
- Real UTF-8 Azerbaijani; grep your added TEXT("...") for `?` afterwards.
- No Unreal build, no commit/push/db push.
- Report to `CODEX_BRING_FRIEND_RESULT.md`.
