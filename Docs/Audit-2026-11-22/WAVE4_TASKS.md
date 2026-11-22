# 4-cü dalğa: Roadmap Faza 1 (Quick Play, Tutorial, Push bildirişlər)

Tarix: 22.11.2026.
Mənbə: `Docs/22.11.2026 NEON Auidit.MD` → HİSSƏ 2, Faza 1.
Faza 1-in 4-cü bəndi (Crashlytics/Analytics) 3-cü dalğada bitib.
Qərarları Opus (auditor) verib, istifadəçi səlahiyyət verib. Sual yaranarsa ən təhlükəsiz variantı seç və RESULT faylında yaz.

## Ümumi qaydalar
- **Yalnız öz fayllarına toxun.** Başqa agentin faylı lazımdırsa, tələbi RESULT-a yaz.
- **Etmə:** commit, push, deploy, `supabase db push`, APK/AAB paketləmə, Play-ə yükləmə.
- **Testlər.** Hər yeni davranış üçün test yaz. Mövcud testlər keçməlidir.
- **UE build:** `-NoUBA`, maksimum 2 paralel; ilişsə, PCH-ı `cat` ilə keşə al.
- **Worker testləri:** serial işlət (`--test-concurrency=1`).
- **Köhnə client-lər işləməyə davam etməlidir.** Buna görə yalnız yeni endpoint/RPC əlavə et, mövcud müqavilələri dəyişmə.
- **Yeni funksiyalar default olaraq bağlı olsun:**
  - Worker flag-ləri: `QUICKPLAY=off`, `PUSH_SENDING=off`;
  - client CVar: `dom.QuickPlay`, `dom.Tutorial`, `dom.Push`. Default 1 olsun, amma server flag-i bağlıdırsa düymə görünməsin.
- **Nəticəni yaz:** `RESULT_<KIM>.md`-ə `## Wave 4 — <ID>` başlığı ilə. Hər bölmədə bunlar olsun: nə edildi, fayllar, test nəticəsi, istifadəçi addımları.
- **Mətnlər:** bütün oyunçu mətnləri Azərbaycanca və mövcud `DominoTextCatalog` üslubunda.

## Müqavilələr (hamı bunlara əməl edir)

### A. Quick Play (Worker ↔ client)
- `POST https://<worker>/quickplay/join`
  - Header: `Authorization: Bearer <JWT>`. Body: `{}`.
  - Cavab: `{ "ticket_id": "<uuid>", "status": "searching" }`.
- `GET /quickplay/status?ticket=<id>`
  - Axtarış gedirkən: `{ "status": "searching", "waited_s": n }`.
  - Matç tapılanda: `{ "status": "matched", "room_id": "...", "join": {…mövcud otaq join payload-u…} }`.
  - Və ya: `{ "status": "expired" }`.
- `POST /quickplay/cancel` → `{ "status": "cancelled" }`.
- **Reytinq pəncərəsi:**
  - ±150-dən başlayır və hər 5 saniyədə +100 genişlənir;
  - 4 nəfərlik matç (2x2), mövcud online qaydaları;
  - 15 saniyəyə dolmazsa, boş yerlərə **server botu** oturur. Bot C7 deterministik evristikasını istifadə edir.
- **Bot olan matçlar:**
  - Nəticə payload-una `bot_seats: number[]` əlavə olunur.
  - İnsan sayı 2-dən azdırsa: reytinq dəyişmir və online coin verilmir. Client "Botlarla matç — mükafat yoxdur" mesajı göstərir.
  - İnsan sayı 2 və ya çoxdursa: mövcud online axın, amma bot oturacaqları reytinqə daxil deyil.
- **PilotGuard:** bot matçları da aktiv matç limitinə sayılır. Limit doludursa, `status: "busy"` qaytar.

### B. Push bildirişlər (Supabase ↔ Worker ↔ client)
- **Client RPC-ləri:**
  - `register_push_device(p_token text, p_platform text, p_locale text)`;
  - `unregister_push_device(p_token text)`;
  - `set_push_prefs(p_friends bool, p_tournaments bool, p_daily bool)`.
- **Bildiriş növləri:**
  - `friend_invite`: dost masaya dəvət edir;
  - `tournament_start`: qeydiyyatdan keçdiyin turnir 10 dəqiqəyə başlayır;
  - `daily_reminder`: gündəlik bonus yanmaq üzrədir. Bakı vaxtı 19:00-da, son 7 gündə aktiv olub bu gün girməyənlərə.
