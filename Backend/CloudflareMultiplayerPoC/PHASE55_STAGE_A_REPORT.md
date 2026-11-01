# Phase 5.5 Stage A — yekun lokal yoxlama

Tarix: 15 oktyabr 2026 (Bakı)

## Nəticələr

- **PASS — bütün backend testləri:** `npm.cmd test` uğurla tamamlandı. Native C++ build daxil olmaqla 81 test keçdi, 0 uğursuzluq, 0 skipped.
- **PASS — TypeScript:** `npm.cmd run check` (`tsc --noEmit`) uğurla tamamlandı.
- **PASS — production build guard:** `npm.cmd run pilot:check -- wrangler.pilot.local.jsonc` uğurla tamamlandı. Production entry `src/worker.ts`, test import sayı 0, esbuild bundle 99,272 baytdır.
- **PASS — Wrangler dry-run:** `npx.cmd wrangler deploy --dry-run --config wrangler.pilot.local.jsonc --outdir .pilot-dist-phase55-stage-a` uğurla tamamlandı; Wrangler `--dry-run: exiting now` bildirdi. Yekun Worker bundle 101.88 KiB, gzip 24.12 KiB. Deploy/upload edilməyib.
- **PASS — allowlist:** `config/pilot-authorized.local.json` mövcuddur, `PILOT_ALLOWLIST` 4 UUID-dən ibarətdir və 4-ü də unikaldır. Sıralanmış ID-lərin newline ilə birləşdirilməsinin, son newline olmadan SHA-256 hash-i `f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3` oldu.
- **PASS — admin və ləğv edilmiş UID:** tam pilot test dəsti keçdi. `pilot.test.ts` yeni admin UID-ni signed identity yoxlaması ilə allowlist-dən keçirir (sonrakı cavab 404 — match mövcud deyil) və köhnə UID üçün 403 rəddini yoxlayır.
- **PASS — lokal JSON saxlanması:** həmin JSON faylı yoxlamadan sonra mövcuddur və allowlist/hash düzgündür. Backend `.gitignore` qaydası `config/*.local.json` səbəbindən git-ignored-dur; beləliklə status/diff/commit-də görünməməsi gözləniləndir.
- **PASS — deaktiv vəziyyət:** lokal JSON-da `PILOT_ENABLED` `"false"` olaraq qaldı; `wrangler.pilot.local.jsonc` vars-da `PILOT_ENABLED` təyin olunmayıb.

## Əməliyyat sərhədləri

Cloudflare secret dəyişdirilməyib, Worker deploy edilməyib, Supabase production hesabına giriş/test aparılmayıb, Unreal və Android fayllarına toxunulmayıb, Android build və Git commit edilməyib. Wrangler dry-run yalnız lokal bundle və binding yoxlaması üçün işlədilib; mövcud `.pilot-dist` qovluğuna toxunmamaq üçün ayrıca çıxış qovluğundan istifadə olunub.

Stage A-nın lokal yoxlamaları PASS olsa da, bu nəticə Cloudflare secret-in yenilənməsi və ya Stage B/live pilot üçün icazə deyil.

## 22 oktyabr 2026 — Stage A təkrar lokal yoxlaması

Əvvəlki hesabat yuxarıda dəyişdirilmədən saxlanılıb. İşə başlamazdan əvvəl mövcud fayllar yoxlanıldı: lokal JSON-da admin UUID-si və verifier-də tələb olunan hash artıq mövcud idi. Onları yenidən yazmağa ehtiyac olmadı. Mövcud dirty və untracked fayllar silinmədi, reset və Git stage/commit edilmədi.

- `config/pilot-authorized.local.json`: admin `b169a368-5062-4484-99f6-968eecd8e5a5` siyahıdadır, çıxarılmış `a492ffd5-1c7b-4b0c-927e-2ecd2f7b8838` siyahıda yoxdur. Digər üç UUID dəyişməyib. Dəqiq 4 hesab, 4 unikal UUID; `PILOT_ENABLED="false"`.
- `scripts/verify-pilot-login.ts`: `APPROVED_IDS_HASH` tələb olunan `f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3` dəyərindədir. Mövcud kanonikləşdirmə dəyişməyib: UUID-ləri sıralamaq, newline ilə birləşdirmək, son newline əlavə etmədən UTF-8 SHA-256 hesablamaq. Müstəqil lokal hesablama eyni nəticəni verdi.
- `test/pilot.test.ts`: mövcud signed gateway testi adminin allowlist-dən keçməsini (mövcud olmayan match üçün 404) və çıxarılmış hesabın 403 rəddini təsdiqləyir. Testə dəqiq dörd UUID-nin tərkibi, dörd unikal hesab və deaktiv pilot vəziyyəti üçün assertion-lar əlavə edildi.
- PASS — `npm.cmd test`: native differential test build daxil olmaqla 131 test keçdi; 0 fail, 0 skipped, 0 cancelled. Native build üçün yeni müvəqqəti çıxış qovluğu istifadə edildi. Test logu `%TEMP%/dominonline-stage-a-tests-20261022.log` ünvanındadır.
- PASS — `npm.cmd run check`: TypeScript `tsc --noEmit`.
- PASS — `npm.cmd run pilot:check -- wrangler.pilot.local.jsonc`: production entry `src/worker.ts`, test import sayı 0, bundle 105874 bayt.
- PASS — `npx.cmd wrangler deploy --dry-run --config wrangler.pilot.local.jsonc --outdir <yeni TEMP qovluğu>`: Wrangler 4.151.0; bundle 108.50 KiB, gzip 25.62 KiB; `--dry-run: exiting now.` Çıxış yeni, unikal müvəqqəti qovluğa yazıldı; əvvəlki bundle və verification snapshot-ları əl ilə dəyişdirilmədi.

Cloudflare deploy və secret əməliyyatı, Supabase production əməliyyatı, Unreal gameplay/C++/UI/map/asset redaktəsi, Android APK/AAB/OBB yaradılması edilmədi. Native test build yalnız mövcud C++ mənbələrini oxudu. Stage A tamamlandı; Stage B başladılmadı.
