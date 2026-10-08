# Dominonline real Admin provisioning and live validation

8 October 2026; linked project `cgrwidizrbruqaturueb`; UE 5.8.3.

## Provisioned account

The initial query found no intended Auth user. The user then registered `poslandika@gmail.com` through the existing Auth flow and supplied the email confirmation link. Backend verification found the account already confirmed before the supplied link was consumed again. Its localhost redirect is not evidence of failure: the confirmed database state was checked directly. No administrative confirmation bypass or password creation/reset was used.

| Check | Result |
| --- | --- |
| Auth UUID | `b169a368-5062-4484-99f6-968eecd8e5a5` |
| Username | `poslandika` |
| Email confirmed | Yes |
| Profile UUID | Matches Auth UUID |
| Profile count | Exactly one |
| Role UUID | Matches Auth/profile UUID |
| Backend role | `admin`, exactly one row |
| Initial progression/economy | Level1, XP0, coins0; unchanged by provisioning |
| Provisioning method | Existing `supabase/provision_initial_admin.sql`, through authenticated linked CLI 2.120.0 |
| Idempotence | Guarded script successfully replayed; no duplicate role/profile rows |
| Client role/economy writes | Denied; RLS retained |

The existing provisioning script resolves the exact operational email to one trusted backend UUID, requires its profile, and upserts that UUID's role. Before running it, confirmation, profile existence and absence of a ban were checked. No user password was supplied to SQL or to the assistant. Runtime authorization remains the own backend role, never an email/password comparison in Unreal.

## Validation status

- `supabase/verify_real_admin.sql` confirms one Auth user/profile/Admin role, matching UUIDs, confirmation and safe client grants.
- The real UUID's `get_my_role()` returned `admin` under the authenticated database role in a rollback-only operator test; own profile SELECT returned exactly one Level1/XP0/coins0 row. This verifies the database contract, not a fresh HTTP password login.
- Existing rollback-only admin/progression suite: **48 checks passed** under real database roles; all fixtures rolled back. It verifies ordinary users cannot insert/update/delete role rows, role ownership/fallback, forged metadata denial and protected progression.
- Security advisors retain the existing helper EXECUTE/leaked-password protection warnings; no new role-schema changes were made.
- Win64 Editor Development build **succeeded** after the user saved/closed Unreal Editor. The initial link attempt encountered an editor DLL lock; the editor was not forcibly terminated. Existing engine/toolchain notices remain.
- Targeted Unreal automation **11 passed, zero test warnings/errors**: six account unit tests, main menu, account visual/Admin/password fixtures and three reward unit regressions. The visual test uses simulated role responses; it does not certify the real Admin login.
- Real-Admin interactive validation **1 passed, zero test warnings/errors**. The observer recorded fresh normal Auth login, expected UUID, Auth Ready, backend role verified as Admin, visible Admin entry and the user clicking into the existing Admin placeholder panel. The user confirmed the panel opened. No test transport or password injection was used for this test.
- `InteractiveStatus.json` reports `real_admin_login_role_entry_and_manual_route_passed`, `complete=true`, `fresh_login_observed=true`, matching UUID and all Admin route booleans true. `password_captured=false` and `password_change_executed=false`. The expected UUID was supplied only after backend confirmation; the launcher supplied no credential. The game and real session were left open for the user's inspection.
- Real-account password-change UI remains available. No password change was attempted. User acceptance of a chosen new password, old-password denial/new-password success remains pending; the observer never performs it automatically.
- Live Player regression **2 tests passed, zero test warnings/errors**: normal login/own profile/Player role, hidden Admin entry, direct Admin navigation denied, refresh, fresh-process encrypted restore and logout. The `-PlayerOnly` fixture harness used exactly one disposable confirmed Player and did not assign it Admin. Guarded cleanup verified zero fixture Auth/profile rows. The real Admin account was preserved.
- Simulated Admin placeholder screen was visually inspected after the current account visual rerun; the text/layout is readable. Real-account manual UI evidence is separately collected by the interactive observer.
- Actual `RealAdminEntry.png` and `RealAdminPanel.png` were inspected: real own profile and ADMIN button are visible, the placeholder panel opens with readable Azerbaijani text, and no credential fields are shown. This verifies the user-performed Windows login/button route; it does not certify Android touch or real-account password-change acceptance.