- **Məhdudiyyətlər:**
  - bir oyunçuya gündə maksimum 2 bildiriş (`friend_invite` istisna, onun limiti saatda 5);
  - sakit saatlar 23:00–09:00 Bakı vaxtı.
- **Outbox:**
  - Cədvəl: `dominonline_private.push_outbox`.
  - Worker cron hər dəqiqə `dominonline_private.claim_push_batch(p_limit int)` çağırır (service_role). Cavab: `[{id, token, platform, kind, title, body, data}]`.
  - Göndərəndən sonra `dominonline_private.complete_push_batch(p_results jsonb)` çağırır. Nəticələr: `sent`, `invalid_token` (token silinir), `retry`.
- **FCM data payload-u:** `{ "kind": "...", "target": "tournament:<id>" | "room:<id>" | "daily" }`. Client bildirişə toxunanda uyğun ekranı açır.

## Opus (Supabase: `supabase/migrations/` yeni fayllar, `supabase/tests/`)
- **O8 — Push backend.** B müqaviləsi üzrə bunlar:
  - cədvəllər: `push_devices`, `push_prefs`, `push_outbox`;
  - RLS: oyunçu yalnız öz cihazlarını görür;
  - client RPC-ləri;
  - 3 producer:
    - mövcud sosial dəvət RPC-sinə trigger;
    - turnir tick-inə trigger;
    - `pg_cron` ilə gündəlik xatırlatma;
  - limitlər və sakit saatlar;
  - `claim/complete_push_batch` (yalnız service_role).
  - Testlər: limit, sakit saat, prefs söndürülüb, invalid token, idempotent claim.
- **O9 — Bot matç nəticəsi.** Online nəticə finalizasiyası `bot_seats`-i qəbul etsin:
  - insan sayı < 2 → reytinq və coin yoxdur, nəticə qeyd olunur;
  - bot oturacaqları reytinqə daxil deyil.
  - `bot_seats` göndərməyən köhnə Worker axını eyni qalsın.
  - Testlər.
- **O10 — Quick Play profili.** `dominonline_private.get_quickplay_profile(p_user uuid)` → `{rating, matches, banned}` (service_role). Ban olunmuş oyunçu Quick Play-ə buraxılmır.

## Codex (Worker: `Backend/CloudflareMultiplayerPoC/`)
- **C10 — Quick Play.** A müqaviləsi:
  - Növbə Durable Object-də saxlanır (`QuickPlayQueue`, tək region).
  - Reytinq O10 ilə gəlir. O10 hələ yoxdursa, interfeysi mock et.
  - 15 saniyədə bot doldurulur. Server botları mövcud auto-move evristikası ilə oynayır. Bot gedişi 0.6–1.8 saniyə gecikmə ilə olsun. Hidden-hand məxfiliyi qorunmalıdır.
  - Nəticə payload-una `bot_seats` əlavə et.
  - `QUICKPLAY=off` olanda endpoint 404 qaytarır.
  - Testlər:
    - 4 insan;
    - 1 insan + 3 bot;
    - cancel;
    - pəncərənin genişlənməsi;
    - PilotGuard `busy`;
    - köhnə otaq axınının dəyişmədiyi.
  - Load testi (`npm run load`) əvvəl və sonra.
- **C11 — Push göndərici.**
  - Worker `scheduled` handler: B müqaviləsi üzrə `claim_push_batch` → FCM HTTP v1 → `complete_push_batch`.
  - Açar: `FCM_SERVICE_ACCOUNT` secret-i (JSON). OAuth JWT Worker-də WebCrypto ilə imzalanır, access token keşlənir.
  - `PUSH_SENDING=off` olanda heç nə göndərilmir.
  - Testlər mock FCM ilə: `sent`, `UNREGISTERED` → `invalid_token`, 429/5xx → `retry`.
  - İstifadəçi addımı: Firebase Console → Service account → JSON → `wrangler secret put FCM_SERVICE_ACCOUNT`.

## Gemini 4 Neon (UE C++: `Source/Dominonline/`, `DominoFirebase_Android.xml`)
Toxunma: `DominoVenues.*`, `DominoCharacterPresentation*`, `Dominonline.cpp`.

İş sırası: əvvəl G13 (heç kimdən asılı deyil), sonra G14, sonra G15.

