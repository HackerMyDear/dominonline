# Dominonline: 3 müstəqil auditin birləşmiş planı (23.11.2026)

## Necə aparıldı
- **Gemini 4 Neon** (`agy`, medium): oxu-yalnız. Headless rejimdə shell icazəsi olmadığından, ona backend, son 19 miqrasiya, client-in ən böyük 40 faylı və Quick Play, Push, Ads və Web fayllarının siyahısı verildi.
- **Codex** (GPT 6.2 Sol, medium): `read-only` sandbox-da bütün repo.
- **Opus** (bu thread): öz auditi. Bundan əlavə, digər iki auditin ən ağır iddialarını kodla ayrıca yoxladı. Aşağıda **✔** kodla təsdiqlənib, **≈** ehtimallıdır (tam yoxlanmayıb), **✘** iddia səhvdir deməkdir.
- Heç bir fayl dəyişdirilməyib, build olmayıb, commit edilməyib. Xam audit mətnləri repoda deyil, Claude-un müvəqqəti qovluğundadır.
- Əsas götürülən baza: `Docs/Audit-2026-11-22/FINAL_REPORT.md`. Orada "bağlandı" yazılan bəndlər yalnız düzəlişin natamam olduğu yerdə təkrarlanır.

Mənbə qısaltmaları: **C** = Codex, **G** = Gemini, **O** = Opus.

---

## 1. Kritik: buraxılışdan əvvəl mütləq düzəlməlidir

| # | Problem | Mənbə | Status | Sübut | Düzəliş |
|---|---|---|---|---|---|
| K1 | **Onlayn matç coin və XP-si heç vaxt verilmir.** Server `register_match_reward` ilə `pending` hadisə yaradır, amma client onu yalnız offline finish-dən sonra soruşur (`RequestCompletedMatchReward`). Onlayn matçın sonunda claim çağırılmır. Nəticədə 22.11 auditinin 1.2 bəndi ("online coin") praktikada işləmir. | C, O | ✔ | `DominonlineRewardSubsystem.cpp:197` (yeganə çağırış), `20261008122058_reward_coin_economy_foundation.sql:100-143`, `20261122150000_friends_vs_bots_daily_limit.sql:228` | Onlayn nəticə ekranında authoritative `matchId` ilə `get_my_match_reward` → claim et. Nəticə Supabase-ə hələ çatmayıbsa, gözlə və təkrar soruş. Başa çatmamış mükafatlar üçün "mükafat qutusu" (bax Ə1). |
| K2 | **Turnirdə iştirak etmiş oyunçu hesabını silə bilmir.** `delete from auth.users` participant-ı cascade ilə silir, amma `tournament_matches` və champion FK-ları participant-a `NO ACTION` ilə bağlıdır, ona görə silmə FK xətası ilə dayanır. Bu, Google Play-in hesab silmə tələbini pozur. | C | ✔ | `20261101180000_self_service_account_deletion.sql:27`, `20261009032618_tournament_foundation.sql:30,66-68`, `20261009070308_tournament_match_integration.sql:9` | Silmədən əvvəl participant-ı anonimləşdir (`user_id` NULL / "silinmiş oyunçu"). Bracket və champion qeydləri qalsın. Turnir sonrası silmə üçün regresiya testi yaz. |
| K3 | **Quick Play-də "xəyal" oyunçu bütün otağı dondurur.** Ticket-in ömrü JWT ömrü qədərdir (~1 saat) və presence lease yoxdur. Tətbiq bağlansa və ya Back basılsa, cancel getmir. Matç yalnız bütün insanlar qoşulanda başlayır, qoşulma deadline-ı yoxdur, `leave_match` qadağandır. Nəticədə qalan oyunçular 3 dəqiqə ilişir və aktiv matç slotu tutulur. | C, G, O | ✔ | `QuickPlayQueue.ts:363` (`expiresAt: auth.expiresAt`), `:322` (həmişə `cancelled` qaytarır), `MatchDurableObject.ts:913-922`, `DominoMainMenuWidget.cpp:1372-1394` (Back cancel etmir, G) | 10–15 s-lik yenilənən presence lease (status poll-u lease-i uzadır). Matç tapıldıqdan sonra 15–20 s qoşulma deadline-ı: gəlməyən oturacaq bota çevrilsin, ya da otaq təmiz bağlansın. Cancel real vəziyyəti qaytarsın. Back düyməsi `CancelQuickPlay` çağırsın. |
| K4 | **Ban dərhal təsir etmir.** `admin_set_player_ban` sessiyaları silir, amma ES256 JWT-lər Worker-də lokal yoxlanır. Ban yalnız Quick Play növbəsinə girişdə yoxlanır. Ban olunmuş oyunçu token bitənədək (≤1 saat) matçlara, hədiyyə və sosial RPC-lərə çıxış saxlayır. | C, G | ✔ | `20261122130100_admin_moderation_rewards.sql:70-93`, `SupabaseTokenVerifier.ts:39`, `QuickPlayQueue.ts:101` | Worker admission-da (ticket, join, ws) qısa TTL keşli ban yoxlaması əlavə et, aktiv lease-ləri ləğv et. SQL caller helper-lərində (`social_caller`, `daily_caller`) `player_bans` yoxlaması olsun. |
| K5 | **Məxfilik və razılıq (Play blocker).** (a) Privacy səhifəsində FCM və push token (token, platforma, locale) yazılmayıb. (b) UMP Privacy Options-da razılıq geri götürüləndə Analytics və reklamlar yenidən qiymətləndirilmir (`AdsReady` artıq true olduğu üçün init erkən qayıdır). | C, G | ✔ (b ≈) | `Web/privacy/index.html:24-56`, `DominonlineAds_Android.xml:71,166`, `DominonlineAdsSubsystem.cpp:444-452` | Privacy-yə FCM bölməsi əlavə et. Hər privacy dəyişikliyində `SetAnalyticsConsent` çağır, köhnə razılıqla yüklənmiş reklamları at. Data safety formunu yenilə. |

