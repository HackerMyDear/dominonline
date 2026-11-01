# DOMINONLINE Google Sign-In Android Integration Report

Date: 2026-10-12 (Asia/Baku)

Project: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline`

Engine: Unreal Engine 5.8.3

Target: Android ARM64

Backend: Supabase Auth + PostgreSQL

Verified Git HEAD: `86e9d8d61a5cb13744fddf5e84e7f16f3dd25821`

## Result

The source integration is complete. DOMINONLINE now exposes `Google ilə davam et`
on the existing login screen and uses Supabase browser OAuth with S256 PKCE. A
successful code exchange enters the existing Supabase session, profile, role,
progression, inventory and logout paths. Password login, registration and the
six-digit email OTP flow remain present.

The implementation is ready for the required dashboard configuration and the
next explicitly requested Android package. End-to-end Android behavior is
**PENDING PHYSICAL DEVICE VALIDATION**. This sprint did not build, cook, package,
sign, archive or deploy Android output.

## Selected architecture

The selected path is Supabase OAuth in the external system browser with the
authorization-code PKCE flow. It uses no embedded WebView, Firebase, native
Google SDK, Gradle dependency or second user database.

The flow is:

1. Generate independent 256-bit state and PKCE verifier values.
2. Derive the S256 challenge with OpenSSL SHA-256.
3. Encrypt the state, verifier and ten-minute expiry locally.
4. Open Supabase `/auth/v1/authorize?provider=google` in the system browser.
5. Return through `com.yourcompany.dominonline.auth://oauth/callback/<state>`.
6. Require an exact scheme, host, callback path and state match.
7. Consume the stored flow before exchanging the single-use authorization code.
8. Exchange through `/auth/v1/token?grant_type=pkce`.
9. Feed the returned Supabase session into the existing profile/role/progression
   gates and existing encrypted refresh-token persistence.

This is the smallest integration supported by the current native C++ account
architecture. A Google Android OAuth client and certificate SHA-1/SHA-256 are
not inputs to this browser/Supabase Web-client flow.

## Google Cloud Console requirements

The owner must verify these settings before the final APK is requested:

- Keep the credential used in Supabase as an OAuth 2.0 **Web application**
  client.
- Its authorized redirect URI must include exactly
  `https://cgrwidizrbruqaturueb.supabase.co/auth/v1/callback`.
- Complete the OAuth consent screen. If publishing status is Testing, add every
  phone-test Google account as a test user.
- Keep the Web client secret only in Google Cloud/Supabase. No Google client
  secret was added to the project or Android application.
- No Android client ID or signing-certificate fingerprint is required by the
  selected browser flow. Those become relevant only if a later sprint replaces
  this design with native Google Identity.

## Supabase Dashboard requirements

The provider being enabled is necessary but does not complete the setup. Before
device testing, the owner must:

1. In Authentication > URL Configuration, add
   `com.yourcompany.dominonline.auth://oauth/callback/**` to Redirect URLs.
2. In Authentication > Providers > Google, verify the Web client ID and secret.
3. Disable **Skip nonce checks**. The selected supported OAuth/PKCE flow does not
   require weakening nonce verification.
4. Apply
   `supabase/migrations/20261011181500_google_oauth_profile_contract.sql` to the
   same Supabase project, then run the normal hosted migration/advisor checks.
5. Do not add `localhost:3000` and do not put a service-role key in client config.

The project still points to Supabase project ref `cgrwidizrbruqaturueb`. The
existing `sb_publishable_...` client key remains a client-safe publishable key;
its full value is intentionally omitted from this report. No dashboard setting
was changed automatically.

## Android callback integration

The Android application ID remains `com.YourCompany.Dominonline`, as recorded in
the existing generated Android manifest. The callback uses the separate,
lowercase app-specific URI scheme
`com.yourcompany.dominonline.auth://oauth/callback/<state>`.

`DominonlineAccount_Android.xml` contributes a BROWSABLE/DEFAULT VIEW intent
filter to Unreal's `com.epicgames.unreal.GameActivity`, restricted to:

- scheme: `com.yourcompany.dominonline.auth`
- host: `oauth`
- path prefix: `/callback/`

