# Dominonline account and profile foundation

## XP rules and coin economy extension — 8 October 2026

Migration `migrations/20261008122058_reward_coin_economy_foundation.sql` is applied to the same linked project. It adds backend-controlled XP/coin rules, append-only coin audit, durable mutually exclusive match rewards, trusted registration/apply functions and own-event claim RPCs. Normal VS computer = 1 coin + 5 XP; future verified ad alternative = 10 coins total. Production ads are disabled. The existing account migrations were preserved. See [ECONOMY_FOUNDATION.md](../ECONOMY_FOUNDATION.md) for exact files, 61 database checks, Unreal/live validation, and the pending trusted-match/ad-provider integration boundary.

Post-deployment verification uses `verify_rewards.sql` and `tests/rewards.sql`. `preflight_rewards.sql` is only for a fresh deployment and deliberately rejects existing reward objects. `tests/test_unreal_rewards_live.ps1 -AllowFixtureSeed` runs one isolated normal-reward fixture and guarded cleanup. It never enables the production ad path.

## Admin and progression extension — 8 October 2026

Migration `migrations/20261008040009_admin_role_progression_foundation.sql` is applied to the same linked project. The previous profile migration is unchanged. The new backend provides own-role and own-progression RPCs, backend-controlled role/level tables, an append-only XP audit, and a private service/backend-only atomic XP function. No gameplay XP or coin reward is connected. See [ADMIN_LEVEL_FOUNDATION.md](../ADMIN_LEVEL_FOUNDATION.md) for the current complete contract and validation evidence. The sections below retain the initial profile milestone history.

Remote verification:

```powershell
npx.cmd --yes supabase@2.120.0 db query --linked --file .\supabase\verify_admin_progression.sql
npx.cmd --yes supabase@2.120.0 db query --linked --file .\supabase\tests\admin_progression.sql
```

The test file creates randomized rollback-only Auth fixtures and checks actual `anon`, `authenticated`, and `service_role` database permissions. The preflight file is for a fresh deployment; it deliberately rejects already-deployed objects.

The intended initial admin account did not exist at deployment. Create/sign in to that account normally with valid username metadata, then run `supabase/provision_initial_admin.sql` through the trusted CLI or SQL Editor. It resolves one Auth UUID server-side, requires an existing profile, and assigns that UUID. No password belongs in SQL or Unreal. Membership is not inferred from email at runtime.

Prepared on 8 October 2026 (Asia/Baku) for the existing project
`cgrwidizrbruqaturueb`, https://cgrwidizrbruqaturueb.supabase.co (Singapore).
This directory contains backend configuration, one migration, and validation
scripts. No Unreal code, UI, gameplay, rewards, or assets are part of this change.

## Current deployment and validation status

- Migration: `migrations/20261007215807_auth_profile_foundation.sql`, generated
  with Supabase CLI 2.120.0. The CLI generates migration timestamps in UTC.
- **Applied remotely on 8 October 2026 (Asia/Baku)** using CLI 2.120.0 and
  `db push --linked --skip-vault`. The migration was applied unchanged; its
  SHA-256 remains `7CD7D41C723671A108F65D515157476069A53AFCC6D6D7DE9B02F9CC57392AC5`.
- Saved CLI authentication was verified, and this exact Unreal checkout is
  linked to `cgrwidizrbruqaturueb`. No new cloud project was created and no
  hosted Auth configuration was pushed.
- Remote preflight passed with zero existing Auth accounts and no conflicting
  profile table/private schema. The dry run listed only this migration.
  After application, local and remote migration history both show
  `20261007215807`.
- **54 local checks passed** with PGlite 0.5.8 / PostgreSQL 18.3. Managed Auth
  objects and database roles were simulated. The real migration, constraints,
  trigger functions, RLS, grants, and verification SQL were executed. All test
  rows and temporary helper objects were rolled back.
- **Hosted verification passed on PostgreSQL 17.11.** Catalog/grant checks and
  the complete rollback-only behavior suite passed: own-profile SELECT,
  display-name-only UPDATE, denial of level/XP/coins updates, automatic profile
  creation on Auth INSERT, invalid metadata rejection, case-insensitive
  username uniqueness, timestamp handling, and cascade deletion. Post-test
  counts were zero Auth accounts and zero profiles; no fixtures remained.