- **G13 — Tutorial.**
  - **Nə vaxt açılır:** ilk açılışda (lokal flag) bir dəfə; sonra menyudan "Necə oynanılır" ilə yenidən açmaq olur.
  - **Matç:** offline, skriptli əllər. Məqsəd yalnız göstərməkdir: kompüterə qarşı coin axınını (`begin_offline_match`) çağırma, coin verilmir.
  - **Qaydalar:** oyunun **həqiqi** qaydalarını koddan oxu (GameMode və rules faylları) və yalnız onları öyrət. Audit "İlkin-13" və "balıq" deyir; kodda başqa cürdürsə, kod doğrudur.
  - **Addımlar:** 4–6 addım:
    - daş qoymaq;
    - uyğun uc;
    - pas/bazar (kodda necədirsə);
    - xal hesablanması;
    - matçın sonu.
  - **İnterfeys:** hər addımda vurğulanan daş və ox, qısa mətn; "Keç" düyməsi.
  - **Analytics:** `tutorial_start`, `tutorial_step` (step), `tutorial_complete`, `tutorial_skip`. Mövcud DominoTelemetry körpüsü ilə.
  - **Testlər:** skript deterministikdir; skip flag-i yazır; ikinci açılışda avtomatik başlamır.
- **G14 — Quick Play client (A müqaviləsi).**
  - Ana menyuda böyük "Sürətli oyun" düyməsi.
  - Axtarış ekranı: saniyə sayğacı və "Ləğv et". Ekran polling edir (2 saniyədə bir).
  - `matched` gələndə mövcud online join yolu ilə qoşulur.
  - Mesajlar: `busy` / `expired` / 404 → Azərbaycanca mesaj.
  - Bot oturacaqları "Bot" kimi göstərilir. İnsan sayı < 2 olarsa, matç sonunda "mükafat yoxdur" mesajı.
  - Analytics: `quickplay_start`, `quickplay_matched` (waited_s, bots), `quickplay_cancel`.
  - Testlər: mock transport ilə state machine.
- **G15 — Push client (B müqaviləsi).**
  - `DominoFirebase_Android.xml`-ə `firebase-messaging` əlavə et (BoM ilə). Bildiriş kanalları (`friends`, `tournaments`, `daily`) və ikon.
  - `POST_NOTIFICATIONS` icazəsi (Android 13+): **ilk açılışda soruşma**. İlk bitmiş matçdan sonra öz izah ekranımızı göstər, sonra sistem dialoqunu. İmtinadan sonra təkrar soruşma; parametrlərdə keçid olsun.
  - Token login-dən sonra və yeniləndikdə `register_push_device`-ə göndərilir, logout-da `unregister`.
  - Parametrlər ekranında 3 keçid (`set_push_prefs`).
  - Bildirişə toxunanda `data.target` uyğun ekranı açır.
  - Windows və iOS-da hamısı no-op.
  - Testlər: no-op körpü, token axını mock, deep link parser.
  - Android üçün yalnız kompilyasiya. Telefonda yoxlamanı RESULT-a "telefonda yoxlanmalı" kimi yaz.

## Supervisor
- Hər `## Wave 4` bölməsini yoxla: müqaviləyə uyğunluq, köhnə client uyğunluğu, testləri özün işə sal.
- Nəticəni `REVIEW_*.md`-ə yaz.
- Hamısı QƏBUL olanda `FINAL_REPORT.md`-ə "Wave 4" bölməsini əlavə et: deploy sırası və istifadəçi addımları.

## Wave 5 — "Dostunla 2v2 botlara qarşı" (istifadəçi istəyi, 22.11)
Başlama vaxtı: Wave 4 QƏBUL olandan sonra. Wave 4-ün Quick Play bot doldurmasını (C10) və O9 bot nəticəsini təkrar istifadə edir.

**Axın:**
1. Ana menyuda "Dostla botlara qarşı" düyməsi. O, mövcud private otaq axını ilə `mode: "friends_vs_bots"` otağı yaradır.
2. Dost mövcud dəvət ilə gəlir (push `friend_invite` da işləyir) və host-un komandasında oturur (partnyor oturacağı).
3. Host "Başla" basanda server rəqib komandanın iki oturacağına bot oturdur və matç başlayır.
   - Bot evristikası və gecikmə C10-dakı kimidir.
   - Dost 60 saniyədə qoşulmasa, host-a "Dost gəlmədi" mesajı göstərilir. Sonra host otağı bağlaya, ya da dəvəti təkrar göndərə bilər.

**Mükafat:**
- O9 qaydası: 2 insan bir komandada 2 bota qarşı oynayırsa, coin verilir, reytinq dəyişmir.
- **Əlavə (farm qorunması):** bu matçların coin-i offline ilə **ortaq gündəlik limitə** (15 ödənişli matç / Bakı günü) sayılır.