## 2. Yüksək

| # | Problem | Mənbə | Status | Sübut | Düzəliş |
|---|---|---|---|---|---|
| Y1 | **AdMob SSV: mükafat sahələri imzasız hissədən oxunur.** `params` bütün query-dən qurulur, ona görə `&signature=...` sonrasına əlavə edilən `custom_data` və `user_id` istifadə olunur. Canlıda `ADMOB_REWARDED_AD_UNITS` allowlist-i var və gündəlik ladder limiti (25/50/75) var. Ona görə real risk **orta**dır, amma allowlist boşalsa birbaşa sui-istifadə mümkündür. | C, O | ✔ | `AdMobSsv.ts:45-55,171-175` | Sahələri yalnız imzalı prefiksdən parse et, təkrar və əlavə parametrləri rədd et. |
| Y2 | **Silinmiş bir hesab bütün masanın nəticəsini bloklayır.** `result_unknown_player` idempotency yoxlamasından **əvvəl** gəlir. Forwarder outbox bitənədək təkrar cəhd edir, digər 3 oyunçu reytinq və coin itirir. | C | ✔ | `20261122150000_friends_vs_bots_daily_limit.sql:174-183`, `ResultForwarder.ts:63` | Əvvəl dublikat yoxlaması gəlsin. Silinmiş oyunçunu "unpaid" kimi keç, qalanları ödə. |
| Y3 | **Push sistemi yarımçıqdır (client + outbox).** (a) Android-də `FirebaseMessagingService` yoxdur, ona görə token rotasiyası və foreground push itir. (b) Logout `unregister`-i gözləmir, buna görə çıxmış oyunçuya push gedir. (c) Qeydiyyat cavabsız "uğurlu" sayılır və retry yoxdur. (d) `get_push_prefs` heç çağırılmır, prefs cihaza bağlıdır. (e) Kateqoriya söndürüləndə növbədəki bildirişlər yenə gedir. (f) Lease ID olmadığından dublikat göndəriş mümkündür. (g) 19:00 daily reminder kütləsi FIFO-da invite və turnir push-larını boğur (tick-də cəmi 20 sətir). | C, G | (a,c,d,g ✔; b,e,f ≈) | `DominoFirebase_Android.xml:104-328`, `DominoPushSubsystem.cpp:343,504-567`, `DominonlineAccountSubsystem.cpp:706-813`, `push_notifications.sql:156,185,297-349`, `PushSender.ts:30` | `PUSH_SENDING=on`-dan **əvvəl** bir paketdə: messaging service, ack-dan sonra keş, prefs hydrate, claim-də prefs yoxlaması, lease ID, prioritet (invite > turnir > daily) və bir tick-də vaxt büdcəsi ilə bir neçə batch. |
| Y4 | **Cihaz saatı fərqi onlayn oyunu sındırır.** Ticket yoxlaması `ExpiresAt > UtcNow+65s` şərtini yoxlayır. Saatı 5 s-dən çox geri olan telefonda bütün onlayn matçlar `ticket_response_invalid` alır. Saat 90 s irəlidirsə, dost otaqları və dəvətlər gizlənir. | G | ≈ | `DominoTransportSubsystem.cpp:556`, `DominonlineFriendRoomSubsystem.cpp:66`, `DominonlineSocialWidget.cpp:402` | Server vaxt offset-i (`serverTime`/`Date` header) kalibrə et və nisbi TTL ilə yoxla. |
| Y5 | **Masa hədiyyəsi və props: təkrar istifadə və RPC gücləndirilməsi.** Hədiyyə qəbzi matç və alıcıya bağlı deyil, ona görə eyni qəbz başqa masada və ya başqa alıcıya göstərilə bilir (yalnız kosmetik). Saxta `table_gift` UUID-ləri hər dəfə service-role RPC çağırır (dəqiqədə 120-yə qədər, mənfi keş yoxdur). | C, G | ✔ (qəbz) ≈ (rate) | `table_cosmetic_verification.sql:28`, `MatchDurableObject.ts:533-579,734-744,1378-1409` | Yoxlamanı `(match, recipient)`-ə bağla. Socket başına limit (məs. 10/dəq) və mənfi nəticə keşi əlavə et. |
| Y6 | **Worker marşrutlaşdırma xətaları.** (a) `GET /matches`-də bir xarab DO bütün otaq siyahısını 503 edir. (b) Proxy `fetch` `await` olunmur, ona görə async xətalar strukturlu handler-dən yayınır. (c) Create xətasında rezervasiya buraxılmır. | C, G | ✔ | `worker.ts:109-117,120-136,207` | `Promise.allSettled` istifadə et, xarab DO-nu ötür. `return await`, create-də try/finally ilə cancel. |
| Y7 | **Offline (kompüterə qarşı) mükafat itə bilir.** Begin RPC account busy olanda düşür. Finish şəbəkə xətasında yenidən göndərilmir (retry yanlış yola gedir). | C, G | ≈ | `DominoPlayerController.cpp:1553`, `DominonlineRewardSubsystem.cpp:135-147,171-200,272` | Completion ID və qələbə flag-ini finish uğurlu olana qədər saxla (idempotentdir). Begin-i profil yenilənəndə də təkrarla. |
| Y8 | **Dost otağı giriş açarları ötürülə biləndir.** Parol və dəvətlə girişdə bütün otaq üçün eyni reference və AES açarı qaytarılır. Bir dəfə girən oyunçu sonradan da girə bilir. Anonim (qonaq) JWT-lər də dost otağı yarada və qoşula bilir. | C, G | ✔ (anon) ≈ (açar) | `player_hosted_friend_rooms.sql:51,203`, `DominonlineSecureGameInstance.cpp:170` | İstifadəçiyə bağlı, birdəfəlik qısa ticket-lər tətbiq et. Qonaqlara icazə verilib-verilməməsi məhsul qərarıdır (bax Q2). |

