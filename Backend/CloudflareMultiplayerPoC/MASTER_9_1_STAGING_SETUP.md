# MASTER 9.1 — isolated staging setup

Date: 2026-10-19, Asia/Baku. **BLOCKED — setup inputs and live security acceptance are incomplete.** The user has already authorized isolated Cloudflare staging deployment. These instructions do not execute it. Android build/install requires separate approval.

## Verified inventory

- Cloudflare account: `2626ba6ac36db4e82f6338fb8b4b56d3`; authenticated metadata access succeeded. The staging config now pins this verified account.
- Existing account subdomain: `poslandika.workers.dev`, confirmed by the Cloudflare API. This is an account subdomain, not a deployed staging origin.
- Planned Worker name, already present in the project: `dominonline-multiplayer-staging`. The account's script inventory contains only `dominonline-secure-pilot`. Staging does not exist yet.
- The two existing SQLite Durable Object namespaces belong to `dominonline-secure-pilot`. The staging bindings have no `script_name`, `environment`, or existing namespace ID, so they plan independent storage.
- Existing Supabase project: `cgrwidizrbruqaturueb`, used by DefaultAccount.ini, the linked CLI project and the pilot. **Do not reuse it for staging.** No separate staging provider is configured locally. Whether another staging project already exists in the Supabase dashboard is **NOT TESTED**.

Evidence: `Saved/Master9_1/resource-inventory.json`. No account password, access token, service-role key or private signing key is needed in chat.

## 1. Create or identify one isolated Supabase project