**Tapşırıqlar:**
- **Codex C12:** Worker-də `friends_vs_bots` otaq rejimi, partnyor oturacağının host komandasına bağlanması, start zamanı bot doldurulması, `bot_seats` nəticədə. Testlər. Köhnə client-lər bu rejimi görməməlidir (otaq siyahısına düşməsin).
- **Opus O11:** `friends_vs_bots` nəticələrinin coin-ini offline gündəlik limiti ilə ortaq sayğaca bağla. Testlər.
- **Gemini G16:** menyu düyməsi, otaq ekranında "Dostu dəvət et" + "Başla (botlarla)" düymələri, bot oturacaqlarında "Bot" adı, matç sonunda "Reytinq dəyişmir" mesajı. Analytics: `fvb_start`, `fvb_friend_joined`, `fvb_end`. Testlər.

## Wave 5 — G17: yeni giriş və yükləmə videosu (istifadəçi seçimi: oyunun öz kadrları)

**Problem:**
- `Content/Movies/Intro.mp4` (3 s) və `Loading.mp4` (4 s) 1280x720 ölçüdədir, bitrate təxminən 3 Mbps-dir. Telefonda bulanıq görünürlər.
- `Loading.mp4`-də DEV nişanı və HUD yazıları var.

**İş (Gemini):**
1. **Sequencer + Movie Render Queue.** Çayxana (CafeEnvironmentV2) içində yumşaq kamera hərəkəti:
   - Intro: masaya yaxınlaşma, domino daşları, sonda loqo kadrı. 4–6 saniyə.
   - Loading: qısa, hamar dövr edən (loop) kadr. Son kadr ilk kadra bağlansın. 4 saniyə.
2. **Təmiz görüntü:** HUD, DEV nişanı, debug yazıları, insan personajlarının qüsurlu pozaları olmasın. Yüksək keyfiyyət parametrləri: anti-aliasing, motion blur yumşaq.
3. **Render:** 1920x1080 PNG ardıcıllığı, 30 fps.
4. **Kodlama:** `tools/make_loading_videos.ps1`-i yenilə: H.264 High profile, CRF 18 və ya ~10 Mbps, `yuv420p`, `+faststart`, səssiz.
   - `IntroHold.png`-ni intro-nun son kadrından yenidən yarat (1920x1080).
   - Sequencer asset-lərini `Content/Cinematics/Branding/` altında saxla.
5. **Ölçü:** hər iki video birlikdə 15 MB-dan az olsun (APK ölçüsü).
6. **Yoxlama:**
   - `Dominonline.Branding.*` testləri keçir;
   - Windows standalone `-game`-də intro və loading oynayır;
   - 3 kadrı PNG kimi `Saved/VideoCheck/`-ə çıxar ki, supervisor keyfiyyətə baxsın.
7. Telefonda yoxlamanı RESULT-da "telefonda yoxlanmalı" kimi qeyd et.

**Variant B (istifadəçi istəyi: müqayisə üçün).** Gemini həm də öz video generasiyası ilə intro və loading-in ikinci versiyasını yaratsın.
- Mənbə: oyunun öz kadrları (yuxarıdakı render-dən götürülmüş təmiz kadrlar) image-to-video üçün istinad kimi verilsin. Belə olsa, görünüş oyuna bənzəyəcək.
- Ölçü minimum 1920x1080 olsun. Generasiya aşağı ölçüdə verirsə, RESULT-da yaz. Upscale ilə "1080p" kimi təqdim etmə.
- Mətn, loqo və hərflər AI ilə yaradılmasın, çünki təhrif olunur. Loqo sonda ffmpeg ilə üstə qoyulur.
- Fayllar: `Saved/VideoCheck/B_Intro.mp4`, `B_Loading.mp4`. `Content/Movies`-ə **qoyma**: istifadəçi A ilə B-ni müqayisə edib seçəcək.
- İstifadə olunan prompt-ları RESULT-a yaz.

## Sonrakı dalğalar (hələ başlama)
- **Faza 2:** Play Billing (IAP + server qəbz yoxlaması), daş skinləri, online masa örtüyü sinxronizasiyası, Season Pass. Billing Play Console-da məhsul yaradılmasını tələb edir (istifadəçi addımı).
- **Faza 3:** yeni rejimlər, spectator (`SPECTATOR_DESIGN.md`), klublar.
