# DOMINONLINE isolated staging workflow

Pinned remote project: **dominonline-staging / hlqwjmijgnodkrzsabpm**.
Worker target: **dominonline-multiplayer-staging**, account **2626ba6ac36db4e82f6338fb8b4b56d3**.

This directory is separate from the root `supabase/` migration/link workflow. No command here runs `supabase link`, root `db push`, or production migrations. The explicit `--project-ref` on every database query overrides target selection; `--linked` selects the CLI's authenticated Management API transport, and does not execute a linking operation.

## Applied account contract

`supabase/migrations/20261019074000_master92_readonly_accounts.sql` was applied to the verified staging project on 2026-10-19. It refuses existing account tables/functions and verifies the four expected Auth rows before creating anything. Do not reapply it over an existing schema.

It creates four new zero-balance staging profiles, forced own-row RLS, and security-invoker `get_my_role()` / `get_my_progression()` RPCs. Roles are `player`; profile mutation, admin access, rewards and economy changes are unavailable. Level/XP/Coin constraints are deliberately fixed at 1/0/0 until a separately reviewed staging migration changes that policy. It imports no production profile, balance, account secret or reward writer.

The private `dominonline_staging_meta.migrations` table records the version and project reference. The authenticated CLI target, project inventory, four-user query, migration hash and post-state evidence are recorded under `Saved/Master9_2/`.

## Verify without touching the production link

Set `DOMINONLINE_SUPABASE_CLI` to an existing trusted Supabase CLI executable. Run from any directory:

```powershell
& 'C:/Program Files/nodejs/node.exe' '<PROJECT>/Backend/CloudflareMultiplayerPoC/staging/apply-accounts.mjs' --verify
```

`--inspect` performs the read-only inventory. `--apply` is only for the initial empty, verified staging database and now refuses this already-applied state. The runner accepts no target override. `verify.sql` exercises SQL-role/RLS rules in a rolled-back transaction; it is explicitly not evidence of real JWT sign-in.

## Completed private sign-in checks

All four real staging sign-ins have now passed. If a later preflight needs fresh reports because these are more than one hour old, run the following from the project root in a private PowerShell terminal:

```powershell
1..4 | ForEach-Object {
    & './tools/verify_master92_staging_login.ps1' -Player $_
}
```

Enter only the matching staging account email/password into the hidden local prompts. Do not paste them into chat, command arguments, files or logs. The helper pipes credentials in memory to the pinned verifier, validates JWT/JWKS/issuer/audience/role/expiry and provider user identity, reads the own profile/RPCs, checks foreign-profile isolation, refreshes, then logs out only the session it created and checks refresh-token rejection. It saves sanitized status under `Saved/Master9_2/LiveAuth-*/result.json` and does not save tokens or passwords.

The reports confirm ES256 signatures, expected issuer/audience/role/session claims, own-profile and RPC access, cross-account RLS, refresh, logout and refresh-token rejection. They also confirm that an already-issued one-hour access JWT remains valid until expiry after provider logout; the offline Worker verifier does not provide immediate session revocation. No synthetic login or admin impersonation substitutes for these real sign-ins.

## Cloudflare preflight: monitoring owner still required

The user confirmed in the official dashboard on 2026-10-19 that this account has Workers Free, a $0 monthly plan, 100,000 Worker requests/day, 10 ms Worker CPU/request, a 100-Worker limit and no payment method. This Workers-plan subset is PASS by direct user attestation. Do not upgrade the plan or add a payment method.

The account-specific read-only checks confirm two existing SQLite namespaces under `dominonline-secure-pilot`, so SQLite Durable Objects are available on this account. The staging config needs two new classes; the account has 2 of 100 Free-plan class slots in use now and would have 4 of 100 after staging, leaving 96 class slots.

Authenticated Wrangler identity confirms the supplied account and its `workers_scripts:write` (Workers Scripts Write) permission. Cloudflare documents that permission for Worker creation, version upload and deployment; SQLite classes are provisioned by a Worker's `new_sqlite_classes` deployment migration. This confirms the account's permission path without a write probe. The existing pilot and both namespaces remain unchanged. Do not deploy to test permissions.

The user reports that the official dashboard showed 0 DO requests, 0 GB-seconds, 0 B SQL storage and 0 SQL rows read/written for October 19, 2026. Compared with published Free allowances, these observations correspond to the full published daily allowance for those dimensions and 5 GB of total storage. They are observations, not proof of every quota, rate limit or future reservation. The authenticated GraphQL query returned empty arrays, which is recorded only as no analytics rows. No plan upgrade or payment method is needed or authorized.

In the verified account's Cloudflare dashboard:

1. In account `2626ba6ac36db4e82f6338fb8b4b56d3`, open **Notifications** and confirm whether a usage alert is available. Name the person responsible for reviewing usage and stopping staging, and provide the alert or manual monitoring interval, stop threshold and response. This is the remaining mandatory preflight item.
2. Keep the dated zero metrics documented as observed usage, not a guarantee of all quota headroom. No payment or plan change is part of this task.

`workers_dev=false`, preview URLs off and empty routes remain in the staging config. No Cloudflare staging Worker or namespace has been created. The local encrypted bindings bundle in `Saved/Master9_2/Secrets/staging-bindings.dpapi` contains only this staging allowlist, a fresh IP-hash key and `PILOT_ENABLED=false`. It is Windows-user bound, excluded from APK/source delivery and not uploaded.

After the named-owner monitoring arrangement is recorded, refresh authenticated remote and login evidence, rerun the mandatory preflight, and proceed only if every gate passes. Then deploy only the pinned staging Worker initially with no public ingress, verify independent namespace IDs, privately provision the new Worker's own secrets, and publish/activate only the reviewed staging route. Record the actual generated origin/version; do not pin a guessed endpoint into Unreal.

## Preservation and rollback

The root Supabase project link, production-associated project, pilot config/namespace bindings, Unreal provider defaults and production endpoint restrictions remain unchanged. No Android cook/package/sign/install was authorized.

For an account-contract incident, stop new staging admissions and revoke only the staging profile/RPC client grants through the pinned workflow. Preserve the four staging rows and migration stamp for diagnosis; no destructive schema rollback is part of this task. Cloudflare rollback must use a compatible verified staging version, never the pilot version. First-deployment failure requires disabled ingress/activation and a forward fix because there is no previous staging version.

See the root `MASTER_9_2_STAGING_INTEGRATION_REPORT.md` for current statuses, evidence and remaining user actions.
