# DOMINONLINE MASTER 9.8 — Staging Privacy Deployment and Android Development Build

**Report date:** 2026-10-21 (UTC)  
**Scope:** Isolated Cloudflare staging Worker deployment; Android ARM64 ASTC Development APK build; source, backend, and Unreal regressions.  
**Security:** No password, access/refresh token, JWT, private key, or secret value is included in this report.

## Project-manager status

| Work item | Status | Evidence and limits |
|---|---|---|
| Deploy MASTER 9.7 round-end privacy fix to staging only | **KEÇİB (PASS)** | `dominonline-multiplayer-staging`, version `8483b2ac-e6e3-42e6-a16b-a94304b54e85`, 100% deployed at 2026-10-21 10:05:30 UTC. No new Durable Object class or migration was added. |
| Post-deploy HTTPS and unauthenticated rejection | **KEÇİB (PASS)** | Health returned HTTP 200; missing bearer and malformed JWT both returned HTTP 401 with the expected bounded error codes. TLS certificate validation remained enabled. |
| Post-deploy four-account remote acceptance (13 checks) | **BLOKLANIB (BLOCKED)** | The private runner was started but stopped at its hidden first-account prompt because no private credential input was provided in this execution. No sign-in attempt or child test process occurred. The saved 13/13 result is historical, from before the MASTER 9.7 deployment. |
| Live round-end HTTP snapshot and four-socket WebSocket privacy check | **HƏLƏ YOXLANMAYIB (UNTESTED)** | Local tests pass and the fixed source is deployed, but the 13-check runner does not finish a round. A post-deploy real-account round-end run has not been measured. |
| Backend test suite | **KEÇİB (PASS)** | `npm run check` passed; `npm test` passed 116/116, including HTTP snapshot, reconnect, blocked-round, and four-player WebSocket privacy regressions. |
| Unreal protocol regression suite | **KEÇİB (PASS)** | 22 cases: 20 passed, 2 passed with warnings, 0 failed. |
| Android Development APK build | **KEÇİB (PASS)** | Unreal AutomationTool completed successfully for UE 5.8.3, Android ARM64, ASTC, Development. APK metadata, size and SHA-256 are recorded below. |
| Android staging endpoint/provider isolation | **KEÇİB (PASS)** | The Android isolation preflight passed 25/25 checks and is also run by the authorized build script. |
| Install on HONOR Magic5 Pro and device login/guest/touch checks | **HƏLƏ YOXLANMAYIB (UNTESTED)** | `adb devices -l` showed no attached device before or after the build. No installation or launch occurred. |
| Four independent-network real-client gameplay | **HƏLƏ YOXLANMAYIB (UNTESTED)** | The runbook and sanitized-log collector are ready; no four-client independent-network match was played. |
| Cloudflare usage after deployment/build test | **HƏLƏ YOXLANMAYIB (UNTESTED)** | Cloudflare dashboard usage was not refreshed during this run. The previous operator-reported zero-usage observation and Workers Free plan were from 2026-10-19, not today's measurement. |
| Production, pilot, billing, Supabase data, XP/Coin balances | **KEÇİB (PASS)** | No production or pilot mutation, billing change, Supabase mutation, or economy operation was issued. The pilot remained disabled. |

## Staging deployment

The deployment used only `Backend/CloudflareMultiplayerPoC/wrangler.staging.jsonc`, targeting the isolated staging Worker and Supabase project `hlqwjmijgnodkrzsabpm`. The public staging endpoint is:

- HTTPS/WSS origin: `https://dominonline-multiplayer-staging.poslandika.workers.dev`
- Supabase staging project: `dominonline-staging` (`hlqwjmijgnodkrzsabpm`)
- Cloudflare Worker: `dominonline-multiplayer-staging`
- Active version: `8483b2ac-e6e3-42e6-a16b-a94304b54e85` (100% traffic)

Pre-deploy checks confirmed the configured Cloudflare account, `workers_scripts:write` permission, staging-only account/project pins, `preview_urls=false`, no custom routes, and a fixture-free 105,874-byte staging bundle with zero test imports. Wrangler displayed generic missing-scope warnings for unrelated products; the authorized staging deployment succeeded with the present Worker Scripts write permission. The deploy output retained the `MATCHES` and `PILOT_GUARD` SQLite bindings. No new Durable Object class or migration was added; the two staging namespace IDs from the existing authenticated inventory remain the historical reference. Namespace IDs were not separately re-enumerated after deployment.

The staging secret listing returned only the expected names `PILOT_ENABLED`, `PILOT_ALLOWLIST`, and `PILOT_IP_HASH_KEY`; their values were not read or printed. The existing staging Supabase configuration remained pinned to the staging URL and publishable-key configuration. No service-role key or private signing key was used in the client bundle.

Post-deploy probes returned:

