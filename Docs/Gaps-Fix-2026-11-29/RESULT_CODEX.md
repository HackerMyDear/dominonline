# Codex account task result

Implemented display-name changes and the email password-recovery entry point within the assigned file list. No Unreal builds, deployments, database pushes, commits, or pushes were run.

## Files changed

- `supabase/migrations/20261129180000_display_name_rpc.sql`: private rename log and implementation, public authenticated-only wrapper, guest/ban enforcement through `social_caller`, trimmed names of 1–64 Unicode characters without controls, per-player row locking and three successful changes per rolling 24 hours. Revokes direct client `display_name` updates so the budget cannot be bypassed. Private functions/tables are not client-callable.
- `supabase/tests/display_name.sql`: rollback-only pgTAP coverage of authentication, guests, bans, privileges, direct-update denial, validation, Azerbaijani UTF-8, rate limits, independent budgets and expiry.
- `supabase/tests/run-local-account.cjs`: isolated PGlite runner copied from the social runner; runs every migration and only the account suite, closes its database even on failure. Shared runners were not edited.
- `Source/Dominonline/DominonlineAccountSubsystem.h/.cpp`: rename/recover APIs, busy and cancellation handling, bearer-authenticated rename, validated success followed by silent profile refresh, localized errors, recovery with explicitly empty bearer/user ID, and identical recovery confirmation for every provider outcome.
- `Source/Dominonline/DominonlineAccountWidget.h/.cpp`: signed-in account-sheet “Adı dəyiş” field and Save action, prefilled current name, “Şifrəni unutdum” login action leading to an email-only form, and recovery confirmation. Rename participates in utility scrolling and re-enables after refresh; recovery participates in existing responsive action columns and touch targets.
- `Source/Dominonline/DominonlineAccountTypes.h/.cpp`: added validation, JSON request writers and rename-response validation. Existing parsing, including `player_number`, was preserved.
- `Source/Dominonline/DominoTextCatalogAccount.inl`: English/Azerbaijani pairs, including “Şifrəni yeniləmək üçün e-poçtunu yoxla.” Real UTF-8 characters are preserved.
- `Source/Dominonline/DominonlineAccountTest.cpp`: appended ProductFilter automation tests; existing tests were preserved.

## Verification

- Initial SQL test run failed because the rename RPC did not yet exist, establishing the missing implementation.
- Final command: `node supabase/tests/run-local-account.cjs Saved/GoogleSignin/pglite-deps` — **21 passed, 0 failed**, exit 0.
- Scoped `git diff --check` passed.
- Strict UTF-8 decoding passed for all 11 implementation/test files. Catalog and SQL tests contain no question marks; Azerbaijani fixtures and confirmation were checked explicitly.
- Read-only code review checked request credentials, recovery privacy, SQL privileges/rate limiting and client lifecycle. Its actionable findings were addressed.
- Unreal automation tests were added but not compiled or executed, per the no-build instruction: `Dominonline.Account.Unit.RenameProtocol`, `RenameFlow`, `RecoverFlow`, `MutationCredentials`. They cover validation/JSON escaping, rename errors and refresh, cancelled callbacks, guest denial, recovery privacy, endpoints and actual transport bearer arguments.

## How to test in Unreal

1. Run `Dominonline.Account.Unit` after Claude's build.
2. Sign in, open the account sheet, save `Əli Şükür`, and confirm the visible profile refreshes while the sheet stays open. Check empty/control/overlong names and the fourth successful rename within 24 hours.
3. Check that the rename form is absent in offline guest mode. Verify the account form remains usable after background profile refresh.
4. From email login choose “Şifrəni unutdum”, enter an email and send. Verify only the email field is requested and both existing and unknown addresses show the same confirmation. Check portrait layout, keyboard scrolling, cancellation and returning to Login/Register tabs.

## Open questions / limitations

- The existing profile parser limits names to 64 FString units. Client rename validation intentionally keeps that same bound to avoid creating a name that subsequently breaks sign-in. Azerbaijani letters use one unit each. SQL independently supports the required 64 Unicode characters; long supplementary-character names submitted outside this client remain subject to the old parser limitation.
- Email delivery and the actual recovery-link destination require verification against the configured Supabase email/template settings; this task implements the specified `/auth/v1/recover` request and entry UI.

## Needs from others

- Claude: compile and run the Unreal automation/manual checks above; no Unreal build was attempted here.
- If full 64-character supplementary-Unicode display names must be supported by the client, update the existing `ParseProfile` display-name length validation in a coordinated follow-up. This task's “Types only add” rule prevented changing that existing condition. Keep its `player_number` logic intact.
