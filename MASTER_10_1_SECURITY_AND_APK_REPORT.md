# MASTER 10.1 — Backend məxfiliyi və Android Development APK

Tarix: 22 oktyabr 2026, Asia/Baku (UTC+4). Layihə: DOMINONLINE, Unreal Engine 5.8.3.

## PM statusu

- **KEÇİB (PASS)** — `public_projection_leak` üçün lokal təkrar ssenari tapıldı və runner düzəldildi. Real WebSocket ACK-dəki qanuni Boolean `duplicate` sahəsi əvvəlki allowlist-də yox idi. Real cavab formasını fixture-ə əlavə etmək tarixi `websocket_connect`, 0 qəbul edilmiş action və `cleanupState=UNRESOLVED` nəticəsini eynilə təkrar yaratdı.
- **KEÇİB (PASS)** — Backend-in public raund proyeksiyası sərtləşdirildi: `lastRound.players` yalnız `{seat, points, pips}` verir; tanınan sahələrdə obyekt/array şəklində gizlədilən məxfi məlumat da ötürülmür. Etibarsız saxlanmış raund xülasəsi public tərəfdə `null` olur. Daxili authoritative əllər və hər üzvün öz private əli saxlanır.
- **KEÇİB (PASS)** — Hotfix yalnız `dominonline-multiplayer-staging` Worker-inə deploy edildi, versiya `3f3ea09a-f961-46b0-acbc-e4efec612347`, trafik 100%. Deploy vaxtı 22 oktyabr 2026, 14:58:42 Bakı / 10:58:42 UTC.
- **KEÇİB (PASS)** — Post-deploy health HTTP 200; missing bearer və invalid JWT HTTP 401; mövcud iki SQLite Durable Object namespace/binding uyğunluğu. Uzaqdakı bundle-da typed proyeksiya hotfix-i təsdiqləndi.
- **BLOKLANIB (BLOCKED)** — Post-deploy private terminal icrası tamamlanıb: 28 raund, 112 HTTP snapshot və 112 WSS raundsonu privacy yoxlaması PASS; tarixi MASTER 9.9 otaq cleanup-u PASS. İcra 842 qəbul edilmiş action-dan sonra `run_budget_exhausted` ilə dayanıb, terminal matç cleanup-u yoxlanmayıb və `cleanupState=UNRESOLVED` qalıb. Sübut: `Saved/Master10_1/Live-20261022T111114Z-2f5b438975504591939326dd291157c3/verification.json`. Heç bir məcburi purge/reset edilməyib.
- **KEÇİB (PASS)** — Yeni ARM64 ASTC Android Development APK yığıldı; metadata, SHA-256, imza, 16 KiB alignment, embedded OBB və staging konfiqurasiyası yoxlandı. Installer yeni path/hash ilə hazırdır.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — HONOR Magic5 Pro üzərində install, launch, login/guest, touch/drag-preview, vizual keyfiyyət və performans. Cihaza əməliyyat edilməyib.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — Dörd müstəqil şəbəkədən Unreal gameplay və cari Cloudflare dashboard quota/usage ölçümü.

## Məxfilik səbəbi və düzəliş

Tarixi ilkin backend qüsuru `resolve()` nəticəsində `lastRound.players[].hand` saxlanması və `publicState()` vasitəsilə bütöv xülasənin ötürülməsi idi. Bu qüsur MASTER 9.7-də mənbədə düzəldilmiş, MASTER 9.8-də staging-ə deploy edilmişdi. MASTER 10.1-in remote bundle audit-i əvvəlki aktiv versiyada `publicLastRound()` allowlist-inin artıq mövcud olduğunu təsdiqlədi.

Son MASTER 9.9 nəticəsi isə yeni raundsonu sızmasını sübut etmir: raund yoxlanmamış, ilk `start_match` ACK-i məxfilik runner-ində rədd edilmişdi. `MatchDurableObject.mutate()` həm HTTP, həm WSS ACK-ə `duplicate: false/true` əlavə edir. Runner yalnız bu sahəni buraxdığı üçün `public_projection_leak` verirdi; fixture ACK-i real sahəni daşımadığından əvvəlki lokal sınaq səhvi gizlədirdi. İndi yalnız Boolean `duplicate` qəbul edilir, naməlum sahələr və obyekt/string formasında `duplicate` yenə rədd edilir. ACK qəbul olunmadan matç artıq serverdə başlamış ola bildiyi üçün əvvəlki runner düzgün olaraq cleanup-u təsdiqləyə bilməmişdi.

