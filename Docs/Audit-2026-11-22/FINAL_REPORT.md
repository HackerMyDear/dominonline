# NEON auditi (22.11.2026) — yekun hesabat

Supervisor sessiyası. Hər bənd kodla yoxlanıb, testlər supervisor tərəfindən ayrıca işə salınıb. Ətraflı: `REVIEW_OPUS.md`, `REVIEW_CODEX.md`, `REVIEW_GEMINI.md`, `REVIEW_SUPERVISOR_NOTES.md`.

**Heç nə commit, push, deploy və ya `db push` edilməyib.** Bütün dəyişikliklər işçi ağacdadır.

## Yekun test vəziyyəti (supervisor özü işə saldı)
| Sahə | Nəticə |
|---|---|
| Supabase lokal (PGlite) `run-local-economy-audit.cjs` | 144/144 |
| Supabase regresiya suite-ləri (social, rewarded-ads, online-rating, daily, friend-rooms, rewards.sql) | keçir |
| Backend `tsc` + serial `node --test` | 224/224 |
| Backend prod build guard | `testImports:0` |
| UE editor build (`-NoUBA`, 2 paralel) | Succeeded |
| UE **Android** compile-only (arm64, paketləmə yox) | Succeeded (supervisor include düzəlişindən sonra) |
| Wave 3 automation (Telemetry, CafeV2, Reward.Unit, Venues, AutoMove) | 32/32 |
| UE headless automation (audit sahələri) | 65 keçdi. 7 Live/Manual fixture testi (credential tələb edir) və `Reward.Visual` fail olur (aşağıda, audit-dən əvvəlki reqressiya) |
| Veb: 11 səhifə Chromium-da, `firebase.json` header-ləri ilə | Hər səhifədə 1 CSP var, CSP və SRI xətası yoxdur |

## Auditin bəndləri — status

### Hissə 1 — kritik
| Bənd | Status | Nə edildi |
|---|---|---|
| 1.1 Qlobal DoS | **Bağlandı** | `fail:global`/`pre:global` çıxarıldı, yalnız IP-bucket limiti qalıb (A1) |
| 1.2 Online coin işləmir | **Bağlandı** (`db push`-dan sonra) | Online matç 5 coin, kompüterə qarşı 10 coin (O1/O1b, main qərarı) |
| 1.3 Nəticə itkisi | **Bağlandı** | Outbox retry 5s→30s→5m→1h, pending olanda silinmir, 7 gündən sonra tam log (A2). Auditdəki "7 gün" iddiası səhv idi, real pəncərə 2 saat idi |
| 1.4 Coin farming | **Bağlandı, qəbul edilmiş qalıq risklə** | Achievement və daily server qeydləri ilə yoxlanır. Offline matç: server begin/finish, 3 dəq–2 saat, gündə 15 mükafat. Hədiyyə yalnız ≥5 online matçla (O2, O1b, rev.4, G9, G10). **Qalıq risk:** script ilə offline coin toplana bilər, amma hədiyyə ilə köçürülə bilmir |
| 1.5 PilotGuard darboğazı | **Bağlandı** | `ROOM_LIST_LIMIT` (deploy dəyəri 2), lease və gameplay bir RPC-də (p50 9.9→4.9 ms) (A3, C5). Client 20 otağı qəbul edir (G11). `PILOT_MAX_ACTIVE_MATCHES=1` dəyişməyib (istifadəçi qərarı) |
| 1.6 Venue crash/SHA-1/CLI | **Bağlandı** | Təhlükəsiz JSON və path traversal yoxlaması (G1), Shipping-də CLI bağlıdır (G2), SHA-256 + marker integrity (G3), manifestdə `sha256` (C6) |
| 1.7 Turnir inteqrasiyası | **Kodda bağlandı, canlı yoxlanmayıb** | pg_cron tick (O5), Worker 2x2 host (Codex O5), client routing (G7). 1x1 bağlandı → **roadmap** ("1v1 Bazar") |