## 3. Orta

| # | Problem | Mənbə | Sübut | Düzəliş |
|---|---|---|---|---|
| O1 | Gündəlik tapşırıq: UI lokal baza ilə hesablayır, server isə hesab üzrə. Başqa cihazda və ya gün ərzində əvvəl oynanan matç claim-i gizlədir. | C | `DominonlineDailySubsystem.cpp:227`, `verified_achievement_task_claims.sql:98` | Daily status-da server progress-i qaytar. |
| O2 | Extension vote deadline-dan sonra da qəbul olunur. | C | `MatchEngine.ts:285,412,515` | Vote-dan əvvəl vaxtı keçmiş deadline-ı həll et. |
| O3 | Turnir nəticəsi sessiya bitən anda ilişə bilər: expiry-də retry dayanır. | C | `MatchDurableObject.ts:132-174` | Bitmiş nəticə üçün ayrıca retry pəncərəsi. |
| O4 | Quick Play client: köhnə token ilə sonsuz poll. `BeginOnlineRoom` qaytardığı false nəzərə alınmır, ona görə "Matç tapıldı" ekranında ilişir. HTTP lambda-sı xam `this` tutur. | C, G | `DominoQuickPlaySubsystem.cpp:54-69,221,369-524` | Tokeni hər sorğuda account-dan al. 401-də refresh et və ya bitir. Ümumi axtarış deadline-ı. Lambda-da weak ptr. |
| O5 | Quick Play-də `bot_seats`/`isBot` client-ə çatmır: `publicState` göndərmir, protokol allowlist-i rədd edir. | G | `MatchEngine.ts:622-649`, `DominoTransportProtocol.cpp:157,384` | Sahəni əlavə et (köhnə client-lər üçün opsional). |
| O6 | Venue yükləmələri resume olmur və hash yoxlaması completion callback-də gedir. `/venues/*` endpoint-ində limit yoxdur. | C, G | `DominoVenueContent.cpp:450-532`, `VenueContent.ts:33-60` | Range + ETag ilə resume, async hash, CDN cache header. |
| O7 | HS256 başlıqlı saxta token Supabase `/user`-ə çıxış sorğusu yaradır. | G | `SupabaseTokenVerifier.ts:74-101` | Rotasiya bitibsə, HS256-nı flag ilə söndür. |
| O8 | Ad (display name) JWT-nin `user_metadata`-sından gəlir. Bu sahəni oyunçu özü dəyişə bilir və o, `profiles` qaydalarından keçmir (taklid və təhqir riski). | O | `SupabaseTokenVerifier.ts:118-121`, `worker.ts:131` | Adı service RPC ilə `profiles`-dən götür (roster refresh artıq var). |
| O9 | Finalizasiya uğursuz olanda yalnız log qalır, observability isə söndürülüb. Dead-letter və alert yoxdur. | C, O | `MatchDurableObject.ts:442`, `wrangler.jsonc:52` | R2/D1 dead-letter və backlog alert-i. Observability-ni aç (FINAL_REPORT-da açıq qalıb). |
| O10 | Feedback rate limit-də race: eyni anda gələn sorğular 5/saat limitini keçir. | C | `site_content_admin.sql:109` | Advisory lock və ya sayğac cədvəli. |
| O11 | Turnir widget-i açıq olanda hər 5 s-də 2 RPC çağırır, fonda belə dayanmır. | G | `DominonlineTournamentWidget.cpp:1310-1331` | Gizli və ya fonda olanda poll-u dayandır, interval 15–30 s. |
| O12 | FCM data-da `invite_id` itir: deep link dəvətin özünə yox, dost siyahısına aparır. | G | `PushSender.ts:138`, `push_notifications.sql:232` | `invite_id`-ni ötür. |
| O13 | Repoda `PILOT_MAX_ACTIVE_MATCHES` default 1-dir. Canlı local config-də 20-dir. G bunu "kritik" yazıb, amma real problem default-un repoda yanlış olmasıdır. | G, O | `wrangler.jsonc:45`, `policy.ts:44` | Deploy guard explicit dəyər tələb etsin. Buraxılışda dəyər yük testinə görə seçilsin. |