1. Open the [Supabase dashboard](https://supabase.com/dashboard), choose the appropriate organization, and inspect its project list. If there is no dedicated isolated DOMINONLINE staging project, choose **New project** and give it a clear staging name. Enter any required database password privately in the dashboard and keep it in your password manager.
2. Wait for the project to become ready. Record its real project reference from **Project Settings → General** or the `/dashboard/project/…` address. Confirm it differs from `cgrwidizrbruqaturueb`.
3. Open **Connect** and record the actual Project URL. Put its publishable key directly into local staging configuration; do not paste the key into chat. **Settings → API Keys** is the alternative place to locate the publishable key. Never select a secret/service-role key for the Worker or APK.

Source: [project creation](https://supabase.com/docs/guides/getting-started/quickstarts/reactjs), [project reference](https://supabase.com/docs/guides/local-development/database-migrations), [API key locations](https://supabase.com/docs/guides/getting-started/api-keys).

Do not relink the current production-associated Supabase CLI directory or push migrations from it. An empty auth project can support backend authentication tests. Native client login additionally needs reviewed, staging-only profile/role/progression schema and RLS; see step 5.

## 2. Create four staging test accounts

1. Within that staging project, open **Authentication → Users**.
2. Use **Add user → Create new user**, if offered, and enter each test account's credentials privately in the dashboard. Alternatively, participants can sign up through an approved staging client. Do not use invitation email unless you intentionally choose to send invitations.
3. Complete the configured email-confirmation/sign-in flow for each account. Creating a row alone is not successful authentication.
4. Open each user and record its actual **User UID/ID**. Collect exactly four distinct UUIDs, labeled player 1–4. Existing pilot UUIDs and synthetic test UUIDs must not be substituted.
5. Put these four UUIDs into the staging-only `PILOT_ALLOWLIST` secret as a JSON array. UUIDs can be returned in chat; account passwords and session tokens must stay private.

The documented dashboard invitation alternative is **Authentication → Users → Add user → Send invitation**; it sends email and is not performed by this task. [Supabase users](https://supabase.com/docs/guides/auth/users)

For the non-allowlisted-user rejection case, use a separately approved fifth staging identity when available; do not put it into the four-user allowlist.

## 3. Verify the staging identity provider

1. Open **Settings → JWT Keys / Signing Keys** in the staging project. Use an asymmetric signing algorithm supported by this implementation: **ES256 or RS256**. Do not export a private signing key.
2. With the actual Project URL, verify the public JWKS at the project's `/auth/v1/.well-known/jwks.json` endpoint. Record public algorithm and `kid` metadata only. A different algorithm requires implementation review; an empty JWKS does not pass asymmetric verification.
3. Validate real sign-in sessions locally without logging their tokens: exact issuer `<actual-project-origin>/auth/v1`, audience `authenticated`, role `authenticated`, valid UUID subject and expiry. Test invalid/expired/foreign-issuer credentials, the four intended accounts, and refresh/reconnect.
4. Record key rotation and revocation behavior. Current asymmetric verification checks JWT validity; it does not query a provider session on every action. A logout does not establish immediate access-token revocation. Resolve the intended session policy before marking the live gate PASS.

Source: [JWT signing keys](https://supabase.com/docs/guides/auth/signing-keys), [JWT/JWKS verification](https://supabase.com/docs/guides/auth/jwts).

## 4. Prepare Cloudflare without publishing a placeholder service

1. Open the [verified Cloudflare account](https://dash.cloudflare.com/2626ba6ac36db4e82f6338fb8b4b56d3). Confirm the Account ID in its dashboard address/overview. Open **Workers & Pages** and confirm the planned staging Worker name is still unused.
2. Review the existing `poslandika.workers.dev` subdomain on Workers & Pages. Do not rename the account subdomain: it also serves the existing pilot. Capture the actual generated staging domain from the new Worker's **Settings → Domains & Routes** when it exists; no full staging hostname has been invented or treated as verified here.
3. Inspect the account's **Workers plans/usage** and **Billing → Subscriptions**. The API billing read returned `403`, so plan, quota headroom and budget/alert ownership need dashboard confirmation. SQLite DOs are supported on Free and Paid plans; no paid-plan upgrade is assumed or performed. [Durable Objects pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/)
4. Refresh Wrangler authorization privately if needed. Current OAuth scopes are `user:read`, `offline_access`, `account:read`, `workers_scripts:write`; Wrangler warns that its expected scopes are incomplete. Use the installed CLI's browser login, then rerun `whoami` and verify the correct account and required Worker/DO permissions. Do not test permissions by writing to the pilot. [Wrangler login](https://developers.cloudflare.com/workers/wrangler/commands/general/)

```powershell
# From Backend/CloudflareMultiplayerPoC. User completes the browser login.
& './node_modules/.bin/wrangler.cmd' login
& './node_modules/.bin/wrangler.cmd' whoami --config wrangler.staging.jsonc
```

5. Fill only the staging config's `SUPABASE_URL` and `SUPABASE_PUBLISHABLE_KEY` from step 1. Keep its verified account ID, unique Worker name, `src/worker.ts`, self-owned DO bindings, `v1`/`v2-pilot-guard` SQLite migrations, `PILOT_MAX_ACTIVE_MATCHES=1` and disabled raw observability. No production provider or binding may appear.
6. Securely prepare staging-only `PILOT_ALLOWLIST`, a fresh random `PILOT_IP_HASH_KEY` of at least 32 characters, and the activation setting. Provision through secure Wrangler prompts or Cloudflare Variables and Secrets; never command-line credential literals or chat. The runtime requires secret-backed settings; absence keeps it disabled.
7. Re-run the mandatory preflight, including real provider acceptance and planned target/rollback review. Only after it passes, deploy the real application using **only** the staging config. Keep ingress and activation disabled for the initial bootstrap. This creates the Worker and two independent SQLite namespaces through migrations; there is no need to publish a dashboard Hello World Worker or manually reuse a namespace. Record the actual namespace IDs and verify neither equals a pilot namespace. [DO isolation](https://developers.cloudflare.com/durable-objects/reference/environments/)

```powershell
# Conditional future mutation — NOT executed in MASTER 9.1.
# All input/security gates must pass first; initial ingress remains disabled.
& './node_modules/.bin/wrangler.cmd' deploy --config wrangler.staging.jsonc
& './node_modules/.bin/wrangler.cmd' versions list --config wrangler.staging.jsonc
& './node_modules/.bin/wrangler.cmd' deployments list --config wrangler.staging.jsonc
```

8. Provision and verify the new Worker's own secrets, then record its generated workers.dev hostname. Only after validating the deployment's exact target, settings and namespace ownership, enable its reviewed `workers_dev` route and activation for the bounded four-user staging test. Keep preview URLs disabled and custom routes empty. Record the actual HTTPS origin and test TLS/HTTP rejection, invalid auth, permitted HTTP actions and WSS ticket replay before native clients use it. [workers.dev configuration](https://developers.cloudflare.com/workers/configuration/routing/workers-dev/)

Resource IDs/version IDs are Cloudflare outputs, not values the user should make up. If a required predeployment identifier or security result remains unknown, stop before bootstrap. Publishing/activation remains within the existing staging authorization once all gates pass; no second blanket deployment approval is needed.

## 5. Prepare the native client after the origin is verified

1. Set the exact actual HTTPS origin in `DominoOnlineEndpoint::CompiledStagingBaseUrl` and the matching Development client config (`Environment=Staging`, identical `BaseUrl`). Keep Shipping/Test and Production restrictions.
2. Add a separate staging account configuration/pin. `UDominonlineAccountSettings::Get()` explicitly reads `DefaultAccount.ini`, and `IsValid()` currently accepts only the existing project. An Android INI override or Worker URL change alone cannot enable isolated staging login safely.
3. Prepare and validate the staging-only `profiles`, `get_my_role` and `get_my_progression` contracts/RLS before claiming native account readiness. Review dependencies from the existing migrations in a separate staging workflow. Do not bulk-apply them to the currently linked project, copy balances, enable live rewards or weaken account readiness checks.
4. Verify session-storage isolation, authenticated HTTP/WSS and endpoint tests. Preserve all presentation, LAN/UDP and scoring behavior. Public provider configuration may be client-visible; access tokens/private keys must never be built into the APK.
5. The ARM64/ASTC Development preview and SDK validation are prepared. Once the staging client is concrete and reviewable, request the user's separate APK-generation approval before any cook/package/sign command, and separate installation approval before ADB install. No Shipping/AAB build is part of this phase.

## Values still needed

- Actual isolated Supabase staging project reference and HTTPS Project URL.
- Four actual staging User UUIDs, and real sign-in/issuer/audience/JWKS evidence.
- Publishable key configured locally; fresh staging-only IP-hash secret and allowlist provisioned privately.
- Confirmed account plan/quota/budget and sufficient Wrangler deployment permissions.
- Actual newly created staging Worker/DO IDs, version and generated HTTPS hostname, once the controlled bootstrap is permitted by the gate.

Four independent networks, an approved staging-capable client build, and measured complete-match evidence are still required for internet acceptance. No localhost result satisfies that requirement.
