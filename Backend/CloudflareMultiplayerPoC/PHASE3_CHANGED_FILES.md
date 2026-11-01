# Phase 3 — fayl dəyişiklikləri

Bütün yollar izolə olunmuş `Backend/CloudflareMultiplayerPoC/` qovluğuna nisbidir. Unreal, assets, localization, branding, şəbəkə, Supabase migration və Android packaging fayllarına yazı edilməyib. Git stage/commit yoxdur; əvvəlki dirty/untracked fayllar saxlanılıb.

## Yenilənmiş 21 mövcud fayl

- `.gitignore`
- `package.json`
- `package-lock.json`
- `src/auth/SupabaseTokenVerifier.ts`
- `src/worker.ts`
- `src/match/MatchDurableObject.ts`
- `test/fixture-worker.ts`
- `test/gateway.test.ts`
- `test/reliability.test.ts`
- `test/verification-worker.ts`
- `wrangler.jsonc`
- `wrangler.test.jsonc`
- `README.md`
- `API_PROTOCOL.md`
- `ARCHITECTURE.md`
- `LOCAL_SETUP.md`
- `PRODUCTION_READINESS.md`
- `TEST_REPORT.md`
- `UNREAL_INTEGRATION_PLAN.md`
- `COST_ESTIMATE.md`
- `FILE_MANIFEST.md`

## Əlavə edilmiş 20 fayl

- `src/pilot/policy.ts`
- `src/pilot/PilotGuard.ts`
- `test/pilot-fixtures.ts`
- `test/phase3-worker.ts`
- `test/pilot.test.ts`
- `scripts/pilot-build-check.mjs`
- `scripts/pilot-build-check.d.mts`
- `scripts/fixture-build-check.mjs`
- `scripts/fixture-dev.mjs`
- `scripts/pilot-probe.mjs`
- `config/pilot-authorized.local.json`
- `config/pilot-authorized.example.json`
- `.dev.vars.pilot.example`
- `wrangler.pilot.example.jsonc`
- `PHASE3_PILOT_REPORT.md`
- `MANUAL_PILOT_DEPLOYMENT.md`
- `REAL_NETWORK_TEST_PLAN.md`
- `PILOT_MONITORING.md`
- `PHASE3_RESULTS.json`
- `PHASE3_CHANGED_FILES.md`

`config/pilot-authorized.local.json` istifadəçinin icazəli dörd UUID-sini konfiqurasiya kimi saxlayır, Git ignore olunur və bundle-a daxil edilmir. Production konfiqurasiyasında real secret yoxdur; templates placeholder/empty/disabled-dir. Native rules və test fixture-lərinin mövcud domain davranışı saxlanılıb.

Ignore edilən lokal byproduct-lar: `.verification/` SQLite/test evidence/native build, `node_modules/`, `.wrangler/`, `.dev.vars.*`, `.pilot-dist/` və lokal operator config-ləri. Test clock/fault/inspect yolları yalnız test entrypoint-lərindədir. Live Worker, namespace və billing yaradılmayıb.
