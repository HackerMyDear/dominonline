# Dominonline live account foundation

Implemented on 2026-10-08 for UE 5.8.3 and Supabase project `cgrwidizrbruqaturueb`.

The subsequent [admin and progression foundation](ADMIN_LEVEL_FOUNDATION.md) extends the current runtime with backend role verification, level thresholds, read-only progress, and authenticated password change. Validation below records the original account milestone.

The subsequent [reward and coin economy foundation](ECONOMY_FOUNDATION.md) adds trusted event claims, independent backend XP/coin rules, ledger auditing, profile refresh and reward UI. Real match completion verification and rewarded-ad provider integration remain pending.

## Files and ownership

Created:

- `Source/Dominonline/DominonlineAccountSubsystem.h/.cpp`: GameInstance account lifecycle, auth states, session refresh/restore, logout, and own-profile cache.
- `Source/Dominonline/DominonlineAccountTypes.h/.cpp`: Blueprint read-only profile, player/admin role reservation, validation, strict JSON parsing, and sanitized Azerbaijani errors.
- `Source/Dominonline/DominonlineAccountServices.h/.cpp`: centralized Unreal HTTP endpoints, client configuration, and protected session-store interface/implementations.
- `Source/Dominonline/DominonlineAccountWidget.h/.cpp`: native login/register gate and ready-state profile/logout strip.
- `Source/Dominonline/DominonlineAccount_Android.xml`: Android Keystore AES/GCM persistence bridge.
- `Source/Dominonline/DominonlineAccountTest.cpp`: protocol, state/security, refresh/restore, storage failure, and real Windows DPAPI tests.
- `Source/Dominonline/DominonlineAccountLiveTest.cpp`: opt-in live HTTP tests and a separate rendered UI fixture test.
- `Config/DefaultAccount.ini`: public project URL, publishable client key, and minimum password length.
- `supabase/tests/test_unreal_account_live.ps1`: isolated live-account test harness with guarded cleanup.
- This report.

Modified only three existing files: `Dominonline.Build.cs` for HTTP/JSON and platform storage dependencies, and `DominoMainMenuWidget.h/.cpp` for the account overlay, Ready gate, and gated Play button. The existing café menu implementation and all gameplay/visual assets are unchanged.

## Runtime contract

States are `Unauthenticated`, `Registering`, `LoggingIn`, `AwaitingEmailConfirmation`, `Authenticated`, `LoadingProfile`, `Ready`, `RefreshingSession`, and `AuthError`. A Blueprint multicast delegate drives UI updates. The original menu appears only after Auth and the own-profile fetch reach Ready.

Registration validates ASCII username length 3–20, display name length 1–64, basic email syntax, the configured password minimum of 8, and matching confirmation. Auth remains authoritative for stricter password/email rules. Signup sends only `username` and `display_name` metadata. A pending confirmation response never opens the menu or invents a session. Duplicate signup responses are deliberately described conditionally to avoid asserting that an account was created.

All Auth/Profile HTTP lives in the subsystem/service layer. Profile reads use the current Auth access token and a UUID obtained from an Auth response. The response must contain exactly one matching own row. Integer parsing preserves PostgreSQL bigint precision. Level, XP, and coins have read-only Blueprint fields and no network mutation methods. No profile INSERT, UPDATE, DELETE, or economy RPC exists in this client foundation.

Refresh is serialized on the game thread. Access tokens nearing expiry refresh before profile reads. A profile 401 permits at most one refresh and retry, then clears the invalid session. Invalid refresh tokens clear local credentials; a transient network failure retains protected refresh data for retry. Generation checks discard callbacks after logout or cancellation. A persistence failure leaves the new session in memory only and is visible in the profile strip. A storage cleanup failure gates the account and prevents replacing it until cleanup succeeds.

Only refresh tokens are persisted. Windows uses current-user DPAPI and atomic ciphertext replacement in `Saved/Accounts/Session.dpapi`. Android uses a non-exportable Android Keystore key and AES/GCM ciphertext in private preferences. Unsupported platforms have no plaintext fallback. Access tokens and passwords are not persisted. Passwords exist only in transient UI/request memory; password boxes and completed request bodies are cleared. Credentials and full tokens are not logged or exposed to Blueprint.