Əlavə müdafiə: köhnə SQLite `lastRound` daxilində allowlist açarının olması təkbaşına yetərli deyil. `seat`, `points`, `pips`, hesablar, actor, raund və initial13 sahələrinin tip/dəyər yoxlamaları əlavə edildi. Tanınan numeric sahədə `{hand: ...}` və ya array, yaxud sərbəst `initial13.reason` saxlanıbsa, public xülasə fail-closed olaraq `null` qaytarılır. Tanınmayan əlavə sahələr filtrdən çıxarılır. Yeni raundların hesablanması və öz private əl çatdırılması dəyişmir.

HTTP snapshot, ilkin/reconnect WSS snapshot, `get_snapshot`, yeni paylanma private snapshot-u və WSS event diff-i eyni public proyeksiyadan keçir. Real SQLite Durable Object testləri normal və bağlı raundları, dörd socket broadcast-ını və legacy əllərin redaksiyasını yoxlayır.

## Backend yoxlama materialları

- TypeScript: `npm run check` — **KEÇİB (PASS)**; `Saved/Master10_1/backend-typecheck.log`.
- Tam backend test dəsti — **KEÇİB (PASS)**, **142/142**, 0 uğursuz; native C++ qayda harness-i də build edilib. Real SQLite WSS ACK və duplicate replay, 7 nested legacy-data redaksiyası və tarixi otaq cleanup-gate testləri daxildir. Sübut: `Saved/Master10_1/backend-tests.log`.
- Staging build policy — **KEÇİB (PASS)**, 0 test import, 107358 bayt bundle; `Saved/Master10_1/staging-build-policy.log`.
- Windows PowerShell 5.1 launcher/sanitization fixture-ləri — **KEÇİB (PASS)**, 45 yoxlama; `Saved/Master10_1/tool-fixtures.log`. MASTER 10.1 nəticəsi tarixi otaq cleanup sübutu olmadan PASS qəbul edilmir.
- Deploy çıxışı: `Saved/Master10_1/staging-deploy.log`.
- Deploy-dan əvvəl/sonra read-only inventory: `Saved/Master10_1/staging-before.json`, `Saved/Master10_1/staging-after.json`.
- Pilot deployment siyahısının, staging namespace-lərinin və secret adlarının dəyişmədiyi müqayisə ilə təsdiqləndi: `Saved/Master10_1/deployment-preservation.json`.

Əvvəlki staging versiyası: `8483b2ac-e6e3-42e6-a16b-a94304b54e85`. Yeni deployment ID: `ace3b565-f2bd-4677-aa70-64e67cbc2c62`. Mövcud namespace-lər saxlanıb: `MATCHES=cdd278aa6f8c46a29f9fbc22cc4e8dde`, `PILOT_GUARD=4daf32d0bca54586b5fd2c8a66441623`. Yeni class, migration, admission secret və ya reset/purge endpoint əlavə edilməyib.