| Probe | Result |
|---|---|
| `GET /health` | HTTP 200, `{ ok: true, protocol: 1 }` |
| `POST /matches` without bearer | HTTP 401, `unauthenticated` |
| `POST /matches` with a synthetic malformed JWT | HTTP 401, `invalid_token` |
| Existing `dominonline-secure-pilot` `GET /health` | HTTP 200 |
| Existing pilot `GET /matches` | HTTP 503, `pilot_disabled` |
| Pilot deployed version list | Unchanged; latest version remains `0b9b7a8f-fbf2-4061-b519-78efcf782d36` |

Cloudflare did not receive an upgrade, payment-method change, or paid-feature activation. The approved monitoring remains: project operator reviews usage daily and before/after multiplayer tests; warn at 70% and stop at 85% of applicable daily Free quotas; safely close sessions and disable staging admissions at the stop threshold. No automatic alert is claimed. Today's dashboard usage and notification configuration remain unverified.

## Round-end privacy finding

MASTER 9.2's 13/13 acceptance and MASTER 9.7's privacy finding covered different behavior. The 13 acceptance checks exercised health, authentication, room admission, tickets, WSS, ping/pong, reconnect, and cleanup. They did not complete a Domino round, so they never populated `lastRound`. MASTER 9.7 found that round settlement could place raw hands in `lastRound.players[*].hand`, and that public projections and WebSocket event patches forwarded that summary.

The staging source fix keeps authoritative hands in the match state for scoring and the player's own private hand. The public `lastRound.players` projection permits only `{ seat, points, pips }`, including for older persisted summaries. Local regression tests cover normal and blocked completion, HTTP snapshots, legacy reconnect snapshots, and the four-player WebSocket broadcast while preserving per-player private-hand delivery. This code is now deployed to staging as version `8483b2ac-e6e3-42e6-a16b-a94304b54e85`.

**The code-level mismatch is corrected and deployed. The remote end-of-round proof is still untested.** Do not report the live privacy acceptance as PASS until a real four-account staging match reaches round completion and the HTTP snapshot plus all four WebSocket event payloads have been checked on this version.

The deployed MASTER 9.7 change is in `Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts`; regression coverage is in `Backend/CloudflareMultiplayerPoC/test/reliability.test.ts`; the public contract is documented in `Backend/CloudflareMultiplayerPoC/API_PROTOCOL.md`. `MASTER_9_7_STAGING_ROUND_PRIVACY_FIX_REPORT.md` records the source audit and prior local evidence. This MASTER 9.8 run changed no Unreal source or Supabase schema/configuration.

## Android Development APK

The authorized build command completed with Unreal AutomationTool exit code 0. It used the project build wrapper, which passed staging isolation before SDK verification and packaging.

- APK: `Saved/Master9_8/AndroidDevelopment_20261021T100614Z/Dominonline-arm64.apk`
- Size: 210,054,305 bytes (about 200.4 MiB)
- SHA-256: `DD027C64499CAAE5E18324AB9871AD317A18F1840B9F7FCA59988B03BF59CCD3`
- Package/version: `com.YourCompany.Dominonline`, version name `1.0`, version code `1`
- Android metadata: compile/target SDK 36, minimum SDK 26, native code `arm64-v8a`
- Target: Development, ARM64, ASTC, Unreal Engine 5.8.3, Android SDK 36, NDK r27c, Microsoft OpenJDK 21.0.12.1, Gradle 8.13
- BuildCookRun duration: 178.40 seconds; end-to-end SDK check plus build was about 3 minutes
- Staging isolation: **PASS**, 25/25 checks; endpoint and provider pins are the staging Worker and Supabase project above, with separate AndroidKeyStore aliases and SharedPreferences namespaces
- Unreal AutomationTool: **BUILD SUCCESSFUL**, exit code 0

The APK manifest includes the required `INTERNET` and `ACCESS_NETWORK_STATE` permissions. The package also contains Play billing/license permission entries from the current Android plugin/configuration; no Play billing flow was run and no Cloudflare billing setting changed.

Build warnings were nonfatal: the global cook list still names the removed `/Game/Maps/GAME` package, while the configured game default is `/Game/Maps/CafeGameplay_V2`; the Android SDK tooling warned that it encountered SDK XML version 4 while that tooling reports support through version 3; Gradle 8.13 reported deprecations that may require cleanup before a Gradle 9 upgrade; and XGE ran standalone because its coordinator license is inactive. These did not prevent packaging. The first three are maintenance items; none is a HONOR-specific device result.

There was no connected Android device, so the APK was not installed. Login, guest navigation, orientation, touch input, tile drag preview, and reconnection on HONOR Magic5 Pro remain untested on hardware. Local `OfflineGuest`, Android staging-account configuration, and main-menu automation passed; the guest fixture intentionally emitted a warning when protected-session cleanup was made to fail, and verified that no guest session was granted in that failure case. The rendered desktop Slate drag-preview test passed 1/1 with 30 evidence screenshots; it does not substitute for Android touch verification.

