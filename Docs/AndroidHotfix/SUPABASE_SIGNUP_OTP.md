# Android hotfix: Supabase email signup confirmation

## Status and owner action

The client signup-code screen, REST verification/resend requests and controlled
automation tests are implemented. No remote Supabase setting, email template,
database schema, RLS policy or existing user was changed. Live email delivery and
end-to-end signup remain pending the dashboard steps below and phone testing.

The original email opened `localhost:3000` because its confirmation link used the
project's redirect configuration. The app previously had no in-app code verify
request and instructed the user to follow that email link. This hotfix confirms
the email through an HTTPS POST inside the app; it does not open a browser or
require a public website. Supabase supports token-based email confirmation and
the `{{ .Token }}` template variable. [Email templates](https://supabase.com/docs/guides/auth/auth-email-templates)

## Exact dashboard configuration

Use the existing DOMINONLINE Supabase project (`cgrwidizrbruqaturueb`).

1. Open **Authentication → Sign In / Providers → Email** (the navigation may be
   labelled **Providers** in older Studio). Keep email/password signup enabled
   and **Confirm email** enabled. Do not enable unverified email sign-in.
2. Read **Email OTP length**, set it to **6**, and save. The app deliberately
   accepts exactly six ASCII digits, including a leading zero. Rendering
   `{{ .Token }}` alone does not select the number of digits. The current remote
   value was not available in this session and must be checked; do not assume a
   project's default. The management config field is `mailer_otp_length` and
   Supabase supports lengths from 6 through 10. [Auth configuration API](https://supabase.com/docs/reference/api/v1-update-auth-service-config),
   [Auth server configuration](https://github.com/supabase/auth/blob/master/internal/conf/configuration.go)
3. Read **Email OTP expiration** and retain the project's chosen security policy.
   The supplied email deliberately makes no fixed lifetime promise. The client
   does not invent an expiration clock; Supabase checks the token's actual age.
4. Open **Authentication → Email Templates → Confirm signup**.
5. Set the subject to **DOMINONLINE — E-poçt təsdiq kodunuz**.
6. Replace that template's HTML body with
   [confirm_signup_az.html](confirm_signup_az.html), including the literal
   `{{ .Token }}` placeholder. Save. Use **Confirm signup**, rather than the
   passwordless **Magic Link or OTP** template. Do not retain a
   `{{ .ConfirmationURL }}`, `{{ .SiteURL }}` or localhost link in this signup
   template. [Template variables and hosted editor](https://supabase.com/docs/guides/auth/auth-email-templates)
7. Request a fresh signup confirmation after saving. Check that the actual
   delivered message contains six digits, then verify them in the app. An older
   email sent before the template change can still contain the old link.

Existing Site URL and redirect allow-list settings are not required by this
specific POST confirmation flow and were not changed. Mail provider settings,
SMTP delivery restrictions, project rate limits and CAPTCHA policies still
apply. If the project's current SMTP policy restricts recipients, test with an
allowed owner-controlled address; the client cannot override that policy.

## Client contract and identity preservation

Registration uses the original `POST /auth/v1/signup`, email/password and existing
`username`/`display_name` metadata. A user response without a session enters the
OTP screen. The app holds the email only in memory; no password, entered OTP or
signup UUID is added to disk storage.

Verification calls `POST /auth/v1/verify` with `email`, `token` and
`type: "signup"`. Resend calls `POST /auth/v1/resend` with `email` and
`type: "signup"`. No second signup or passwordless `/otp` request is sent by
resend. The REST contract and Auth server still explicitly support the narrow
signup confirmation type. Modern JavaScript examples also show broader
`type: "email"`; that can verify either signup or magic-link tokens, so this
password-based registration uses the signup-only REST variant.
[Auth REST contract](https://supabase.github.io/auth/),
[Verification implementation](https://github.com/supabase/auth/blob/master/internal/api/verify.go),
[Resend documentation](https://supabase.com/docs/reference/javascript/auth-resend)

The verified session passes through the existing own-profile, role and level
reads. UUIDs come from the authenticated response, never from a UI-chosen value.
The existing server profile trigger and linked records remain responsible for
profile creation. This hotfix introduces no profile writes or economy grants.

Resend reserves a 60-second elapsed-time cooldown before sending, serializes
requests and honors a longer numeric HTTP `Retry-After` for 429 responses. A
one-second UI timer exists only while a visible verification screen has an
active cooldown; it displays remaining time and performs no HTTP polling.
The backend remains authoritative if it requires a longer wait.

Back navigation invalidates outstanding callbacks and removes the pending email.
Invalid/expired/network failures keep the user on the verification screen.
Supabase uses `otp_expired` for both an incorrect and an expired code; the app
truthfully says **Kod düzgün deyil və ya vaxtı bitib**, rather than guessing the
cause from raw backend error text.
[Verification error handling](https://github.com/supabase/auth/blob/master/internal/api/verify.go)

Confirmed-user password login, refresh-token rotation and logout continue through
the existing flows. Android refresh tokens still use the existing Keystore-backed
protected store; Windows uses the existing DPAPI store. OTP values, passwords,
access tokens and refresh tokens are not logged by this flow. On restart, a
verified session restores by refresh. An unfinished signup is resumed by entering
the existing email/password: `email_not_confirmed` opens verification and permits
resend for that account without creating another user.

## Keyboard and portrait behavior

Authentication, verification, profile actions and authenticated password change
use SafeZone, viewport/DPI-constrained card widths and a vertical ScrollBox instead
of a fixed 1280×720 design scaled into portrait. Password fields have independent
show/hide controls and are masked again on submission/navigation. Portrait uses a
compact account summary; its HESAB action opens the scrollable profile screen.
The desktop profile actions remain in the existing top-right panel.

UE 5.8's installed `GameActivity.java.template` reports the keyboard rectangle;
`Launch/Private/Android/AndroidJNI.cpp:1175` broadcasts
`OnVirtualKeyboardShown(FPlatformRect)` on the game thread. The widget subscribes
to shown/hidden and viewport-resized delegates, converts the covered region to
UMG units, shrinks the scrollable area and scrolls the focused field into view.
An already-resized viewport produces zero additional overlap, avoiding a double
keyboard inset. Focus navigation inside the ScrollBox scrolls automatically.
The delegates and timer are removed when the widget is destroyed. There is no
new widget Tick or per-frame orientation/keyboard allocation.

Desktop captures and simulated keyboard rectangles can verify UMG layout and
scrolling only. Actual Android keyboard appearance, OEM/IME behavior, focus after
show/hide and runtime orientation while a keyboard is open remain phone checks.
Floating keyboards that do not report a covered region may require manual scroll.

## Automated coverage and phone checklist

The added offline tests are:

- `Dominonline.Account.Unit.SignupOtpProtocol`
- `Dominonline.Account.Unit.SignupOtpFlow`
- `Dominonline.Account.Unit.SignupOtpRecovery`

They use mock HTTP and memory storage, never real test accounts or real emails.
They cover new registration, six-digit validation/paste-compatible leading zero,
verification success, invalid and expired errors, resend serialization/cooldown,
429 Retry-After, an already-confirmed signup response followed by password login,
original profile UUID, refresh restoration, logout/login, network loss and
discarded late callbacks after Back. Actual execution results are recorded in the
root `ANDROID_HOTFIX_SPRINT_REPORT.md` after the build/test run.

After the owner saves the dashboard settings and installs the hotfix APK:

1. Register an owner-controlled address and inspect the fresh six-digit email.
2. Paste its code; verify successful entry to the main menu and original profile.
3. Enter an incorrect code, then an expired/old code; check recoverable messages.
4. Resend after cooldown; verify the newest code, rate-limit feedback and Back.
5. Log in with an existing confirmed user; confirm no new identity/profile appears.
6. Restart after verification; check restored session, then logout/login.
7. Interrupt the network during verify/resend, reconnect and retry.
8. On 9:16 and a taller phone, focus every email/password/confirmation/code field,
   scroll to actions and validation text, toggle password visibility and dismiss
   the keyboard. Check navigation-bar/notch safe areas and unchanged Windows UI.

No live Supabase or physical Android result is claimed by the mock tests.
