# Phase 2 — dəyişmiş faylların dəqiq siyahısı

Bütün yollar `Backend/CloudflareMultiplayerPoC/`-ə nisbidir. Bu tapşırıq zamanı həmin qovluqdan kənarda mənbə, konfiqurasiya və ya aktiv dəyişdirilməyib. Əvvəldən mövcud dirty/untracked Unreal və digər layihə faylları saxlanılıb. Git staging/commit edilməyib.

## Mövcud prototipdə yenilənmiş 20 fayl

- `.gitignore` — native/test runtime byproduct-ları üçün `.verification/`.
- `package.json` — native pretest build, pinned Miniflare və esbuild test dependency-ləri.
- `package-lock.json` — dependency lock.
- `src/auth/SupabaseTokenVerifier.ts` — expiry/nbf sərhədləri, Auth failure təsnifatı, timeout/redirect.
- `src/worker.ts` — authenticated WebSocket upgrade, verified identity/expiry forwarding, Auth 503.
- `src/match/MatchDurableObject.ts` — SQL init guard, ticket identity/bounds, transaction session/expiry fence, canonical retry, byte limit, server 500.
- `src/match/MatchEngine.ts` — boş masa auto variantları, set-score reset vaxtı, no-op rəddi, public null clears.
- `src/protocol/validation.ts` — envelope key allowlist.
- `test/fixture-worker.ts` — yalnız lokal synthetic identity/expiry forwarding.
- `test/security.test.ts` — cryptographic JWKS və strict claim/outage regressions.
- `API_PROTOCOL.md` — JWT+ticket upgrade, no-op/active leave, null patch və error contract.
- `ARCHITECTURE.md` — yeni upgrade və expiry contract.
- `DOMINO_RULES_CONTRACT.md` — təsdiqlənmiş Unreal timeout bug-u və active leave davranışı.
- `LOCAL_SETUP.md` — MSVC/native suite və lokal test runtime tələbləri.
- `UNREAL_INTEGRATION_PLAN.md` — gələcək WSS Authorization header tələbi; implementasiya edilməyib.
- `COST_ESTIMATE.md` — HS256 Auth call sayına upgrade təsiri; qiymət modeli bu mərhələdə yenidən ölçülməyib.
- `README.md` — Phase 2 nəticələrinə keçid.
- `TEST_REPORT.md` — yeni hesabatın aktual olduğunu göstərən qeyd; Phase 1 tarixi saxlanılıb.
- `PRODUCTION_READINESS.md` — yeni hesabatın aktual olduğunu göstərən qeyd; Phase 1 tarixi saxlanılıb.
- `FILE_MANIFEST.md` — ümumi prototip fayl siyahısının əlavəsi.

## Yeni 12 fayl

- `scripts/build-native.ps1`
- `test/native/CoreMinimal.h`
- `test/native/Math/RandomStream.h`
- `test/native/runner.cpp`
- `test/differential.test.ts`
- `test/fixtures/tie-carry.json`
- `test/gateway.test.ts`
- `test/reliability.test.ts`
- `test/verification-worker.ts`
- `PHASE2_VERIFICATION.md`
- `PHASE2_RESULTS.json`
- `PHASE2_CHANGED_FILES.md`

`test/verification-worker.ts` fault/inspect fixture-lərini yalnız in-process test runtime-a açır. Production `wrangler.jsonc` onu import etmir. Bu entrypoint və `wrangler.test.jsonc` deploy edilməməlidir.

## Lokal yaranmış, ignore edilən fayllar

`.verification/native/` compiler executable/obj/UHT shim faylları, `.verification/r-*/` lokal restart SQLite bazaları, `.verification/phase2-*.log` test və simulation evidence, dependency `node_modules/` və Wrangler `.wrangler/` storage. Bunlar canlı oyun məlumatları deyil. Lokal server dayandırılıb.

Mövcud `test/engine.test.ts` və 16 ilkin test saxlanılıb; production/development Wrangler konfiqurasiyaları dəyişdirilməyib. Unreal gameplay, assets, logo, branding, networking, Supabase migrations və Android packaging fayllarına bu mərhələdə yazı edilməyib.