### Hissə 1 — yüksək
| Bənd | Status | Qeyd |
|---|---|---|
| 2.1 Android qrafika | **Bağlandı (telefonda yoxlanmalı)** | Android-də Substrate və DistanceFields söndürüldü, `domino.MobileLocalLightTier` Low=2, Mid=4, High=tam işığa bağlandı (G4). İstifadəçinin config sətirləri qorunub. Windows görünüşü dəyişməyib |
| 2.2 Sinxron yükləmə | **Bağlandı** | Asinxron preload (G6). Növbəti iş: kafe handle-ı ilk spawn-dan sonra buraxılsın (Android yaddaşı) |
| 2.3 Kosmetika/hədiyyə yoxlaması | **Bağlandı** (`db push` + secret-dən sonra) | RPC-lər (O3), Worker fail-closed yoxlaması (A4) |
| 2.4 Bot AI | **Bağlandı** (2.4.2–2.4.4) | Pip sayı və pass weight düzəldildi, düşünmə vaxtı 0.6–1.8s (G5). Avtomatik gediş server və client-də eyni deterministik qayda ilə (C7b). 2.4.1 (dərin axtarış) → **roadmap** |
| 2.5 Telemetriya | **Bağlandı (ilk paketləmədə yoxlanmalı)** | Firebase Crashlytics (NDK) + Analytics (G12). Yalnız UUID ötürülür, consent default OFF-dur. Supervisor iki düzəliş etdi: include bug-ı (Android/Shipping compile) və GDPR consent mapping. Android compile keçir |
| 2.6 Veb + admin | **Bağlandı** | HSTS, səhifəyə görə CSP, SRI (C8). Admin: ban, turnir idarəsi, coin/XP qaydaları, jurnal (O6) |

### Hissə 1 — orta
| Bənd | Status | Qeyd |
|---|---|---|
| 3.1 Monolit kod | **Qismən** | 9 tək sətirli fayl formatlandı (G8, məntiq dəyişməyib). Fayl bölünməsi və alt qovluqlar yalnız plandır → **növbəti iş** |
| 3.2 Disk şişməsi | **İstifadəçi qərarı** | `.verification/` artıq gitignore-dadır (iddia köhnəlib). `Content/Polyphoria` (1.1 GB) git-də yoxdur və heç bir istinad tapılmadı. 180 `.md` faylı və `Saved/` toxunulmayıb |
| 3.3 Windows/iOS Shipping online | **Qəsdən saxlanıldı** | Android əsas platformadır, iOS gözləmədədir (main qərarı) |

Hissə 2 (roadmap) bu auditin əhatəsində deyil.

## İstifadəçi addımları — dəqiq sıra
1. **Diff-i nəzərdən keçir və commit et.** Audit işi venue və Android config işindən ayrı commit-lərdə olsun. Audit dəyişiklikləri bu qovluqlardadır: `supabase/`, `Backend/CloudflareMultiplayerPoC/`, `Web/`, `tools/split_venue_paks.ps1`, `tools/upload_venue_paks.ps1`, `Source/Dominonline/` (venue və character fayllarından başqa).
2. **`supabase db push`** — 9 miqrasiya bu sırayla tətbiq olunur: `20261122120000`, `120010`, `120050`, `120100`, `120200`, `130000`, `130100`, `130200`, `130300`.
   Sonra yoxla:
   - `select * from cron.job where jobname='dominonline-tournament-tick';`
   - `select status, return_message from cron.job_run_details order by start_time desc limit 5;`
   İstəyə bağlı: hosted-da `supabase/tests/economy_audit_2026_11_22.sql` və `rewards.sql` (rollback-only).
3. **Worker secret və konfiqi:**
   - `npx wrangler secret put SUPABASE_SERVICE_ROLE_KEY`. Olmasa, table prop-lar boş görünür və gift-lər yayımlanmır.
   - `RESULT_FORWARDING=on` (online nəticə və coin üçün).
   - `observability`: `DOMINO_FINALIZATION_DROPPED` logları üçün qərar ver.
   - `ROOM_LIST_LIMIT` **2** qalsın. `TOURNAMENT_HOSTING` hələlik `off` qalsın.
