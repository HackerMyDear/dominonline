# Gemini C — Offline coin farming and lost online rewards

Read COMMON_RULES.md first.

## Problems (verified by the audit; re-check before changing)
1. I10: a script can call begin_offline_match / finish_offline_match every 3 minutes with p_won=true (15 paid/day) and offline matches count for 11 of 12 achievements, including big payouts (legend 500 coins after 3 matches, streak_10 400 coins for 10 non-consecutive wins). Evidence: supabase/migrations/20261122120050_offline_match_completion.sql, 20261122120100_verified_achievement_task_claims.sql, 20261123110000_ban_and_guest_access.sql.
2. I8: after an online match, if the player leaves the result screen before the Worker has forwarded the result (or closes the app before the client retry), the pending reward is never claimed and there is no recovery. Evidence: DominoMatchEndWidget.cpp, DominonlineRewardSubsystem.cpp.

## Decisions (owner delegated; keep them)
- Offline (vs computer) matches keep their small daily coin/XP (no change to the 15/day cap or amounts).
- Achievements paying 100 coins or more count ONLY server-verified online matches (match_reward_events / verified online results). Streak achievements must count CONSECUTIVE wins in order. Small achievements may keep counting offline matches.
- Already-claimed achievements are never taken back.
- Online rewards must never be lost: the server is the source of truth.

## Goal
- SQL migration `supabase/migrations/20261129170000_economy_hardening.sql`: recreate the achievement progress/claim functions with the rules above (copy the latest bodies; find them with a search across migrations). Add RPC `list_my_pending_match_rewards()` returning unclaimed online match rewards of the caller (id, match_id, coins, xp, created_at; at most 20, last 30 days) using the existing reward tables. Tests: `supabase/tests/economy_hardening.sql`, added to `supabase/tests/run-local-economy-audit.cjs`. Run `node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps` — Claude runs this; write tests so all suites pass, update older test expectations only where the new rule intentionally changes them and say so.
- Client: DominonlineRewardSubsystem — on account Ready (and on returning to the main menu), call PendingMatchRewards via Account->SendDailyRequest (the kind is in the daily range) and claim each with the existing claim path; announce "Əvvəlki matçdan mükafat: +N coin". On the result screen show a small "Mükafat yüklənir…" state until the reward lookup finishes (DominoMatchEndWidget), without blocking the Main menu button.

## Your files
supabase/migrations/20261129170000_economy_hardening.sql, supabase/tests/economy_hardening.sql, supabase/tests/run-local-economy-audit.cjs (+ older economy test files only if an expectation must change), Source/Dominonline/DominonlineRewardSubsystem.h/.cpp, DominoMatchEndWidget.h/.cpp, DominoTextCatalogEconomy.inl, reward unit tests (existing reward test file or a new DominoRewardPendingTest.cpp).

## Result
Write Docs/Gaps-Fix-2026-11-29/RESULT_GEMINI_C.md.

## Tooling (important)
You have NO shell: any terminal command is denied and ends your run. Do not spawn subagents. Read files with the file viewer, edit with the edit tool. Claude builds and runs all tests afterwards.