Current evidence is beneath ignored `Saved/RealAdminValidation`: `RemoteFinal.json`, `ClientRole.json`, `BackendTests.json`, `Build.log`, `Automation/index.json`, `Player/Session-Report/index.json`, `Player/RestoreLogout-Report/index.json`, `Player/Cleanup.json`, `InteractiveReport/index.json`, `InteractiveStatus.json`, and the two real Admin screenshots. Backend tests: 48; Unreal tests across the three runs: 11 targeted + 2 live Player + 1 interactive real Admin = **14 passed**. All Unreal test reports have zero warnings/errors. Existing engine/toolchain startup notices are not counted as test warnings.

## Interactive validation workflow

1. Save any editor work and close Unreal Editor so the requested build can link.
2. Complete Win64 build and targeted tests.
3. Run `supabase/tests/start_real_admin_validation.ps1`. It opens a visible game window with the real account subsystem, no credentials in arguments, and a one-hour opt-in observer. It removes stale observation UUID/status files only from `Saved/RealAdminValidation`.
4. After backend verification, write only the confirmed Admin UUID to ignored `Saved/RealAdminValidation/ExpectedAdminUuid.txt`. The observer logs out only an already-signed-in intended account so the next login proves a fresh normal Auth flow. Any other account must be switched by the user.
5. The user enters the real email/password in the existing game UI. The observer verifies Auth Ready, the expected backend UUID, Admin role/entry and normal main-menu gate. No production authorization rule uses the local UUID file; it is only a test expectation.
6. The user clicks Admin. The observer verifies the existing placeholder panel, captures only credential-free Admin screens and exports a sanitized status/report. The game remains open; no real account/session is deleted and no password is changed.
7. Optional real password-change acceptance is performed by the user through `PAROLU DƏYİŞ`. Never send passwords through chat or put them in scripts. This task does not automatically change the user's password.

Observer status and backend evidence are ignored files beneath `Saved/RealAdminValidation`. Status contains UUID and boolean checks only. No screenshots are requested on login/register/password forms. Existing normal session storage protects refresh tokens with Windows DPAPI; no plaintext password persistence was added.

## Task files

Created:

- `Source/Dominonline/DominonlineRealAdminTest.cpp` — opt-in interactive real-account observer; no password/email authorization implementation.
- `supabase/verify_real_admin.sql` — read-only account/role/grant/economy configuration verification.
- `supabase/tests/start_real_admin_validation.ps1` — visible interactive game launcher, no credentials.
- `REAL_ADMIN_PROVISIONING.md` — this status/evidence report.

Updated:

- `Source/Dominonline/DominonlineAccountLiveTest.cpp` — direct Admin route denial assertion for live Player fixtures.
- `supabase/tests/test_unreal_account_live.ps1` — `-PlayerOnly` mode for an isolated regression fixture, no real Admin password/account mutation.

No migrations, account runtime/UI, Auth configuration, password handling, game rules/scoring/bots/networking, assets, XP/Coin rule values, or Android files were edited. No real account was removed. No commit or staging was performed. Whole-tree `git diff --check` retains the known unrelated `Config/DefaultEditor.ini:6` EOF blank line.

Final checkpoint: 20 modified entries, 198 untracked entries, zero staged; HEAD remains `d3f8b09b342f6c9e7a9ecf6ce3650911a8ef970d`. Starting status was 20 modified/196 untracked; the two new status entries are the observer source and this report (SQL/scripts are beneath already-untracked `supabase/`). All six task files have clean trailing whitespace. Existing three migration SHA-256 values match the preceding milestone. Nine preserved source/config/migration hashes are unchanged. Remote XP/Coin rule records including timestamps match the initial snapshot. Scans found no server secret/full JWT in task files/logs and no operational admin email in the Unreal observer. No isolated encrypted fixture test slots remain after cleanup. Final remote verification still finds exactly one confirmed real Admin account/profile/role at Level1/XP0/coins0.

## Next task

**INVENTORY + PREMIUM NAME + COSMETIC ITEM FOUNDATION**. Real Admin/login/Windows button-route validation is complete. The optional real-account password-change acceptance remains user-performed: choose a new password in `PAROLU DƏYİŞ`, then independently verify old-password denial and new-password login. No automatic password change was performed.