4. **Worker deploy** (`wrangler deploy`).
5. **Venue manifest:** `tools/split_venue_paks.ps1` → `tools/upload_venue_paks.ps1` (R2-də `sha256` sahəsi olacaq).
6. **Veb deploy** (`firebase deploy --only hosting`). Sonra `curl -sD - https://<sayt>/ -o NUL` ilə hər səhifədə tək CSP header olduğunu yoxla.
7. **Android SDK env-i düzəlt:** `ANDROID_HOME`/`ANDROID_SDK_ROOT` = `D:\Game\Android\Sdk`, `NDKROOT` = `D:\Game\Android\Sdk\ndk\27.2.12479018`. Hazırkı dəyərlər mövcud olmayan `%LOCALAPPDATA%\Android\Sdk`-ə işarə edir.
   **Yeni Android client** (G3/G4/G7/G9/G10/G11/G12 daxil): build, paket və Play yükləməsi — yalnız sən istəyəndə.
8. **Yeni client oyunçulara çatandan sonra:** `wrangler.jsonc`-də `ROOM_LIST_LIMIT` "20" et və Worker-i yenidən deploy et.
9. **Turnir (staging):**
   - `TOURNAMENT_WORKER_HOST=<worker hostname>`, `TOURNAMENT_HOSTING=on`;
   - pg_cron yoxdursa `TOURNAMENT_TICK_FALLBACK=on`;
   - deploy et;
   - 4 hesabla 2x2 axınını yoxla: pending → ready → in_progress → completed.
10. **Telemetriya (Firebase, Wave 3-dən sonra):**
    - Firebase Console-da Google Analytics-in layihəyə bağlı olduğunu yoxla;
    - ilk paketləmədə `gradlew :app:dependencies` ilə AdMob və Firebase versiyalarının tək olduğunu yoxla;
    - ilk paketləmədən sonra telefonda test crash et (`dom.TelemetryTestCrash`, dev build) və Crashlytics panelində görün;
    - Play Console → Data safety: "Crash logs", "Diagnostics", "App interactions";
    - `Web/privacy` səhifəsinə Firebase bəndi əlavə et.
11. **Android qrafika (2.1):** Wave 3 qəbul olunduqdan sonra telefonda Low, Mid və High cihazlarda görünüşü və FPS-i yoxla.
12. **İstəyə bağlı təmizlik:**
    - `Content/Polyphoria` (əvvəlcə editor-da Reference Viewer ilə yoxla);
    - `Backend/CloudflareMultiplayerPoC/.verification/` (~1 GB);
    - `tools/__pycache__/`;
    - `Saved/` (~29 GB).

## Növbəti iş (auditdən sonra)
- `Dominonline.Reward.Visual` fail olur (`DominonlineRewardLiveTest.cpp:111`). 04.11-də keçirdi, audit dəyişiklikləri claim yoluna toxunmur. Səbəb araşdırılmalıdır.
- Supabase `get_match_routing`-ə `transport`/`worker_url` sahələri əlavə et, 8443 port markerini əvəz et (main qərarı).
- Turnir hədəfinin (hazırda 6 qələbə) RPC-də konfiqurasiyası → roadmap.
- 1x1 turnir + Worker 2 nəfərlik rejim → roadmap ("1v1 Bazar").
- G6: kafe preload handle-ını ilk spawn-dan sonra burax.
- G10 kiçik UX qeydləri:
  - qonaq üçün mesaj mətni;
  - account busy olanda begin buraxılır;
  - təkrar finish-də limit mesajı `0/15` göstərə bilər.
- G3: `mtime` uyğunsuz olanda hash-i açılışda asinxron hesabla.
- Backend: paralel `npm test`-də sosial timing testləri arabir flaky olur (serial rejim stabildir).
- 3.1: böyük faylların bölünməsi (`RESULT_GEMINI_CLIENT.md` G8 planı) və `Source/` alt qovluqları.
- Bot dərin axtarışı (2.4.1).
