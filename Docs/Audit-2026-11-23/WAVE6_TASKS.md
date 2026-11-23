# Wave 6: auditin P0 düzəlişləri + "Dostla botlara qarşı" + qonaq dost otağı

Tarix: 23.11.2026. Mənbə: `MERGED_PLAN.md` (K1–K5, Y1, Y2), istifadəçi qərarları (23.11):
- 5 kritik problem düzəlsin;
- qonaqlar dost otağı aça bilsin, amma o oyundan **coin, XP, reytinq gəlməsin**;
- "Dostla botlara qarşı" (C12/G16) bu buraxılışa daxildir;
- yeni oyun növləri APK-da görünsün;
- "balıq"dan sonra kimin başlaması **dəyişmir**.

## Ümumi qaydalar
- **Yalnız öz fayllarına toxun** (aşağıda). Başqasının faylı lazımdırsa, RESULT faylına yaz.
- **ETMƏ:** commit, push, deploy, `wrangler deploy`, `supabase db push`, APK paketləmə, UE build (Opus özü edəcək).
- Mövcud testləri pozma. Yeni davranışın hər biri üçün test yaz.
- Köhnə client-lər işləməyə davam etməlidir. Mövcud müqavilələri pozma, yalnız əlavə et.
- Oyunçu mətnləri Azərbaycanca, `DominoTextCatalog` üslubunda.
- Nəticəni yaz: Codex → `RESULT_CODEX.md`, Gemini → `RESULT_GEMINI.md` (bu qovluqda). Hər bənd üçün: nə edildi, fayllar, testlər, istifadəçi addımları.

## Fayl sahibliyi
- **Gemini (təhlükəsizlik):**
  - `supabase/migrations/` (yalnız yeni fayllar, `20261123...`);
  - `supabase/tests/`;
  - `Source/Dominonline/DominonlineAdsSubsystem.*`, `DominonlineAds_Android.xml`, `DominoTelemetry*`;
  - `Web/privacy/`, `Web/account-deletion/`, `Web/assets/pages/account-deletion.js`.
- **Codex (kod):** `Backend/CloudflareMultiplayerPoC/**` və `Source/Dominonline/**`-in qalan hissəsi.

## Müqavilələr (hər iki tərəf əməl edir)

**M1. Giriş statusu RPC-si (Gemini yaradır, Codex Worker-dən çağırır):**
- `public.get_player_access(p_user uuid) returns jsonb`. Yalnız `service_role` çağıra bilər. Wrapper `dominonline_private`-a yönlənir.
- Cavab: `{ "banned": bool, "banned_until": timestamptz|null, "anonymous": bool, "exists": bool }`.

**M2. Onlayn nəticə (`record_online_match_result`), əlavələr:**
- Dublikat yoxlaması (`online_match_results.match_id`) bütün yoxlamalardan **əvvəl** gəlir.
- Silinmiş (profili olmayan) oyunçu xəta yaratmır: o, ödənişsiz və reytinqsiz keçilir, qalanlar normal hesablanır.
- Anonim (qonaq) oyunçu matçda iştirak edə bilər. Ona **heç vaxt** reward event, coin, XP verilmir və reytinqi dəyişmir. Cavabda `unpaid_users` siyahısında qaytarılır.
  - Matçda ≥1 anonim oyunçu varsa, bütün matç **reytinqsizdir**. Qeydiyyatlı oyunçular mövcud qaydaya görə coin ala bilər.
- `mode: "friends_vs_bots"` payload-u `RESULT_OPUS_ECONOMY.md`-dəki "Codex üçün dəqiq payload (C12)" bölməsindəki kimidir, dəyişmir.

**M3. Ban:**
- Ban olunmuş oyunçu (`banned_until > now()`) bütün oyunçu RPC-lərindən rədd olunur. Bunu `social_caller`, `daily_caller` və friend-room caller yoxlamalarında et.
- Worker isə admission-da M1-i çağırır.