## 4. Aşağı
- Leaderboard: tab dəyişəndə köhnə cavab yeni başlığın altına yazıla bilir (C, `leaderboard.js:36-52`).
- Profil redaktoru sessiya yoxdursa çökür və 0 sətir yeniləndikdə də "saxlandı" deyir (C, `profile.js:44`).
- Admin feedback həll/sil xətaları göstərilmir (C, `admin.js:148`).
- Hesab silmə mesajı "bütün məlumat silindi" deyir, amma reytinq JSON-unda UUID-lər qalır (C). Mətni və ya retention-u uyğunlaşdır.
- Banner URL-i üçün client-də `https:` yoxlaması yoxdur (G; CSP qoruyur).
- Matç sonunda həmişə deaktiv "REKLAM … ƏLÇATAN DEYİL" düyməsi görünür (G, `DominonlineRewardWidget.cpp:236`).
- Client admin ekranında 6 "Tezliklə" sətri var, amma admin artıq veb-dədir (G).
- `register_push_device` başqasının FCM tokenini öz hesabına köçürə bilir (O, token məxfi olduğu üçün risk aşağıdır).
- Köhnə dedicated-server RPC-si (`match_server_command`) hələ `anon`-a açıqdır. Proof ilə qorunur, amma artıq istifadə olunmursa, səthi bağla (O, `encrypted_transport_recovery.sql:70`).
- Cron hər dəqiqə turnir scheduler-ini çağırır (O; xərc və Supabase yükü).