`android.BroadcastIntentData=1` routes both cold-start intent data and
`onNewIntent` data through UE 5.8.3's
`FCoreDelegates::OnActivatedByProtocol`. Static engine-source inspection
confirmed the cold-start and resumed-activity paths. The UPL XML parses and is
registered through `AdditionalPropertiesForReceipt`. A fresh packaged manifest
was deliberately not generated in this sprint.

A custom scheme can be claimed by another installed application. The exact
state path, S256 PKCE, short expiry and consume-before-exchange design prevents
that application from redeeming the intercepted code, but it cannot prevent a
denial-of-service interception. A verified HTTPS App Link would remove that
receiver-identity limitation if the project later owns a suitable public domain.

## Session, profile and security behavior

- Android refresh tokens continue to use AES/GCM with a non-exportable Android
  Keystore key.
- OAuth state and verifier use a separate SharedPreferences namespace and are
  encrypted with AES/GCM before persistence.
- Windows validation uses DPAPI for both protected stores.
- The verifier is never included in the authorization URL and is erased from
  memory after use where Unreal string ownership permits.
- Callbacks reject wrong state, duplicate query keys, malformed codes, multiple
  query/fragment separators and authorization codes in URL fragments.
- Query or fragment `access_denied` is handled as cancellation with a sanitized
  Azerbaijani message.
- Repeated taps and duplicate callbacks cannot start a second exchange.
- Network/provider payloads and tokens are not shown in UI or written by this
  implementation to logs.
- Returning sessions reuse existing refresh, profile, role, progression and
  inventory handling. Logout clears the pending OAuth flow and local session.
- The application does not merge accounts by email. Provider identity/linking
  remains governed by Supabase Auth.

The new migration preserves strict password-signup metadata validation while
allowing first-time Google identities. It creates one profile from the
authenticated `auth.users.id`, derives a stable collision-free 20-character
fallback username from that UUID, accepts a bounded Google display name when
available, and leaves level, XP and coins at server defaults. Existing RLS and
client grants are unchanged. The migration is source-only and has not been
deployed to hosted Supabase.

## Login UI

The login form retains email/password fields, registration and OTP. Google is
shown only on the login view. The white button uses the official multicolor
Google Android/Web mark at 80x80 source resolution, displayed at 32x32, with
the Azerbaijani caption `Google ilə davam et`. The action disables while the
state machine is busy and displays launch/exchange, success, cancellation,
network and provider-safe status text.

Rendered Windows D3D11 evidence:

- `Saved/AndroidTestBuild/Hotfix/Screens/01_Login_Portrait_540x960.png`
- `Saved/AndroidTestBuild/Hotfix/Screens/02_Registration_Portrait_540x960.png`
- `Saved/AndroidTestBuild/Hotfix/Screens/06_OTP_Portrait_540x960.png`

The inspected login image shows the button and official mark without overlap;
the registration and OTP views keep Google hidden. These are Windows renders at
mobile dimensions, not Android screenshots.

## Exact source/content inventory

Created for this sprint:

- `ArtSource/UI/Google/T_GoogleG_Official.png`
- `Content/UI/V2/Auth/T_GoogleG_Official.uasset`
- `supabase/migrations/20261011181500_google_oauth_profile_contract.sql`
- `supabase/tests/google_oauth_profile.sql`
- `supabase/tests/run-local-google-oauth-profile.cjs`
- `GOOGLE_SIGNIN_ANDROID_REPORT.md`

Modified for this sprint:

- `Config/DefaultAccount.ini`
- `Source/Dominonline/Dominonline.Build.cs`
- `Source/Dominonline/DominonlineAccount_Android.xml`
- `Source/Dominonline/DominonlineAccountServices.h`
- `Source/Dominonline/DominonlineAccountServices.cpp`
- `Source/Dominonline/DominonlineAccountSubsystem.h`
- `Source/Dominonline/DominonlineAccountSubsystem.cpp`
- `Source/Dominonline/DominonlineAccountTypes.h`
- `Source/Dominonline/DominonlineAccountTypes.cpp`
- `Source/Dominonline/DominonlineAccountWidget.h`
- `Source/Dominonline/DominonlineAccountWidget.cpp`
- `Source/Dominonline/DominonlineAccountTest.cpp`
- `ROADMAP.md`

The following pre-existing untracked Android-hotfix files were extended in
place, without replacing their earlier work:

