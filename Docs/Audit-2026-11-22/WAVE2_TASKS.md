# Audit — 2-ci dalğa (auditin qalan hissəsi)

İstifadəçinin qərarı (22.11.2026): NEON auditinin **1-ci hissəsini** (bütün zəif cəhətləri) tam bağlamaq. Vaxt məhdudiyyəti yoxdur, effort: medium.
Hər agent 1-ci dalğa işi (TASK_*.md) Supervisor tərəfindən **QƏBUL** ediləndən sonra bu fayldakı öz bölməsinə keçir. Bir tapşırıq bitəndə növbətisinə keç. RESULT faylına bölmə əlavə et (`## Wave 2 — <ID>`).
Ümumi qaydalar dəyişmir: yalnız öz fayllarına toxun, commit/push/deploy/paketləmə etmə, hər dəyişiklik üçün test yaz.
Əvvəlcə **iddianı kodda yoxla**: audit səhvdirsə, RESULT faylına yaz və həmin tapşırığı atla.

Roadmap (auditin 2-ci hissəsi: yeni funksiyalar) bu dalğaya daxil deyil.

---

## Codex 6.2 (Backend + Web, `Backend/CloudflareMultiplayerPoC/`, `Web/` — `Web/admin/` istisna)
- **C5 (1.5):** `lease_check` + `gameplay` iki RPC-ni bir RPC-yə birləşdir, yaxud lease-i DO daxilində qısa TTL ilə keşlə. Lease ləğvi (session_superseded) gecikmədən işləməyə davam etməlidir. Load testi (`npm run load`) əvvəl/sonra.
- **C6 (1.6.2, backend tərəf):** R2 venue manifestinə (`venues.json` generasiya skripti, Worker) `sha256` sahəsi. Keçid dövründə `sha1` də qalsın. Gemini client tərəfi G3-də edir — sahə adı `sha256`, hex lowercase.
- **C7 (2.4.4):** onlayn matçda disconnect/timeout zamanı avtomatik gediş təsadüfi seçilirsə (`MatchEngine.ts` / `MatchDurableObject.ts`), sadə deterministik bot evristikası ilə əvəz et (ən böyük xallı uyğun daş, double üstünlüyü). Server-authority və hidden-hand məxfiliyi qorunmalıdır.
- **C8 (2.6.1):** `Web/firebase.json`: `Strict-Transport-Security`, `Content-Security-Policy` (Supabase URL-ləri, istifadə olunan CDN-lər; `unsafe-inline`-dan mümkün qədər qaç). `Web/**/*.html` (admin xaric) CDN skriptlərinə versiya pin + `integrity` + `crossorigin`.
- **C9 (3.2):** `Backend/CloudflareMultiplayerPoC/.verification/` → `.gitignore`. Fayllar track olunursa yalnız `git rm --cached` plan et — **icra etmə**, RESULT-da yaz.

## Gemini 4 Neon (UE C++, `Source/Dominonline/`)
Toxunma: `DominoVenues.*`, `DominoVenuesRenderedTest.cpp`, `DominoCharacterPresentation*`, `Dominonline.cpp`, `Config/Android/*`, `Config/DefaultDeviceProfiles.ini` (istifadəçinin açıq işi).
- **G3 (1.6.2):** `DominoVenueContent.cpp`: `sha256` varsa SHA-256 ilə yoxla, yoxdursa `sha1`. Sonrakı açılışlarda yalnız ölçü yox — hash marker-də saxlanılsın və ucuz yoxlama (ölçü + mtime) uyğunsuz olarsa hash yenidən yoxlanılsın.
- **G5 (2.4.1–2.4.3):** `DominoOfflineBotRules.cpp`: `UnseenPipTiles` hesabını düzəlt (double-6: hər xal 7 daşda), iki uc eyni xaldırsa `PassMemoryWeight` iki dəfə sayılmasın. Sabit 1.0s düşünmə vaxtını 0.6–1.8s təsadüfi intervala çevir (`DominoGameMode.cpp`). Unit testlər.
- **G6 (2.2):** `DominoCafeEnvironmentV2.cpp` (22 `LoadObject`) və `DominoPresentationAudio.cpp`: matç zamanı ilk dəfə yüklənən aktivləri matç başlamazdan əvvəl `FStreamableManager` ilə asinxron preload et. Davranış dəyişməsin; testlər keçsin.
- **G7 (1.7):** turnir client inteqrasiyası: `UDominonlineTournamentSubsystem::OnTournamentMatchLaunchRequested`-i production kodunda online match axınına bağla (mövcud online join yolunu istifadə et), `DominonlineTournament*` faylları. Backend-də turnir matçı yaratmaq lazımdırsa — RESULT-da tələbi yaz, Opus/Codex edəcək.
  - **G7 routing müqaviləsi (Codex O5 Host, supervisor QƏBUL, 22.11).** Tam mətn: `RESULT_CODEX_BACKEND.md` → "### Gemini / G7 üçün routing müqaviləsi". Yalnız 2x2 turnirlər.
    1. `get_match_routing({tournament_match_id})` → `session.host` Worker hostname-dir. `session.port = 8443` yalnız Worker transport markeridir: real bağlantı standart 443-də HTTPS/WSS ilə gedir, `:8443`-ə və UE UDP serverinə qoşulma. DO `matchId` `session.id`-nin tiresiz formasıdır.
    2. Status `ready` / `players_connecting` / `in_progress` olanda `request_match_join({match_session_id: session.id})` çağır.
    3. `POST https://<host>/tournament-sessions/<session.id>/join` göndər: `Authorization: Bearer <JWT>`, body `{"join_token":…, "encryption_token":…}`. Seat, team və user göndərmə.
    4. Sonra `POST …/ticket` (`{}`) et, ardınca `wss://<host>/tournament-sessions/<session.id>/ws` ünvanına JWT və `X-WebSocket-Ticket` ilə qoşul. Join → ticket → upgrade 30 saniyə içində tamamlanmalıdır.
    5. `GET /snapshot`, `POST /action`, `GET /result` və WS mesajları mövcud v1 protokoludur. Lobby-də seat/ready/start göndərmə, server 4 oyunçu qoşulanda özü başladır. UE AES açarını Worker-ə göndərmə.
    6. Hədəf 6 qələbədir (main qərarı).