## 5. Yarımçıq və ya qoşulmamış
- **`friends_vs_bots` rejimi** yalnız SQL-dədir. Worker və client onu göndərmir (C, G). Ya tam qoş (otaq yaradılması, bot oturacaqları, nəticə tag-i), ya da qərar verilənə qədər SQL branch-i olduğu kimi saxla.
- **Admin-də `rewarded_enabled` toggle-ı ölüdür**: `get_my_match_reward` `ad_available:false` qaytarır (G).
- **Turnir routing-i** hələ `8443` port marker-i ilə işləyir (C, G; köhnə açıq bənd).
- **`Dominonline.Reward.Visual` testi** hələ fail olur (köhnə açıq bənd).
- **`PUSH_SENDING` və `QUICKPLAY`** canlı local config-də yoxdur, `QUICKPLAY_QUEUE` binding-i də yoxdur. Client isə push qeydiyyatını aktiv edir (C). Flag-lər bir sırada açılmalıdır (bax §8).

## 6. Rədd edilən və ya düzəldilən iddialar
- **G-K1 "Locked hand-dan sonra uduzan komandanın partnyoru başlayır, kritik bug"**: kod belədir, amma `DOMINO_RULES_CONTRACT.md:17`-də bu davranış qayda kimi yazılıb ("otherwise acting seat's teammate"). Worker və UE eynidir. Bu bug yox, **qayda sualıdır** (Q1).
- **G #30 "`NotifyMatchCompleted` heç çağırılmır"**: ✘ yanlışdır, `DominoMatchEndWidget.cpp:46`-da çağırılır.
- **G-K5 "pilot limiti 1"**: yalnız repo default-u üçün doğrudur, canlıda 20-dir (O13).
- **C-1 AdMob**: düzəliş lazımdır, amma canlı allowlist və gündəlik limit olduğu üçün "Yüksək"dən aşağı real riskdir.

## 7. Auditlərin üst-üstə düşdüyü yerlər
| Mövzu | C | G | O |
|---|---|---|---|
| Quick Play no-show, xəyal ticket, cancel | ✔ | ✔ | ✔ |
| Ban JWT bitənə qədər işləmir | ✔ | ✔ | |
| Privacy/UMP razılığın geri götürülməsi | ✔ | ✔ | |
| Push client yarımçıqdır (onNewToken, retry, prefs) | ✔ | ✔ | |
| `friends_vs_bots` qoşulmayıb | ✔ | ✔ | |
| Venue resume yoxdur | ✔ | ✔ | |
| Onlayn mükafat claim-i yoxdur | ✔ | | ✔ |
| Hesab silmə və turnir FK | ✔ | | |
| Saat fərqi, sosial RPC gücləndirilməsi | | ✔ | |