**M4. Qonaq sessiyası:**
- Qonaq dost otağı (player-hosted friend room və ya "Dostla botlara qarşı") açmaq və ya ona qoşulmaq istəyəndə client Supabase **anonymous sign-in** edir (`POST /auth/v1/signup`, boş body). Alınan sessiya yalnız dost otağı və bu otağın matçı üçün istifadə olunur.
- Qonaq rejimi açıq qalır, coin, mükafat, gündəlik və sosial ekranlar qonaq üçün bağlı qalır.
- Friend-room RPC-ləri anonim istifadəçini qəbul edir. Mükafat yolları (`daily_caller`, `social_caller`, `finish_offline_match`, `register_match_reward`) anonimi rədd edir və ya ödəmir.
- İstifadəçi addımı: Supabase Dashboard → Auth → Anonymous sign-ins: ON.

---

## Codex tapşırıqları

**C-K1. Onlayn matç mükafatı.**
- Onlayn (Worker) matç bitəndə client authoritative `matchId` ilə `RequestCompletedMatchReward` çağırsın, mükafat ekranı açılsın. Hazırda bu yalnız offline finish-dən sonra çağırılır (`DominonlineRewardSubsystem.cpp:197`).
- Nəticə Supabase-ə hələ çatmayıbsa (event yoxdur), 2s→5s→10s→20s ilə bir neçə dəfə yenidən soruş.
- Turnir və Quick Play matçları da bu axına daxildir. Bot və ya qonaq səbəbindən mükafat yoxdursa, uyğun mesaj göstər ("Botlarla matç — mükafat yoxdur" / "Qonaq rejimində mükafat yoxdur").

**C-K3. Quick Play no-show.**
- *Server:*
  - Ticket-ə presence lease əlavə et: `status` poll-u lease-i uzadır. 15 s poll olmasa, ticket silinir.
  - Matç tapıldıqdan sonra 20 s qoşulma deadline-ı qoy. Qoşulmayan insan oturacaqları bota çevrilir və matç başlayır. Heç bir insan qoşulmayıbsa, otaq bağlanır və slot dərhal buraxılır.
  - `cancel` real vəziyyəti qaytarsın: `cancelled` və ya `already_matched` (+ `room_id`).
- *Client:*
  - Quick Play panelində Back (Android Back daxil) `CancelQuickPlay` çağırsın.
  - Token hər sorğuda account subsystem-dən götürülsün. 401 olanda refresh et, alınmasa `Failed`.
  - Axtarışa ümumi deadline qoy: 90 s.
  - `BeginOnlineRoom` false qaytaranda `Failed` vəziyyətinə keç.
  - HTTP lambda-sında xam `this` əvəzinə weak pointer.

**C-K4. Worker-də ban.**
- Admission-da (`POST /matches`, `join`, `ticket`, `ws`, `/quickplay/join`, `tournament-sessions`) M1-i çağır.
- Nəticəni istifadəçi üzrə 60 s keşlə. `banned` → `403 player_banned`.
- RPC xətası olanda fail-open et (log yaz). Ban birbaşa Worker-in işini dayandırmamalıdır.
- Aktiv socket-də keşi yeniləyəndə ban görünsə, socket `4003 player_banned` ilə bağlansın.

**C-Y1. AdMob SSV.**
- `custom_data`, `user_id`, `transaction_id`, `ad_unit` yalnız imzalı prefiksdən parse olunsun.
- `signature`/`key_id`-dən sonra gələn hər parametr, eləcə də prefiksdəki təkrar parametrlər → `403 malformed`.
- Test: əlavə edilmiş `custom_data` rədd olunur.

**C12 + G16. "Dostla botlara qarşı".** Tam spesifikasiya `Docs/Audit-2026-11-22/WAVE4_TASKS.md`-dədir ("Wave 5 — Dostunla 2v2 botlara qarşı"), payload `RESULT_OPUS_ECONOMY.md` C12-dədir.
- *Worker:*
  - `friends_vs_bots` private otaq rejimi;
  - dost host-un komandasına oturur (partnyor oturacağı);
  - "Başla"da rəqib iki oturacağa bot oturur (C10 evristikası və gecikməsi);
  - nəticədə `mode` + `bot_seats`;
  - otaq public siyahıya düşməsin.