- Hosted Supabase forbids this administrator from SET ROLE to
  `supabase_auth_admin`. Only the test harness was adapted to use the current
  administrator for Auth fixture INSERT/DELETE when that role is unavailable.
  All client-access assertions still run as `authenticated` or `anon`.
- Security advisors returned two WARN notices for the existing
  `public.rls_auto_enable()` function being executable by `anon` and
  `authenticated`. Inspection confirmed it returns `event_trigger`, belongs
  to enabled event trigger `ensure_rls`, and has `search_path=pg_catalog`.
  This migration does not create/change that function; its grants were left
  unchanged. No advisor warning concerned the new private profile functions.
  Remediation references:
  [anon EXECUTE warning](https://supabase.com/docs/guides/database/database-linter?lint=0028_anon_security_definer_function_executable),
  [authenticated EXECUTE warning](https://supabase.com/docs/guides/database/database-linter?lint=0029_authenticated_security_definer_function_executable).
- Performance advisors completed with **No issues found**. The first concurrent
  performance invocation stalled during connection initialization; it was
  cancelled and a separate invocation completed successfully.
- Actual GoTrue HTTP signup/login and PostgREST requests remain integration
  checks for the next Unreal account subsystem task. The remote behavior suite
  verifies database roles and the real Auth-row trigger, not HTTP sessions.
- All backend files remain untracked/unstaged. No Git commit was created.

## Schema and security contract

`public.profiles` contains only:

| Field | Type / default | Client behavior |
| --- | --- | --- |
| `id` | UUID PK, FK to `auth.users(id)`, cascade delete | Own UUID from Auth; cannot edit |
| `username` | Non-null text | ASCII letters/digits/underscore, 3–20 characters; cannot edit |
| `display_name` | Non-null text | Own row only; may update, 1–64 characters and not all spaces |
| `level` | Integer, default 1, minimum 1 | Read own value; cannot update |
| `xp` | Bigint, default 0, minimum 0 | Read own value; cannot update |
| `coins` | Bigint, default 0, minimum 0 | Read own value; cannot update |
| `created_at` | Timestamptz, default `now()` | Read only |
| `updated_at` | Timestamptz, default `now()` | Trigger-maintained using `clock_timestamp()` |

The `profiles_username_format` CHECK enforces ASCII syntax in the database.
`profiles_username_case_insensitive_key` is a unique index on
`lower(username COLLATE "C")`: `Player_1` and `player_1` conflict regardless of
the database's locale. The index also arbitrates concurrent registrations;
client validation and a preliminary availability lookup cannot replace it.

RLS policies `profiles_select_own` and `profiles_update_own_display_name` target
`authenticated`, comparing `id` with `(select auth.uid())`. UPDATE has both
`USING` and `WITH CHECK`. Table-wide client privileges are revoked, then only
SELECT and column-level UPDATE on `display_name` are granted. RLS alone does
not restrict which columns can be changed. No ordinary client INSERT/DELETE
grant or policy exists, and `anon` has no profile access.

`dominonline_private.create_profile_for_auth_user()` is a `postgres`-owned
SECURITY DEFINER trigger function with an empty `search_path`, qualified object
references, and a guard restricting it to INSERT on `auth.users`. It uses
`NEW.id`, whitelists validated name fields, and ignores identity/economy
metadata. `dominonline_auth_user_profile_created` runs it after Auth INSERT.
Invalid/missing username or a duplicate aborts the account-creation transaction.
It does not catch errors and leave an orphaned account.

`dominonline_private.set_profile_updated_at()` is SECURITY INVOKER with an
empty `search_path`; `dominonline_profiles_updated_at` runs before UPDATE.
Both functions are in an unexposed schema, with client schema access and
EXECUTE revoked. They are not public RPC endpoints. The signup function uses
the trigger's Auth row instead of `auth.uid()`, because signup precedes a user
session. User metadata is editable input and is never an authorization source.

The trusted backend role has profile CRUD privileges. Its credentials must
stay server-side. No coin/XP reward RPC, Edge Function, inventory, gift,
tournament, or transaction table has been implemented. Later tables can
reference `profiles.id`; economy operations should derive identity from a
verified session and validate rewards on the server, with transaction and
idempotency protections. Never accept a client-selected balance or XP award.

Existing Auth accounts are **not backfilled**. Review the preflight account
count; if accounts already exist, prepare a separate backfill with valid,
unique usernames. Do not silently invent or rename players. Updating Auth
metadata later does not synchronize profile fields; edit the permitted profile
column instead.

## Deployment commands and verification

This checkout is already deployed and linked. The initial deployment commands
below are retained for reproducibility. Running preflight again on the deployed
schema intentionally rejects the existing table/schema; do not rewrite migration
history or reapply this migration to work around that guard.

Run these commands in PowerShell. `npx.cmd --yes` approves the pinned CLI
package download; it does not provide a Supabase credential. Complete CLI
login through its secure flow; do not paste access tokens or passwords into
tracked files, command arguments, or chat.

```powershell
Set-Location -LiteralPath 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'
npx.cmd --yes supabase@2.120.0 login
npx.cmd --yes supabase@2.120.0 link --project-ref cgrwidizrbruqaturueb

$taskLinkedRef = (Get-Content -LiteralPath '.\supabase\.temp\project-ref' -Raw).Trim()
if ($taskLinkedRef -ne 'cgrwidizrbruqaturueb') { throw 'Wrong Supabase project link; stop.' }

npx.cmd --yes supabase@2.120.0 migration list --linked
npx.cmd --yes supabase@2.120.0 db query --linked --file .\supabase\preflight_profile_foundation.sql
npx.cmd --yes supabase@2.120.0 db push --linked --skip-vault --dry-run
```

Stop if a command fails. Inspect the SQL and confirm that the dry run lists
only the expected foundation migration. If history contains remote-only
migrations, reconcile that history first instead of using `--include-all` or
repairing it blindly. The preflight rejects an existing `public.profiles` table
or `dominonline_private` schema. If its account count is nonzero, review the
backfill requirement before proceeding.

The migration was applied with:

```powershell
npx.cmd --yes supabase@2.120.0 db push --linked --skip-vault
```

`--skip-vault` limits this task to migrations without updating Vault secrets.
Do not run `config push`: the generated config is local configuration, not an
instruction to change the hosted Auth/API settings.

Then verify history, schema, behavior, and advisors:

```powershell
npx.cmd --yes supabase@2.120.0 migration list --linked
npx.cmd --yes supabase@2.120.0 db query --linked --file .\supabase\verify_profile_foundation.sql
npx.cmd --yes supabase@2.120.0 db query --linked --file .\supabase\tests\profile_foundation.sql
npx.cmd --yes supabase@2.120.0 db advisors --linked --type security
npx.cmd --yes supabase@2.120.0 db advisors --linked --type performance
```

Run the behavior file as a privileged administrator that can SET ROLE to
`authenticated`, `anon`, and `service_role`, using one connection/batch. For
Auth fixture operations it uses `supabase_auth_admin` when SET ROLE is allowed;
otherwise it uses the administrator's existing Auth INSERT/DELETE permissions.
No client-role assertion uses an administrator fallback. PostgreSQL 16+ is
required for the `pg_has_role(..., 'SET')` compatibility check.
It inserts only randomly named synthetic users with reserved
`.invalid` emails and finishes with ROLLBACK. It never creates an Auth session
or sends email. With psql, use `-v ON_ERROR_STOP=1 --file` and a securely supplied
connection; if any assertion fails, roll back/disconnect and inspect the error.
The catalog script returns schema/grant details and asserts core protections;
its orphan-account count should be zero after any required backfill. Perform
an actual Auth HTTP signup/login/profile check during Unreal integration.

## Reproduce local database validation without Docker

Node.js and npm are required. Install the pinned embedded PostgreSQL dependency
in a temporary directory, outside the Unreal repository:

```powershell
Set-Location -LiteralPath 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'
$taskTestDir = Join-Path $env:TEMP 'dominonline-supabase-foundation-validation'
New-Item -ItemType Directory -Path $taskTestDir -Force | Out-Null
npm.cmd install --prefix $taskTestDir --save-exact --ignore-scripts --no-audit --no-fund @electric-sql/pglite@0.5.8
node .\supabase\tests\run-local-profile-foundation.cjs $taskTestDir
```

The runner deliberately models broad default grants to check that the migration
revokes them. This validates PostgreSQL behavior, not hosted Supabase Auth,
PostgREST configuration, or your remote PostgreSQL version. The ten requested
checks are numbered in `tests/profile_foundation.sql`; additional checks cover
metadata injection, field types, profile privacy, cosmetic updates, trigger
access, absent UUID claims, timestamp protection, server writes, and cascade
deletion. No project dependency files are needed for this local runner.

## Next Unreal Register/Login integration

After remote application and validation, implement an Unreal HTTP account
subsystem against the project URL, using only its publishable key (legacy
`anon` is acceptable for compatibility). Keep user tokens in protected session
storage, attach them only to HTTPS requests, and redact authorization headers,
passwords, and token response bodies from logs.

Registration sends `POST /auth/v1/signup`, `apikey: <publishable-key>`,
`Content-Type: application/json`, and this body, with runtime input values:

```json
{
  "email": "<user-entered-email>",
  "password": "<user-entered-password>",
  "data": {
    "username": "Player_123",
    "display_name": "Player"
  }
}
```

The names are input, not trusted claims. `display_name` may be omitted or null
at signup and then defaults to username. Invalid, oversized, or blank names
are rejected by the database. Never send a profile UUID, level, XP, or balance
as profile-creation instructions. Password/email remain managed by Auth and
are never copied into `public.profiles`. Do not manually insert a profile.

Login sends `POST /auth/v1/token?grant_type=password` with email/password and
the same API key/content type. Handle the project's actual email-confirmation
setting: signup may return no session until email confirmation. Implement
refresh via `/auth/v1/token?grant_type=refresh_token`, expiry handling, and
logout/session cleanup before connecting a login UI.

With an authenticated user access token, read
`GET /rest/v1/profiles?select=id,username,display_name,level,xp,coins,created_at,updated_at&id=eq.<authenticated-user-id>`
with `apikey` and `Authorization: Bearer <user-access-token>`. A later cosmetic
update uses PATCH on the same own-id filter and only `{"display_name":"..."}`.
The API key alone never identifies a user; RLS derives identity from the user
access token. Treat bigint XP/coins as 64-bit values in C++.

Strict signup requires username metadata, so enabling OAuth, anonymous sign-in,
phone, or other flows that omit it requires a separately designed onboarding
flow. Supabase may surface a failed signup trigger as a generic Auth database
error; handle that gracefully and inspect server errors without exposing secrets.
No username-availability endpoint or public profile lookup was added.

Official references: [User management and Auth signup triggers](https://supabase.com/docs/guides/auth/managing-user-data),
[column-level security](https://supabase.com/docs/guides/database/postgres/column-level-security),
[row-level security](https://supabase.com/docs/guides/database/postgres/row-level-security),
[password-based Auth](https://supabase.com/docs/guides/auth/passwords),
[PGlite](https://pglite.dev/docs/).

## Files created in this checkout

- `supabase/.gitignore`
- `supabase/config.toml` (CLI-generated local configuration)
- `supabase/migrations/20261007215807_auth_profile_foundation.sql`
- `supabase/preflight_profile_foundation.sql`
- `supabase/verify_profile_foundation.sql`
- `supabase/tests/profile_foundation.sql`
- `supabase/tests/run-local-profile-foundation.cjs`
- `supabase/README.md`

This remote application task changed only `supabase/README.md` and
`supabase/tests/profile_foundation.sql`; the migration was not rewritten.
The CLI generated/refreshed these ignored files in `supabase/.temp/`:
`cli-latest`, `gotrue-version`, `linked-project.json`, `pooler-url`,
`postgres-version`, `project-ref`, `rest-version`, `storage-migration`, and
`storage-version`. Cache contents and credentials were not printed or staged.
No secret was added to Unreal source. Temporary npm/PGlite files and the CLI's
npm cache are outside the Unreal repository. Existing unrelated working-tree
changes were preserved; nothing was staged and no Git commit was created.