Ən dəyərli fərq: Codex server və DB axınlarını (mükafat, silmə, nəticə) daha dərin izlədi. Gemini isə client UX və Android tərəfini (saat, Back düyməsi, push service) daha yaxşı tutdu.

## 8. Nə əlavə etmək olar (dəyər sırası ilə)
1. **Ə1. Mükafat qutusu**: claim edilməmiş onlayn və offline mükafatlar menyuda görünsün (K1 və Y7-ni həm də UX ilə bağlayır).
2. **Ə2. Matç sonunda "Yenidən oyna" və "Dost əlavə et"**: eyni masa ilə rematch, boş yerə bot. Retention üçün ən güclü addımdır.
3. **Ə3. Matça qayıt**: tətbiq ölərsə, açılışda "Matça qayıt" banneri (aktiv `matchId` qısa müddət saxlanır).
4. **Ə4. Server vaxtı offset-i**: Y4-ü kökündən həll edir.
5. **Ə5. Prioritetli push** (Y3g) və gündəlik push kampaniyasının ayrıca növbəsi.
6. Roadmap-də olanlar: bot dərin axtarışı (2.4.1), "1v1 Bazar", turnir hədəfinin konfiqurasiyası.
7. Kəsişən regresiya testləri: turnirdən sonra hesab silmə, SSV imzalı sahə izolyasiyası, Quick Play no-show, razılığın geri götürülməsi, onlayn mükafat claim-i.

## 9. Təklif olunan iş sırası (Wave 6)
Rollar layihə qaydasına görədir. Hər agent yalnız öz fayllarına toxunur.

**Faza A: P0, kiçik və təhlükəsiz düzəlişlər**
- *Opus (Supabase):* K2 anonimləşdirmə və test. Y2 dublikat yoxlaması əvvələ keçir. K4 SQL ban yoxlaması helper-lərdə. Push SQL hissəsi (Y3 d,e,f,g): prioritet, lease, prefs. O10.
- *Codex (Worker):* Y1 SSV parse. K3 server tərəfi (presence lease, qoşulma deadline-ı və bot-fill, real cancel cavabı). K4 Worker ban keşi. Y6. O2. O3. O7. Y5 rate və mənfi keş.
- *Gemini (UE client):* K1 onlayn claim axını. K3 client tərəfi (Back → cancel, token refresh, `BeginOnlineRoom` nəticəsi). K5b razılığın yenidən qiymətləndirilməsi. Y7. Y3 a,b,c,d (messaging service, logout sırası, ack, prefs). Y4 saat offset-i. O5.
- *İstifadəçi və ya Opus (Web):* K5a privacy FCM bölməsi, hesab silmə mətni, kiçik veb düzəlişləri.

**Faza B: yoxlama**
- Serial Worker testləri, PGlite iqtisadiyyat suite-i, UE editor və Android compile, yeni regresiya testləri.
- Telefonda: onlayn matç coin, Quick Play no-show, razılığın geri götürülməsi.

**Faza C: buraxılış sırası** (istifadəçi təsdiqi ilə)
1. `db push`;
2. Worker deploy (flag-lər off);
3. yeni client;
4. staging-də `QUICKPLAY` və `PUSH_SENDING` açılır;
5. Data safety yenilənir.

**Faza D: əlavələr**: Ə1 → Ə2 → Ə3.

## 10. İstifadəçinin qərarı lazım olan suallar
- **Q1.** Bağlanmış ("balıq") əldə uduzan komanda olanda növbəti əli kim başlayır? Hazırda vuran oyunçunun partnyoru başlayır, yəni yenə uduzan komanda. Azərbaycan qaydası belədir, yoxsa qazanan komanda başlamalıdır?
- **Q2.** Qonaq (anonim) oyunçular dost otağı yarada və ona qoşula bilsinmi? Sosial funksiyalar hazırda qonaqlara bağlıdır, dost otaqları isə açıqdır.
- **Q3.** `friends_vs_bots` bu buraxılışa daxildirmi, yoxsa sonraya qalır?