Canlı protokol testini layihə qovluğunda gizli hesab girişi ilə işə salmaq:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\run_master99_live_verification.ps1 -Master101
```

Bu rejim 13-check acceptance-i və sonra privacy matçını ardıcıl icra edir. Privacy mərhələsi əvvəlki `3b0d32dfca90416dba616d5ede5cbefd` otağının authenticated snapshot-unda `404/not_found` gözləyir. Köhnə otaq hələ varsa yeni privacy otağı yaradılmır və nəticə bloklanır; məcburi purge edilmir. Köhnə otağın yoxluğu ilə yeni otağa admission birlikdə əvvəlki reservation-un artıq maneə olmadığını yoxlayır. Yeni matç terminal vəziyyətə çatmalı, bütün socket-lər bağlanmalı, müvəqqəti auth sessiyalarından çıxılmalı və `cleanupState=PASS` olmalıdır.

Canlı nəticə yolları: `Saved/Master10_1/LIVE_VERIFICATION_REPORT.md`, `Saved/Master10_1/Live-*/verification.json`. MASTER 9.9 tarixi hesabatı bu rejimdə dəyişdirilmir.

## Yeni APK

- **KEÇİB (PASS)** — `Saved/Master10_1/AndroidDevelopment_20261022T105147Z/Dominonline-arm64.apk`.
- Ölçü: **210291569 bayt**.
- SHA-256: **`5800C5073FBAFE15CBF09482E6AF93B9922808D89B6012E5794ADEAD77857EE5`**.
- Paket: `com.YourCompany.Dominonline`; versionName `1.0`, versionCode `1`.
- ARM64 (`arm64-v8a`) only, ASTC, Development/debuggable; min SDK 26, target/compile SDK 36, NDK r27c, JDK 21.
- BuildCookRun: **251.51 saniyə**, AutomationTool exit **0**; bitmə vaxtı 22 oktyabr 2026 14:56:07 Bakı / 10:56:07 UTC.
- `apksigner verify` və `zipalign -c -P 16 4`: **KEÇİB (PASS)**.
- Archive APK və `Binaries/Android` APK hash-ləri eynidir. APK-dəki embedded `main.obb.png` və generated OBB SHA-256 eynidir: `B40C98E0BA8F380A10C0CA696721330348AAC31407072048269AAA20BC88FC6A`.
- MASTER 10.0 yenilənmiş UI/localization mənbələri build zamanı kompilyasiya edilib. Fresh staged UFS manifest MASTER10 şəkər mesh/material/teksturasını, `CafeGameplay_V2`, üç dəri materialını və üç idle animasiyasını ehtiva edir. Paketdən çıxarılan AndroidGame.ini staging environment və dəqiq staging endpoint-i təsdiqləyir. Bu sübut Android-də görünüş keyfiyyətinin ölçümü deyil.
- `tools/install_and_verify_android.ps1` default APK yolu, SHA-256 pini və evidence/report adlandırması MASTER 10.1-ə yeniləndi. `-PreflightOnly` cari shell və Windows PowerShell 5.1 altında **KEÇİB (PASS)**; staging source isolation **25/25**.

APK sübut qovluğu: `Saved/Master10_1/AndroidBuild_20261022T105147Z/`. Fayllar: `build.log`, `result.json`, `apk-badging.txt`, `signature.txt`, `alignment.txt`, `apk-verification.json`, `payload-verification.json`, `Manifest_UFSFiles_Android.txt`, `PakConfig/`.

Installer preflight: `Saved/Master10_1/Android-20261022T105717Z-b957efc0648f4508a030e27f997dccba/android-verification.json`.

Mövcud qeyri-bloklayıcı warning-lər: cook konfiqurasiyasında artıq olmayan GAME xəritəsi, SDK XML 3/4 uyğunsuzluğu, gələcək Gradle 9 üçün deprecated API-lər və hədəfə aid olmayan LinuxArm64/VisionOS SDK-ları. Yığım uğurla bitib. Java Unix-domain socket workaround yalnız build prosesinə tətbiq edilib.

## Bu mərhələdə dəyişən fayllar

- `Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts`
- `Backend/CloudflareMultiplayerPoC/scripts/master99-live-round-privacy.ts`
- `Backend/CloudflareMultiplayerPoC/scripts/master99-live-verification.ts`
- `Backend/CloudflareMultiplayerPoC/scripts/master101-staging-audit.mjs` (yeni)
- `Backend/CloudflareMultiplayerPoC/test/master99-privacy.test.ts`
- `Backend/CloudflareMultiplayerPoC/test/reliability.test.ts`
- `tools/run_master99_live_verification.ps1`
- `tools/master99_safe_evidence.ps1`
- `tools/tests/verify_master99_tools.ps1`
- `tools/install_and_verify_android.ps1`
- Bu hesabat və `Saved/Master10_1/` evidence/build materialları.

Production/pilot deployment-i, Supabase sxemi/məlumatları, real XP/Coin, billing və Android cihazı üzrə dəyişiklik edilməyib. Əvvəldən mövcud Git dəyişiklikləri saxlanıb; commit/reset/purge əməliyyatı yoxdur. Build-in generated/intermediate faylları bu mənbə siyahısından ayrıdır.