- `Config/Android/AndroidEngine.ini`
- `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp`

Ignored evidence and reproducibility helpers are under `Saved/GoogleSignin/`,
including the preflight/final hash records, import script, official branding
download, PGlite dependency sandbox and Unreal report exports.

## Validation results

| Validation | Final result | Evidence |
| --- | --- | --- |
| Win64 Development Game | PASS, exit 0 | Final UBT build, `Dominonline.exe` |
| Win64 Development Editor | PASS, exit 0 | Final UBT build, `UnrealEditor-Dominonline.dll` |
| Offline Unreal regression | 120 PASS, 0 failed, 0 warnings | `Saved/GoogleSignin/RegressionReport2/index.json` |
| Focused account/session/PKCE tests | 11 PASS, 0 failed, 0 warnings | `Saved/GoogleSignin/AccountUnitReport/index.json` |
| Rendered portrait UI/orientation fixture | 1 PASS, 0 failed, 0 warnings | `Saved/GoogleSignin/AndroidHotfixVisualReport2/index.json` |
| Local Google profile SQL contract | 5 PASS | PGlite 0.5.8 runner output |
| UE platform SDK validation | Android VALID, NDK r27c | UE 5.8.3 `ValidatePlatforms` output |
| Android callback/plugin dependencies | PASS, static inspection | UPL XML, Build.cs, engine Java/C++ routing |
| Sprint-scoped whitespace checks | PASS, exit 0 | tracked task diff plus untracked task text scan |
| Whole-tree `git diff --check` | Expected pre-existing warning only | `Config/DefaultEditor.ini:6: new blank line at EOF` |
| Protected assets | PASS, 647/647 identical | `Saved/GoogleSignin/preflight-final-comparison.json` |
| Existing Saved APK/AAB/OBB artifacts | PASS, 13/13 identical; none added | same comparison record |
| Git staging | PASS, zero staged paths | same comparison record |

The broad regression originally exposed an integration defect: the shared
email/password configuration guard had been made dependent on Google-only test
services. The guard was separated, `Gift.Unit` was rerun successfully, and the
full final 120-test suite then passed. Earlier development attempts also found
and corrected a platform SHA-256 assertion by switching PKCE hashing to Unreal's
OpenSSL dependency. An initial parallel Game build hit host memory pressure;
the final Game and Editor builds passed with one compile action.

Live Supabase tests were not used as final regression evidence because this
environment has no authorized live-test credentials. No raw token or secret was
required for the offline tests.

## Preservation and Git state

The final preservation comparison confirms:

- HEAD stayed at `86e9d8d61a5cb13744fddf5e84e7f16f3dd25821`.
- All 647 files under `Content/Art/V2`, `Content/Maps` and
  `ArtSource/Blender` match their preflight SHA-256 hashes.
- All 13 package artifacts recorded under `Saved` match their preflight hashes;
  no APK, AAB or OBB was added there.
- No file is staged and no commit was created.

The complete tree remains intentionally dirty from prior work. At final capture
it contains 41 tracked modifications and 1070 untracked paths. This report's
inventory identifies the Google sprint's owned/touched subset; unrelated files
were not reset, restored, cleaned or overwritten.

## Remaining blockers and final APK readiness

Source readiness is complete. Before a final Android APK can be meaningfully
tested, the owner must apply the migration, add the Supabase redirect wildcard,
verify the Google Web client redirect/consent-screen state, and disable Skip
nonce checks. The next APK build should then verify the generated merged
manifest contains the intent filter and should perform one real phone round trip
for success, cancellation, process recreation, cold start, returning user,
first-time user, logout/restart and account/profile/inventory restoration.

Android packaging, signing, installation, browser handoff, intent delivery,
Keystore behavior, network behavior and real Google/Supabase authorization are
all **PENDING PHYSICAL DEVICE VALIDATION**. No claim of Android operational or
performance success is made here.

## Primary references

- Supabase Google Auth: `https://supabase.com/docs/guides/auth/social-login/auth-google`
- Supabase PKCE: `https://supabase.com/docs/guides/auth/sessions/pkce-flow`
- Supabase redirect URLs: `https://supabase.com/docs/guides/auth/redirect-urls`
- Google Identity branding: `https://developers.google.com/identity/branding-guidelines`
