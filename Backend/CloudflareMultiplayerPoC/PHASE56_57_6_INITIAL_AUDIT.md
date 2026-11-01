# Phase 5.6, 5.7, 6A və 6B — ilkin audit

Tarix: 15 oktyabr 2026 (Bakı). Bu sənəd icraya başlamazdan əvvəl müşahidə edilmiş baza vəziyyətini qeyd edir; fayl yekunlaşdırma zamanı yazılıb. Yeni source dəyişikliklərini master report göstərir.

## Repo və təhlükəsizlik sərhədi

- Branch master; iş ağacında təxminən 266 dəyişdirilmiş və ya izlənməyən yol görünürdü. Unreal, Supabase və backend daxilində istifadəçi işi mövcud idi; heç biri təmizlənməyib və üzərinə yazılmayıb.
- Backend qovluğu başlanğıcda Git baxımından izlənməyən idi. Yoxlama zamanı heç nə stage və ya commit edilməyib.
- Backend-də .local-state, .pilot-dist, .verification, .wrangler, node_modules kimi mövcud/generasiya olunmuş qovluqlar vardı. Onlar silinməyib və üzərinə yazılmayıb.
- Cloudflare dəyişiklikləri, Supabase prod dəyişiklikləri, Unreal/Android işi, canlı matç yaratmaq və istehsal deploy-u bu tapşırığın sərhədindən kənar idi.

## Oxunan arxitektura və əvvəlki sübut

Oxunan əsas mənbələr: README.md, ARCHITECTURE.md, API_PROTOCOL.md, wrangler.pilot.local.jsonc, auth verifier və login verifier, Worker giriş nöqtəsi, Durable Object / match / guard kodu, mövcud testlər, Phase 5.1/5.2/5.4/5.5 hesabatları.

Mövcud Worker bearer token-i Supabase JWKS vasitəsilə yoxlayır, verified subject-i allowlist və guard qaydalarına tətbiq edir, dörd oturacaqlı server-authoritative match idarə edir. WebSocket bileti header ilə bir dəfə istifadə olunur. State SQLite-backed Durable Object-da saxlanılır, uyğun WebSocket-lər hibernation API-dən istifadə edir. Unreal client inteqrasiyası bu tapşırıqdan əvvəl tamamlanmamışdı.

Phase 5.5 Stage A sənədi 81 test, TypeScript, build guard və dry-run nəticəsi verir. Stage B sənədi isə açıq şəkildə read-only preflight-dir: allowlist secret yazısı və promotion edilməyib. Secret dəyərləri Wrangler-dən readback edilə bilmir. Phase 5.4 real JWT hesabatında operatorun interaktiv login yoxlaması hələ tələb olunur.

## Baseline config və uzaq vəziyyət

- Lokal PILOT_ENABLED literal false; local allowlist üzrə bu run-da 4 fərqli sintaktik UUID, main admin daxil, çıxarılmış şəxs xaric, canonical SHA-256 f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3.
- Wrangler read-only identity yoxlaması hədəf account/Worker məlumatını uyğun gördü; CLI xəbərdarlığında bəzi OAuth scope-lar, o cümlədən workers:write, çatışmırdı. Yazma əmri sınanmayıb.
- Read-only deployment siyahısında 100% aktiv versiya 0b9b7a8f-fbf2-4061-b519-78efcf782d36 idi; bu, məlum disabled baseline-dir. Secret siyahısı yalnız PILOT_ALLOWLIST, PILOT_ENABLED, PILOT_IP_HASH_KEY adlarını göstərdi.
- Pilot config-də Workers route göstərilmir, workers.dev URL konfiqurasiyası var, max active matches 1-dir. Dashboard preview/version URL ayarları hesab səviyyəsində tam yoxlanmayıb.

## İcra öncəsi açıq bloklar

Real Supabase login, canlı Worker auth acceptance, remote secret dəyərinin hash-i, dashboard ingress/preview ayarları, hesab billing/limitləri və 4 real pilot hesabı mövcud lokal sübutla təsdiqlənmirdi. Bu audit lokal kod təhlükəsizdir və ya pilot hazırdır nəticəsi deyil. Yekun statusları PHASE57_READINESS_REPORT.md və PHASE56_57_6_MASTER_REPORT.md göstərir.
