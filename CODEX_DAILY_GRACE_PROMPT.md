# Codex task: daily streak grace ("bir gün buraxsan da seriya qorunur")

Today `public.claim_daily_reward()` (supabase/migrations/20261104160000_daily_rewards_achievements.sql) resets the 7-day streak to day 1 whenever a player misses one day. We want a gentle rule: **one missed day per 7 days is forgiven**. If the last claim was exactly 2 days ago (today - 2) and the player has not used a grace in the last 7 days, the streak continues (`last.streak_day % 7 + 1`) and this claim is marked as a grace. Otherwise the existing rules apply unchanged.

## Files you own (edit ONLY these; Claude edits other files at the same time)
- NEW `supabase/migrations/20261201110000_daily_streak_grace.sql`
- `supabase/tests/run-local-daily-rewards.cjs` (extend it; keep all existing checks green)
- `Source/Dominonline/DominonlineDailySubsystem.h/.cpp`, `Source/Dominonline/DominoDailyTest.cpp`
- `Source/Dominonline/DominoTextCatalogWave4.inl` (new Azerbaijani strings go here)
- the daily widget file(s) that show the claim result, ONLY if needed to show the grace line (find them via `DominonlineDailySubsystem` usages; list them in the report)

Do NOT touch: `Backend/`, `DominoTextCatalog.inl`, `DominoTextCatalogSocial.inl`, `DominoMatchEndWidget*`, `DominoRematch*`, `DominoShare*`, `DominoMainMenuWidget*`, `DominoCafeHUD.cpp`, `DominoSeatLobbyWidget.cpp`, `DominoPushSubsystem*`, social files, account service files.

## Backend
1. `alter table dominonline_private.daily_reward_claims add column grace boolean not null default false;`
2. `create or replace function public.claim_daily_reward()` keeping everything else identical (privileges, idempotency, apply_coins call, response keys). Add the grace rule above (Baku day from `dominonline_private.baku_today()`). The response gets `'grace_used', true` only when a grace was applied.
3. If `public.get_my_daily_status()` (or any status RPC) predicts the next streak day, update it the same way so the UI never shows a different day than the claim gives. Keep its response shape; you may add `grace_available boolean`.
4. Tests (PGlite, red first): miss one day → streak continues and grace=true; second miss within 7 days → reset to 1; miss two days → reset; after 7+ days a new grace is allowed; double claim same day stays idempotent; day 7 → day 1 wrap still works. Run `node supabase/tests/run-local-daily-rewards.cjs Saved/GoogleSignin/pglite-deps`.

## Client
- Parse `grace_used` from the claim response; when true, show a short extra line: "Bir gün buraxdın, amma seriyan qorundu!" (English source string: "You missed a day, but your streak was kept!"). Add a parse test.

## Rules
- Azerbaijani letters must stay real UTF-8; after finishing, grep your added lines for `?` inside TEXT("...") and fix.
- Do not build Unreal, do not commit, push or `supabase db push`.
- Report to `CODEX_DAILY_GRACE_RESULT.md`: files changed, tests run, open questions.