- **G8 (3.1):** 1000+ simvolluq tək sətirli C++ faylları (`DominonlineTournament*` və b.) clang-format/əl ilə oxunaqlı formata sal — **yalnız formatlama**, məntiq dəyişməz. Başqa agentin toxunduğu fayllar istisna. Böyük faylların bölünməsi: yalnız RESULT-da plan.
- **G9 (1.4 client tərəf, PRIORITET — G3-dən əvvəl et):** Supabase yeni xəta kodları qaytarır: `achievement_not_earned` / `daily_task_not_earned` (supervisor yeniləməsi 22.11 — son sahə adları: achievement üçün `matches`, `matches_needed`, `wins`, `wins_needed`, `online_only`; daily üçün `matches_today`, `matches_needed`, `wins_today`, `wins_needed`, `online_only`; offline matçlar da sayılır, `online_only=true` olanda yalnız online) və `gift_sender_too_new`. `DominonlineDailySubsystem.cpp`, `DominonlineAccountServices.cpp` (gift) və UI mətnində bunları tanı, oyunçuya Azərbaycanca aydın mesaj göstər (məs. "Bu mükafat üçün 2 online matç lazımdır (0/2)"). `DominoDailyTest.cpp`-yə test əlavə et. Detallar: `RESULT_OPUS_ECONOMY.md` → O2.
- **G10 (offline coin, G9-dan sonra):** kompüterə qarşı matç başlayanda `begin_offline_match()` çağır, bitəndə `finish_offline_match(match_id, won)` — server coin verir (10 coin, gündə maks 15 mükafat, min 3 dəq). Offline/şəbəkəsiz başlanan matç üçün coin verilmir (yalnız mesaj). Yeni xəta kodlarını (`offline_match_too_short`, limit və s. — dəqiq siyahı `RESULT_OPUS_ECONOMY.md`) Azərbaycanca göstər. Testlər.
  - RPC-lər: `begin_offline_match()` → `{match_id, started_at}`; `finish_offline_match(p_match, p_won)` → `{finished, duplicate, match_id, won, rewarded, reward_event_id, paid_today, daily_paid_limit}`. `rewarded=true` olanda mövcud axınla `claim_my_match_reward(reward_event_id,'normal')` (10 coin + 5 XP). `rewarded=false` → "Bugünkü offline coin limiti doldu (15/15)".
  - Xətalar: `offline_auth_required`, `offline_match_invalid`, `offline_match_not_found`, `offline_match_cancelled`, `offline_match_expired`, `offline_match_too_short` (+`seconds_left`).
- **G9 qeydi:** cavab sahələri — achievement: `matches`, `matches_needed`, `wins`, `wins_needed`, `online_only`; daily: `matches_today`, `matches_needed`, `wins_today`, `wins_needed`, `online_only` (`online_only=true` → "online matç" sözünü göstər).
- **G11 (1.5 client):** `DominoOnlineTransport.cpp:~24` 2-dən çox otaq sətrini rədd edir. Limiti 20-yə qaldır (serverin `ROOM_LIST_LIMIT` default-u), UI siyahısı 20 otağı göstərə bilsin (scroll). Testi yenilə. Server hələlik 2 göndərir — köhnə client-lərlə uyğunluq üçün.
- **G4 (2.1):** istifadəçi venue/Android config işini commit edəndən **sonra**. O vaxta qədər atla.

## Opus economy (Supabase + `Web/admin/`)
- **O5 (1.7 backend):** turnir matçlarının avtomatik start olunması: `pg_cron` və ya Worker cron ilə — G7-nin tələbinə uyğun. Worker tərəfi lazımdırsa Codex-ə tapşırıq yaz.
- **O6 (2.6.2):** admin paneli: oyunçu ban/unban, turnir idarəsi, `coin_reward_rules` redaktəsi — Supabase RPC-ləri (admin rolu yoxlaması ilə) + `Web/admin/index.html` UI + SRI.
- **O7 (2.5):** telemetriya: Sentry vs Firebase Crashlytics müqayisəsi, UE 5.8 Android inteqrasiya planı və istifadəçinin edəcəyi addımlar (hesab, DSN/google-services.json). Kod yalnız istifadəçi hesab/açar verəndən sonra.

## Supervisor
- Hər RESULT bölməsini əvvəlki kimi yoxla, `REVIEW_<KIM>.md`-ə əlavə et.
- **3.3 iddiasını yoxla:** `DominoOnlineEndpoint.cpp:55-70` Windows/iOS Shipping-də online-ı bloklayırmı? Nəticəni `REVIEW_SUPERVISOR_NOTES.md`-ə yaz.
- Hər şey bitəndə `Docs/Audit-2026-11-22/FINAL_REPORT.md`: auditin hər bəndi → status (bağlandı / səhv iddia / istifadəçi qərarı lazımdır).

## İstifadəçi qərarı lazım olanlar (heç kim icra etməsin)
- `Content/Polyphoria/` (1.1 GB) silinməsi — əvvəl istifadə yoxlaması, sonra istifadəçi təsdiqi.
- `PILOT_MAX_ACTIVE_MATCHES` artırılması, deploy, `supabase db push`.
- G4 Android qrafika — açıq venue/config işi commit olunandan sonra.
