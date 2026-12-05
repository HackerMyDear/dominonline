# Gemini C — Economy Hardening & Pending Online Reward Recovery (I10 + I8)

## What changed

### Database & pgTAP tests
- `supabase/migrations/20261129170000_economy_hardening.sql` (new)
  - Added `min_streak integer not null default 0 check (min_streak between 0 and 1000)` on `public.achievement_definitions`.
  - Set `online_only = true` for every achievement with `coins >= 100` (`big_hand`, `streak_3`, `dry_win`, `regular_25`, `online_10`, `closer_50`, `streak_10`, `legend`) and added check constraint `achievement_definitions_high_payout_online (coins < 100 or online_only)`. Small achievements (`first_win`, `domino_close`, `fish`, `blitz_win`) continue to allow offline matches, and offline match caps/amounts (15/day, 10 coins / 5 XP) are unchanged.
  - Set `min_streak = 3` on `streak_3` and `min_streak = 10` on `streak_10`.
  - Added private helper `dominonline_private.best_win_streak(p_user, p_since, p_online_only)` computing the longest consecutive win run in chronological order (`coalesce(online_match_results.completed_at, created_at)` with deterministic tie-breaking) across the same match sources as `completed_play_record`.
  - Recreated `public.claim_achievement(p_achievement_key text)` (`security definer set search_path = ''`, granted to `authenticated` only, gated by `dominonline_private.daily_caller()`) to enforce `badge.online_only` and `badge.min_streak` while preserving already-claimed achievements (`already_claimed: true`, never revoked).
  - Added partial index `match_reward_events_user_pending_online_idx` and RPC `public.list_my_pending_match_rewards()` (`security definer set search_path = ''`, granted to `authenticated` only, gated by `dominonline_private.daily_caller()`) returning `{ "rewards": [{ id, match_id, coins, xp, created_at }, ...] }` for up to 20 unclaimed (`pending`) `mode = 'online'` rewards from the last 30 days with enabled rules.
- `supabase/tests/economy_hardening.sql` (new)
  - Verifies achievement metadata/privileges, blocks offline farming on all `>= 100` coin achievements while keeping `< 100` coin achievements working offline, verifies already-claimed achievements stay claimed, verifies consecutive win streaks (`streak_3` and `streak_10`), and tests `list_my_pending_match_rewards()` filtering (30-day window, 20-row cap, own-only, online-only, pending-only, post-claim removal, guest & ban rejection).
- `supabase/tests/run-local-economy-audit.cjs` (edited)
  - Added `'economy_hardening.sql'` to the pgTAP runner suite list. No older economy test expectations needed changes.

### Client & unit tests
- `Source/Dominonline/DominoTextCatalogEconomy.inl` (edited)
  - Added bilingual catalog pairs (UTF-8 Azerbaijani):
    - `"Reward from previous match: +%lld coins"` -> `"Əvvəlki matçdan mükafat: +%lld coin"`
    - `"Loading reward…"` -> `"Mükafat yüklənir…"`
- `Source/Dominonline/DominonlineRewardSubsystem.h` & `Source/Dominonline/DominonlineRewardSubsystem.cpp` (edited)
  - Added `FDominonlinePendingMatchReward`, `ParsePendingMatchRewards(...)`, `CheckPendingMatchRewards()`, `NotifyLeftOnlineMatchEnd(...)`, `IsOnlineRewardLookupInProgress(...)`, and `UDominonlineRewardToastWidget` (non-modal, hit-test-invisible auto-dismissing top banner).
  - On account `Ready` (scheduled via `FTSTicker` on next tick so existing synchronous reward unit tests are unaffected) and on returning to the main menu (`FCoreUObjectDelegates::PostLoadMapWithWorld` on standalone non-rematch loads), calls `EDominonlineAccountRequest::PendingMatchRewards` via `Account->SendDailyRequest(...)`, claims each pending reward sequentially via the existing `EDominonlineAccountRequest::RewardClaim` / `DominonlineRewardProtocol::ClaimBody(..., false)` / `ParseResult` path, refreshes profile silently, and announces `"Əvvəlki matçdan mükafat: +N coin"` (localized via `DominoText::Format`).
  - If the player leaves an online match-end screen before the Worker finishes forwarding, schedules one 4-second follow-up check when the immediate main-menu check returns empty.
- `Source/Dominonline/DominoMatchEndWidget.h` & `Source/Dominonline/DominoMatchEndWidget.cpp` (edited)
  - Added a subtle `"Mükafat yüklənir…"` (`DominoText::Text(TEXT("Loading reward…"))`) status label shown while `IsOnlineRewardLookupInProgress(View.MatchId)` is true, updated in `Present(...)` and `NativeTick(...)`, without ever disabling `MenuButton`.
  - `HandleMenu()` notifies `UDominonlineRewardSubsystem::NotifyLeftOnlineMatchEnd(...)` before calling `Controller.ReturnToMainMenu()`.
- `Source/Dominonline/DominoRewardPendingTest.cpp` (new)
  - Added three `ProductFilter` automation tests:
    - `Dominonline.Reward.Unit.PendingProtocol` (endpoint, JSON parsing, dedupe, 20-item cap, error rejection, `az`/`en` catalog translations)
    - `Dominonline.Reward.Unit.PendingRecoveryFlow` (auto-schedule on `Ready`, sequential `RewardClaim` recovery, total coin announcement, profile refresh, delayed follow-up after early match-end leave, logout cancellation, guest no-op)
    - `Dominonline.Reward.Unit.MatchEndLoadingIndicator` (`"Mükafat yüklənir…"` visible during lookup, hidden after claim, `MAIN MENU` button enabled throughout)

## How to test
1. **SQL / pgTAP (PGlite):**
   ```bash
   node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
   ```
   Confirm all 9 suites (including `economy_hardening.sql`) pass with 0 failures.
2. **Unreal build & automation tests:**
   Build `DominonlineEditor` and run:
   - `Dominonline.Reward.Unit.` (covers both existing `DominonlineRewardTest.cpp` and new `DominoRewardPendingTest.cpp` tests)
3. **Manual smoke test:**
   - Complete an online match and tap `ANA MENYU` immediately while `"Mükafat yüklənir…"` is shown -> verify `ANA MENYU` is clickable immediately, and upon returning to the main menu (or after relaunching the app), the pending reward is auto-claimed, wallet balance increases, and `"Əvvəlki matçdan mükafat: +5 coin"` appears in the top banner.

## Open questions
- `legend` ("Beat the computer at level 7", 500 coins) is `>= 100` coins, so per the delegated rule ("Achievements paying 100 coins or more count ONLY server-verified online matches") it now has `online_only = true` in `achievement_definitions` (requiring 3 verified online matches and 1 verified online win in addition to the local unlock). If the owner later wants `legend` specifically to have a lower coin reward (< 100) so pure offline ladder players can claim it, or wants its description updated to reflect online play, that is a small follow-up decision.

## Needs from others
- `Source/Dominonline/DominonlineDailySubsystem.cpp` (not in Gemini C's file list): `DominonlineDailyProtocol::FormatClaimError` currently reads `matches`/`matches_needed` and `wins`/`wins_needed` on `achievement_not_earned`; optionally extend it to also format the new `streak` and `streak_needed` fields returned by `claim_achievement` so players who have 10 non-consecutive wins see a specific consecutive-streak hint instead of the generic `"Bu mükafat üçün daha çox online matç lazımdır."` fallback.
- Remember to apply `supabase/migrations/20261129170000_economy_hardening.sql` to staging/production Supabase before shipping the client build.
