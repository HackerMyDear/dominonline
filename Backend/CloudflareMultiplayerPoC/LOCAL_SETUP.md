# Phase 3 — current local workflow

Phase 4 update: the isolated disabled Worker is deployed; see [PHASE4_DISABLED_DEPLOYMENT.md](PHASE4_DISABLED_DEPLOYMENT.md) for actual status and version IDs. Historical no-deployment statements below describe the earlier local preparation. Local fixture tests still need no production token; the live pilot remains disabled.

Run `npm ci`, `npm run check`, `npm test`, `npm run pilot:check`. Production uses a disabled default with empty/missing allowlist; no auth bypass flags are supported. The old direct test Wrangler dev command below is now blocked: use `npm run fixture:dev` for loopback fixture development. Historical 25/50-match fixtures are incompatible with the new four-account pilot policy and are not pilot validation. Production-like integration is automated in `test/pilot.test.ts` with local signed JWTs and mocked JWKS. Real setup and commands are in [MANUAL_PILOT_DEPLOYMENT.md](MANUAL_PILOT_DEPLOYMENT.md). Never deploy test entries.

# Local setup and safe execution

Requires Windows, Node.js 24+, npm, Wrangler 4, and Visual Studio 2022 C++ Build Tools for the native differential suite. `npm test` rebuilds 17 unchanged Unreal domain translation units through a test-only shim before running tests. No Cloudflare or Supabase login is needed for fixture tests. All commands below run inside `Backend/CloudflareMultiplayerPoC`.

```powershell
npm install
npm run check
npm test
npx wrangler deploy --dry-run
```

For real local Durable Object and WebSocket checks, start the **test-only** entrypoint in one terminal:

```powershell
npx wrangler dev --config wrangler.test.jsonc --local --ip 127.0.0.1 --port 8787
```

Then run:

```powershell
npm run load -- 25
npm run load -- 50
node --import tsx scripts/complete.ts
node --import tsx scripts/alarm-smoke.ts
```

The fixture maps the `x-test-user` header to a deterministic account UUID. It is intentionally not imported by production `wrangler.jsonc` and refuses non-loopback requests. The load script also refuses non-loopback hosts and runs only one or 25 or 50 matches. It creates no live cloud traffic.

To verify durable recovery locally, start `wrangler dev` with `--persist-to .local-state`, create a match and take a snapshot, stop the process, restart with the same `--persist-to` directory, and fetch the same snapshot. A local restart with version 1 and seat 2 was executed for this PoC. `.local-state` is ignored by Git.

`wrangler.jsonc` is the generic production entrypoint configuration and retains Supabase placeholders. The ignored `wrangler.pilot.local.jsonc` is the prepared isolated pilot configuration; it contains the project's public Supabase URL and public publishable key already present in `Config/DefaultAccount.ini`. See [SUPABASE_AUTH_SETUP.md](SUPABASE_AUTH_SETUP.md) for the public-discovery checks, confirmed Current ES256 / Previous HS256 status and remaining real-JWT verification. No service-role or signing secret is needed by this design. For asymmetric tokens it verifies the project's public JWKS; for legacy HS256 it calls Supabase Auth `/user` with the public key and bearer token. The user has confirmed Current ES256 (kid 34eef361-356e-42a0-b73a-25bfa956bce0) and Previous HS256 in the Dashboard; the official JWKS advertises the matching ES256 key. Asymmetric tokens require a non-empty trusted JWKS kid. Real user-token verification remains pending before activation. The Phase 2 gateway tests use locally generated ES256 tokens and a mocked JWKS against the actual production entrypoint; they do not prove the live Supabase project configuration. Reliability tests execute the real Durable Object class in pinned Miniflare 4.20260730.0 / workerd 2026-07-30. Wrangler simulations use its own October runtime. `test/verification-worker.ts` exposes fault-injection fixtures solely to this in-process test runtime and must never be deployed.

Never put tokens in URLs, source files, `.dev.vars`, logs, or test evidence. No cloud deployment was performed. A future deployment requires explicit authorization and Cloudflare account configuration.