`DefaultAccount.ini` is explicitly read as project configuration. Its HTTPS URL is quoted because Unreal treats unquoted `//` as an INI comment. Only a modern `sb_publishable_` key is accepted, and requests are pinned to the requested project URL. Existing packaging configuration already cooks `/Game/UI/V2`, so the existing Cormorant UI font can supply Azerbaijani glyphs without new font assets or café changes.

`GetAccountRole()` now reads the backend `get_my_role()` result. Ready requires successful own-profile, role, and progression reads. Missing backend membership resolves Player; a malformed or failed lookup keeps the menu gated. Neither an email address nor user-editable metadata grants admin access. No real admin account was created or altered, and no admin password is present in source/config. Future privileged actions require server authorization regardless of what the UI displays.

## Validation and limits

- Win64 Editor Development build succeeded. The installed newer-than-preferred MSVC toolchain and Engine FontFace deprecation emitted warnings; no toolchain/settings changes were made.
- Six targeted tests passed with zero test warnings/errors: four account unit suites, the existing main-menu test, and the rendered visual fixture. A subsequent visual check covers the final input contrast and target-size adjustments.
- Real Unreal HTTP login, wrong-password rejection, own-profile SELECT, encrypted persistence, refresh, fresh-process protected-store restore, and local logout passed. Remote sign-out is requested best-effort; its response/revocation was not independently asserted.
- Public signup was attempted against the actual backend. Reserved example/test domains returned `email_address_invalid`; a later attempt returned HTTP 429 `over_email_send_rate_limit`. Public registration/email delivery is **not certified** by these tests. Supabase reports email confirmation enabled. Test-domain restrictions and default SMTP limitations are described in [Supabase Auth error codes](https://supabase.com/docs/guides/auth/debugging/error-codes) and [SMTP setup](https://supabase.com/docs/guides/auth/auth-smtp).
- To verify authenticated flows despite signup restrictions, the opt-in harness created exactly one confirmed temporary Auth fixture with a locally generated bcrypt hash and an email identity. It used CLI operator access only for fixture DML; no service key or database password entered Unreal. The existing Auth trigger created its profile with level 1, XP 0, and coins 0. Cleanup verified zero matching Auth users/profiles and removed the isolated encrypted token slot. Global Auth settings and the profile schema were unchanged.
- Rendered 1280×720 screenshots were visually inspected for unauthenticated login, registration, loading, invalid login, Ready/profile/logout, restoring, restored Ready, and logout. Final style captures use explicitly simulated responses; the separate live reports establish HTTP behavior. Screenshot inspection does **not** certify keyboard/mouse interaction, Android touch/keyboard behavior, or an Android build. Those checks remain pending; do not label the whole UI PASS from automation alone.
- Changed tracked account files pass `git diff --check`. The whole working tree still reports the existing `Config/DefaultEditor.ini:6` blank line at EOF. That unrelated file was not repaired.
- The migration SHA256 remains `7CD7D41C723671A108F65D515157476069A53AFCC6D6D7DE9B02F9CC57392AC5`. No backend schema or economy grants changed.
- No files were staged and no Git commit was created. Existing unrelated dirty/untracked work was preserved.

Reports are under `Saved/AccountValidation/`: `Final/index.json`, `FinalVisual/index.json`, `Session-Report/index.json`, `RestoreLogout-Report/index.json`, `LiveSummary.json`, and `Screens/*.png`. They contain no passwords or token values. Temporary fixture credentials are generated in parent-process memory and passed through short-lived environment variables, never command arguments or config. The fixture helper's pinned bcrypt dependency is isolated under ignored `Saved/AccountValidation/Dependencies` and is not a game dependency.

To rerun local tests, use Unreal Automation `Dominonline.Account.Unit+Dominonline.MainMenu`. For rendered fixtures, run `Dominonline.Account.Visual` in a game viewport. Live tests require explicit ephemeral credentials; the harness supports `-Rendered -AllowFixtureSeed` and creates/deletes only its randomly identified temporary fixture. Use a separate owned inbox and configured SMTP for a real registration/confirmation delivery check; do not use the real admin account for testing.

## Next task

**LEVEL XP AWARD RULES + COIN ECONOMY FOUNDATION**: define server-authoritative reward rules and idempotent event verification before connecting gameplay awards. Keep direct client level/XP/coins UPDATE denied. Current backend and Unreal extension details are in [ADMIN_LEVEL_FOUNDATION.md](ADMIN_LEVEL_FOUNDATION.md).