## Architecture and test readiness answers

**Guest mode.** Guest mode is an `OfflineGuest` state with no Supabase session. It can enter the offline versus-computer flow after protected local-session cleanup. LAN menu entry, LAN room create/join, online room create/join, and Cloudflare ticket issuance require an authenticated ready account. Anonymous Supabase staging login is not implemented. Guest mode does not provide LAN or online access.

**Four-client independent-network test assets.** `MASTER_9_3_INDEPENDENT_NETWORK_GAMEPLAY_REPORT.md` has the four-machine Windows Development launch instructions, each using `-DominonlineStaging`; `tools/collect_master93_evidence.ps1` sanitizes per-client logs. `tools/run_master92_remote_acceptance.ps1` is a one-host backend acceptance runner using four accounts; it does not create four Unreal clients and does not test a round-end. The new Android APK could be one client in a mixed Windows/Android test after installation, but no such combination has been verified. There is no independent-network gameplay PASS.

**MASTER 9.2 versus MASTER 9.7.** The 13/13 report did not contradict the later defect: it never reached round completion. MASTER 9.7 added the missing settlement-path audit and tests. The public projection fix is deployed in version `8483b2ac-e6e3-42e6-a16b-a94304b54e85`; live round-end snapshots and broadcasts still require the dedicated remote verification described above.

## Validation evidence

| Check | Result | Evidence |
|---|---|---|
| TypeScript | **KEÇİB (PASS)** | `npm run check` |
| Full backend | **KEÇİB (PASS)** | `npm test`: 116/116, 0 failed; includes native C++ rule harness |
| Staging Worker build policy | **KEÇİB (PASS)** | `npm run pilot:check -- wrangler.staging.jsonc`: 105,874 bytes, 0 test imports |
| Android staging isolation | **KEÇİB (PASS)** | 25/25; run by `tools/prepare_master9_android.ps1` before build |
| Unreal online protocol regressions | **KEÇİB (PASS)** | 20 succeeded, 2 succeeded with warnings, 0 failed; `Saved/Master9_6/Regression-f12da8333d7b4611bae6924a63c6cf09` |
| Unreal account/menu checks | **KEÇİB (PASS)** | `OfflineGuest`, `AndroidStagingAccountConfiguration`, and `MainMenu`: 3 completed, 2 succeeded, 1 succeeded with the expected protected-store warning, 0 failed; `Saved/Master9_8/UnrealAccountRegression/index.json` |
| Rendered drag-preview regression | **KEÇİB (PASS)** | `Saved/Master8/P0PIE-833b5848260e40889910ec003fb0d88d`; one test and 30 screenshots |
| Remote live acceptance after deployment | **BLOKLANIB (BLOCKED)** | Awaiting private user entry of the four staging accounts. No credential was entered or logged by this run. |
| Remote round-end privacy after deployment | **HƏLƏ YOXLANMAYIB (UNTESTED)** | The current 13-check runner does not finish a round. |
| HONOR Magic5 Pro runtime | **HƏLƏ YOXLANMAYIB (UNTESTED)** | Device was not attached; no APK install was made. |

## Next commands and rollback

To rerun the 13-check live acceptance in the project's PowerShell terminal, enter the four staging accounts only at the script's hidden prompts:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\run_master92_remote_acceptance.ps1
```

That runner verifies live sign-in and the room/ticket/WSS/reconnect lifecycle, writes sanitized evidence to `Saved/Master9_2/staging-remote-acceptance.json`, and logs out temporary sessions. It is not the round-end privacy test; that result must remain **NOT TESTED** until a dedicated round-completion run checks the HTTP snapshot and four WebSocket broadcasts on the deployed version.

If a staging rollback is needed, stop admissions first, close active staging sessions, and roll back only the staging Worker. The prior version `8c5bb781-d42e-41ad-9ff7-e0439640736f` predates the privacy fix and must remain disabled after rollback:

```powershell
& '.\tools\provision_master92_cloudflare_secrets.ps1' -Mode Disable
Push-Location '.\Backend\CloudflareMultiplayerPoC'
& '.\node_modules\.bin\wrangler.cmd' rollback 8c5bb781-d42e-41ad-9ff7-e0439640736f --config wrangler.staging.jsonc --name dominonline-multiplayer-staging --message 'MASTER 9.8 staging privacy rollback'
Pop-Location
```

Do not resume online rounds on that pre-fix version. Keep staging disabled until a forward fix is deployed and the round-end privacy acceptance passes. This rollback does not touch production, the existing pilot, Supabase, billing, or Android artifacts.
