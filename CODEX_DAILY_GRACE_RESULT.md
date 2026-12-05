# Daily streak grace result

Implemented one forgiven missed Baku day per rolling seven days. A last claim from today minus two continues the ladder only if no grace claim exists newer than today minus seven. A grace exactly seven days old permits another grace. Longer gaps and a second miss during cooldown reset to day 1; consecutive days and day 7 wrapping retain their existing behavior.

## Files changed

- `supabase/migrations/20261201110000_daily_streak_grace.sql` (new): adds the non-null, default-false `grace` column; replaces both daily reward and status RPCs with matching grace calculations. Existing response fields, function privileges, coin writer call and same-day idempotency are retained. Only a newly applied grace returns `grace_used: true`; replay receipts keep their previous shape.
- `supabase/tests/run-local-daily-rewards.cjs`: loads the new migration and extends the existing suite with grace persistence, reward amounts, predicted/claimed day agreement, cooldown boundaries, repeated claims and wraparound checks. Existing authentication, task and achievement checks remain green.
- `Source/Dominonline/DominonlineDailySubsystem.h`: adds an optional grace output to claim parsing and an optional message-preservation flag to refresh. Existing call sites remain compatible.
- `Source/Dominonline/DominonlineDailySubsystem.cpp`: parses `grace_used`, appends the grace line only for a newly collected daily grace reward, and keeps the claim message visible through the automatic status/rating refresh. Pre-existing streak-achievement error handling was preserved.
- `Source/Dominonline/DominoDailyTest.cpp`: adds grace parsing checks for true, missing, false, replay and malformed receipts, plus translation coverage for the grace line and complete two-line result.
- `Source/Dominonline/DominoTextCatalogWave4.inl`: adds the exact Azerbaijani line, `Bir gün buraxdın, amma seriyan qorundu!`, and the complete translated two-line receipt. The combined catalogue entry lets the existing widget translate the whole message and retain language switching.
- `CODEX_DAILY_GRACE_RESULT.md`: this report.

Widget files changed: **none**. Inspected `Source/Dominonline/DominoClubMenu.cpp`: `RefreshDailyControls()` already renders `GetMessage()` using `DominoText::Text`, which supports the complete translated two-line result.

## Verification

- Red first: extended the PGlite suite before implementing the migration. It failed at the missed-day status assertion with actual day **1**, expected day **7**.
- `node supabase/tests/run-local-daily-rewards.cjs Saved/GoogleSignin/pglite-deps`: **16 checks passed**, including all existing unrelated checks. Covers one missed day, a second miss with grace two and six days old, two missed days, grace reuse after exactly seven and eight days, grace and ordinary day-7 wrapping, consecutive claims during cooldown, stored grace flags, and same-day replay without another payout.
- `node --check supabase/tests/run-local-daily-rewards.cjs`: passed.
- Scoped `git diff --check`: passed; Git emitted line-ending conversion notices only.
- Strict UTF-8 decoding and grep of added `TEXT("...")` literals for question marks: passed. Exact Azerbaijani grace wording also verified. An initial auxiliary text assertion failed because PowerShell's Python stdin pipeline altered the non-ASCII test literal; rerunning with Unicode escapes verified the actual file bytes successfully.
- Unreal automation tests were added but **not run**; no Unreal build was performed, as instructed. Runtime rendering and client compilation remain unverified.

## Open questions

None. The seven-day boundary is interpreted as allowing another grace once seven Baku calendar days have elapsed since its previous use; tests cover this boundary explicitly.

No commits, pushes, hosted database operations or edits to prohibited files were performed. Existing concurrent workspace changes were preserved.