- *Client:*
  - ana menyuda "Dostla botlara qarşı" düyməsi;
  - otaq ekranında "Dostu dəvət et" + "Başla (botlarla)";
  - bot oturacaqlarında "Bot" adı;
  - 60 s-də dost gəlmədisə "Dost gəlmədi";
  - matç sonunda "Reytinq dəyişmir" və `unpaid_users` üçün "Bugünkü mükafat limiti doldu".
  - Analytics: `fvb_start`, `fvb_friend_joined`, `fvb_end`.
- Worker flag-i: `FRIENDS_VS_BOTS` (`wrangler.jsonc`-də `"off"`). Off olanda endpoint 404, client düyməni "Tezliklə" kimi göstərir.

**C-GUEST. Qonaq dost otağı (M4).**
- Qonaq üçün dost otağı və "Dostla botlara qarşı" girişləri açıq olsun, anonymous sign-in ilə.
- Qonaqda coin və mükafat ekranı açılmasın.
- Matç sonunda "Qonaq rejimində coin verilmir. Hesab yarat və qazan" mesajı göstər.

**C-VIS. Yeni rejimlər görünsün.**
- Ana menyunun əsas sırasında bu düymələr görünsün:
  - "Sürətli oyun";
  - "Dostla botlara qarşı";
  - "Təlim" (interaktiv tutorial).
- Server flag-i bağlıdırsa (404), düymə gizlənməsin: deaktiv vəziyyətdə "Tezliklə" yazısı ilə görünsün.
- Testlər: düymələrin mövcudluğu və 404 vəziyyəti.

**C-Y2.** Worker tərəfində dəyişiklik lazım deyil (SQL düzəlişi Gemini-dədir). Yalnız `ResultForwarder` `result_unknown_player`-i sonsuz retry etməsin.

Testlər:
- `npm run check`;
- serial `node --test` (`--test-concurrency=1`), hamısı keçməlidir;
- UE automation testləri yaz. Build-i Opus edəcək.

---

## Gemini tapşırıqları (təhlükəsizlik)

**S-K2. Hesab silmə.**
- `delete_my_account` silmədən əvvəl oyunçunun bütün `tournament_participants` sətirlərini anonimləşdirsin: `user_id` NULL-a icazə ver, ya da sentinel istifadə et. Bracket, champion və match FK-ları qorunsun.
- Silmə heç bir FK-da dayanmasın: rating JSON-dakı UUID-ləri, `fvb_match_players`, `online_match_results` və digər qalıq istinadları yoxla.
- Test: bracket yaradılmış və bitmiş turnirdən sonra silmə uğurlu olur, bracket tam qalır.

**S-K4. Ban (M1 + M3).**
- `get_player_access` RPC-si.
- Bütün caller helper-lərində ban yoxlaması.
- Testlər: ban olunmuş oyunçu hədiyyə, daily, friend-room, claim RPC-lərindən rədd olunur. Ban bitəndən sonra yenidən işləyir.

**S-M2. Onlayn nəticə.**
- `record_online_match_result`-a M2 dəyişiklikləri: dublikat əvvəldə, silinmiş oyunçu, anonim oyunçu.
- `register_match_reward` anonim istifadəçiyə event yaratmasın.
- Testlər.

**S-GUEST.**
- Friend-room RPC-ləri anonim istifadəçini qəbul etsin.
- Mükafat və iqtisadiyyat RPC-lərinin hamısı anonimi rədd etsin. Hamısını yoxla: offline begin/finish, daily, achievement, ad grant, gift, shop.
- Testlər.

**S-K5. Məxfilik və razılıq.**
- `Web/privacy`: FCM bölməsi (token, platforma, dil; məqsəd; logout/hesab silmə ilə silinmə; parametrlərdə söndürmə) və qonaqlar üçün anonim sessiya.
- `account-deletion` mətnini real retention-a uyğunlaşdır.
- Android: UMP Privacy Options bağlananda razılıq **hər dəfə** yenidən qiymətləndirilsin:
  - `DominoTelemetry::SetAnalyticsConsent` çağırılsın;
  - razılıq geri götürülübsə, yüklənmiş reklam obyektləri atılsın və yenisi razılıqla yüklənsin.
  - `AdsReady` erkən return bunu bloklamasın.
- Test (C++ automation, mümkün qədər).

Test qeydi: SQL testləri `supabase/tests/run-local-economy-audit.cjs` (PGlite) üslubunda olsun. Opus onları işə salacaq.
