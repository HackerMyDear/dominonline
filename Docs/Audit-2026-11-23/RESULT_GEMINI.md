# Nəticə: Gemini — Wave 6 Təhlükəsizlik (S-K2, S-K4, S-M2, S-GUEST, S-K5)

Tarix: 2026-11-23  
Mənbə: `Docs/Audit-2026-11-23/WAVE6_TASKS.md` (Müqavilələr M1–M4).  
Qeyd: Headless rejimdə işlənib (shell/terminal yoxdur). Commit, push, deploy, `supabase db push` və UE build edilməyib (Opus icra edəcək). Yalnız Gemini-nin sahib olduğu fayllara toxunulub.

---

## S-K2 — Hesab silmə (`delete_my_account`)

### Nə edildi
- `public.tournament_participants.user_id` sütunu `NULL`-a icazə verəcək şəkildə dəyişdirildi və `auth.users(id)` FK-sı `ON DELETE SET NULL` edildi. Beləliklə `tournament_matches` (`participant_a_id`, `participant_b_id`, `winner_participant_id`) və `tournaments.champion_participant_id` FK-ları silmə zamanı pozulmur.
- `dominonline_private.cosmetic_purchase_receipts.coin_transaction_id` və `public.gift_transactions.coin_transaction_id` FK-ları `NO ACTION`-dan `ON DELETE SET NULL`-a keçirildi ki, `auth.users → profiles → coin_transactions` kaskadı zamanı silmə sırasından asılı FK xətası yaranmasın.
- `dominonline_private.foundation_get_tournament_details`, `dominonline_private.get_tournament_details` `LEFT JOIN public.profiles` istifadə edir (silinmiş oyunçu `"Silinmiş oyunçu"` / `"deleted_player"` kimi göstərilir); `dominonline_private.finalize_tournament_rewards` `user_id IS NULL` olan anonimləşdirilmiş iştirakçıları xətasız ötürür.
- `public.delete_my_account(confirmation text)` silmədən əvvəl:
  1. oyunçunun bütün `public.tournament_participants` sətirlərini anonimləşdirir (`user_id = null`, `metadata || {"deleted_account": true}`);
  2. `dominonline_private.online_match_results.rating_changes` JSONB massivindəki oyunçu UUID-sini silir (`user_id: null, deleted: true`);
  3. `delete from auth.users where id = caller` çağırır (qalan cədvəllər — `profiles`, `fvb_match_players`, `offline_matches`, `push_devices`, `push_prefs`, `friendships`, `room_invites`, `player_ratings`, `player_bans`, `ad_reward_grants` və s. — kaskadla silinir).

### Fayllar
- `supabase/migrations/20261123100000_account_deletion_tournaments.sql`

### Testlər
- `supabase/tests/wave6_security.sql` (§5): kosmetika alışı, push cihazı, onlayn matç nəticəsi və tamamlanmış turnir (bracket + `champion_participant_id` FK) sonrası `delete_my_account('DELETE_MY_ACCOUNT')` uğurla keçir; `auth.users`, `profiles`, `push_devices`, `fvb_match_players` silinir; `tournament_participants.user_id` NULL olur; bracket, champion və `get_tournament_details` (`"Silinmiş oyunçu"`) qorunur; `online_match_results.rating_changes`-də UUID qalmır.

---

## S-K4 — Ban (M1 + M3)

### Nə edildi
- **M1:** `dominonline_private.get_player_access(p_user uuid)` və `public.get_player_access(p_user uuid)` RPC-si yaradıldı (yalnız `service_role`). Cavab müqaviləyə tam uyğundur: `{ "banned": bool, "banned_until": timestamptz|null, "anonymous": bool, "exists": bool }`. Həm `dominonline_private.player_bans`, həm də `auth.users.banned_until` yoxlanır.
- **M3:** `dominonline_private.is_user_banned(uuid)` helper-i əlavə olundu və bütün oyunçu caller yollarına qoşuldu:
  - `dominonline_private.social_caller()` (dostluq, presence, otaq dəvəti, masa hədiyyəsi);
  - `dominonline_private.daily_caller()` (`security definer` edildi: gündəlik bonus/tapşırıq, nailiyyət, offline matç, reklam grant-ı, push, reytinq);
  - `dominonline_private.friend_room_caller()` (`create_friend_room`, `list_friend_rooms`, `join_friend_room`, `update_friend_room`, `close_friend_room`);
  - `claim_own_match_reward`, `get_my_match_reward`, `gift_cosmetic`, `lookup_gift_recipient`, `get_my_gifts`, `mark_gift_read`, `purchase_own_cosmetic`, `equip_own_cosmetic`, `unequip_own_cosmetic`, `register_for_tournament`, `withdraw_from_tournament`, `get_my_rating`.

### Fayllar
- `supabase/migrations/20261123110000_ban_and_guest_access.sql`

### Testlər
- `supabase/tests/wave6_security.sql` (§1–§2): `get_player_access` icazələri (`anon`/`authenticated` rədd, `service_role` icazə) və cavab formatı; ban olunmuş oyunçunun daily, offline, ad grant, social, friend-room, rating, match reward claim/lookup, gift və shop RPC-lərindən rədd olunması; ban müddəti bitəndən sonra həmin RPC-lərin yenidən işləməsi.
- `supabase/tests/run-local-social.cjs`: lokal `auth.users` mock cədvəlinə `banned_until timestamptz` əlavə edildi ki, mövcud sosial test runner-i yeni `social_caller()` ilə xətasız işləsin.

---

## S-M2 — Onlayn nəticə (M2)

### Nə edildi
- `public.record_online_match_result(p_result jsonb)` yeniləndi:
  - Dublikat yoxlaması (`online_match_results.match_id`, advisory lock altında) `matchId` format yoxlamasından dərhal sonra, bütün digər yoxlamalardan **əvvəl** gəlir.
  - Silinmiş (profili olmayan) oyunçu artıq `result_unknown_player` xətası yaratmır: o, ödənişsiz və reytinqsiz keçilir, `unpaid_users`-də qaytarılır, qalan oyunçular normal hesablanır.
  - Anonim (qonaq) oyunçu matçda iştirak edə bilir: heç vaxt reward event, coin, XP almır, `fvb_match_players`-ə düşmür, reytinqi dəyişmir və `unpaid_users`-də qaytarılır. Matçda ≥1 anonim oyunçu varsa, bütün matç **reytinqsiz** olur; qeydiyyatlı oyunçular mövcud qaydaya görə coin alır.
  - `mode: "friends_vs_bots"` payload və cavab müqaviləsi qorunub; köhnə `online` cavablarında `mode` açarı əlavə olunmayıb.
- `dominonline_private.register_match_reward` (`20261123110000` içində): anonim istifadəçi üçün event yaratmır və `NULL` qaytarır.

### Fayllar
- `supabase/migrations/20261123120000_online_result_m2.sql`
- `supabase/migrations/20261123110000_ban_and_guest_access.sql` (`register_match_reward`)

### Testlər
- `supabase/tests/wave6_security.sql` (§3–§4): `register_match_reward` anonim üçün `NULL` qaytarır və event yaratmır; qonaqlı onlayn matç (reytinqsiz, qonaq `unpaid_users`-də, 3 qeydiyyatlıya 3 event); qonaqlı `friends_vs_bots`; silinmiş oyunçulu matç (xətasız, 3 qalan oyunçu reytinq + mükafat alır); dublikat yoxlamasının digər yoxlamalardan əvvəl işləməsi.

---

## S-GUEST — Qonaq dost otağı və iqtisadiyyat qorunması (M4)

### Nə edildi
- Friend-room RPC-ləri (`create_friend_room`, `list_friend_rooms`, `join_friend_room`, `update_friend_room`, `close_friend_room`) `friend_room_caller()` ilə anonim (qonaq) istifadəçiləri qəbul edir (ban olunmamışdırsa).
- Bütün mükafat, iqtisadiyyat və sosial RPC-ləri anonimi rədd edir və ya ödəmir: `begin_offline_match`, `finish_offline_match`, `get_my_daily_status`, `claim_daily_reward`, `claim_daily_task`, `get_my_achievement_claims`, `claim_achievement`, `get_my_ad_status`, `begin_ad_reward`, `get_ad_reward`, `confirm_ad_reward`, `claim_my_match_reward`, `get_my_match_reward`, `register_match_reward`, `gift_cosmetic`, `lookup_gift_recipient`, `get_my_gifts`, `mark_gift_read`, `purchase_cosmetic_with_coins`, `equip_cosmetic`, `unequip_cosmetic`, `register_for_tournament`, `withdraw_from_tournament`, `get_my_rating`, bütün sosial və push RPC-ləri.

### Fayllar
- `supabase/migrations/20261123110000_ban_and_guest_access.sql`

### Testlər
- `supabase/tests/wave6_security.sql` (§3): qonaq dost otağı yaradır, yayımlayır, ikinci qonaq siyahıda görür və qoşulur; eyni qonaq offline begin/finish, daily, achievement, ad grant, social, shop, gift və match reward claim RPC-lərindən rədd olunur.

---

## S-K5 — Məxfilik və razılıq (Web + Android + C++)

### Nə edildi
- **`Web/privacy/index.html`:**
  - Tarix `23 noyabr 2026` olaraq yeniləndi.
  - **FCM (Push bildirişlər)** sətri əlavə edildi: FCM tokeni, platforma (Android), dil (locale); məqsəd (dost dəvəti, turnir başlanğıcı, gündəlik xatırlatma); logout və hesab silmə ilə dərhal silinmə; oyunda **Parametrlər → Bildirişlər** bölməsində söndürmə.
  - **Qonaq rejimi və anonim sessiya** bölməsi yeniləndi (dost otağı üçün müvəqqəti Supabase Anonymous Sign-In; coin, XP, reytinq, push və sosial funksiyalar qonaq üçün bağlıdır).
  - 2-ci bölmədə Google Firebase bəndinə Cloud Messaging (FCM) əlavə edildi; 4-cü bölmə və ingiliscə xülasə real retention-a (anonimləşdirilmiş turnir bracket/tarixçə, UUID silinməsi, push token silinməsi) uyğunlaşdırıldı.
- **`Web/account-deletion/index.html` və `Web/assets/pages/account-deletion.js`:**
  - Mətn real retention-a uyğunlaşdırıldı: silinən məlumatlara push tokenləri, dostluqlar və reytinq əlavə edildi; turnir cədvəllərinin (`"Silinmiş oyunçu"`) və onlayn matç tarixçəsinin (UUID-siz) anonimləşdirilməsi açıq yazıldı.
- **Android UMP Privacy Options (`Source/Dominonline/DominonlineAds_Android.xml`, `DominonlineAdsSubsystem.h/.cpp`):**
  - `DominonlineAds_Android.xml`: `DominonlineAdsInitIfAllowed()` yerinə `DominonlineReevaluateConsentOnUi(boolean fromPrivacyOptions)` yazıldı.
  - `dominonlineAdsInitialized` və `dominonlineAdsReady` ayrıldı; `AdsReady` erkən return-u Privacy Options sonrası yenidən qiymətləndirməni bloklamır.
  - Hər Privacy Options bağlanışında:
    1. `AndroidThunkJava_DominonlineTelemetrySetConsent(canRequest)` həmişə çağırılır (TCF Purpose 1 `DominoFirebase_Android.xml` içində yenidən yoxlanır);
    2. `DominonlineDropCachedAdsOnUi()` çağırılır (`dominonlineConsentGeneration++`, `dominonlineRewarded = null`, `dominonlineInterstitial = null`, in-flight load-lar generasiya ilə atılır, C++-a 2/7 hadisələri ilə keşin sıfırlandığı bildirilir);
    3. `canRequest == true` olduqda yeni razılıqla reklamlar yenidən yüklənir; `canRequest == false` olduqda `dominonlineAdsReady = false` olur və reklam yüklənmir/göstərilmir.
  - `UDominonlineAdsSubsystem::ReevaluateConsent(bool bCanRequestAds)` əlavə edildi (`DominoTelemetry::SetAnalyticsConsent`, `bRewardedLoaded`/`bInterstitialLoaded` sıfırlanması, icazə varsa yenidən yükləmə, `Changed()`).

### Fayllar
- `Web/privacy/index.html`
- `Web/account-deletion/index.html`
- `Web/assets/pages/account-deletion.js`
- `Source/Dominonline/DominonlineAds_Android.xml`
- `Source/Dominonline/DominonlineAdsSubsystem.h`
- `Source/Dominonline/DominonlineAdsSubsystem.cpp`
- `Source/Dominonline/DominoTelemetryTest.cpp`

### Testlər
- `Source/Dominonline/DominoTelemetryTest.cpp`: yeni `Dominonline.Telemetry.Unit.ConsentReevaluationAndAdReset` C++ automation testi əlavə edildi (ilk `Ready` → consent true; `ReevaluateConsent(false)` → analytics false + keşlənmiş interstitial atılır və 4-cü matçda göstərilmir; təkrar `ReevaluateConsent(true)` → bloklanmır, analytics true + reklamlar yenidən yüklənir).
- SQL test runner-i yeniləndi: `supabase/tests/run-local-economy-audit.cjs` → `wave6_security.sql` əlavə edildi.

---

## İstifadəçi / Opus addımları
1. **Lokal SQL testlərini işə sal:**
   - `node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps`
   - `node supabase/tests/run-local-social.cjs Saved/GoogleSignin/pglite-deps`
2. **UE build + C++ automation testləri:**
   - `Dominonline.Telemetry.Unit.*` və `Dominonline.Ads.Unit.*` (xüsusən yeni `Dominonline.Telemetry.Unit.ConsentReevaluationAndAdReset`).
   - Android compile-only yoxlaması (`DominonlineAds_Android.xml` Java metodları və `AndroidThunkJava_DominonlineTelemetrySetConsent` çağırışı).
3. **Supabase Dashboard (M4):** Auth → Providers / Settings → **Anonymous sign-ins: ON** aktivləşdir.
4. **`supabase db push`:** yeni 3 miqrasiyanı tətbiq et (`20261123100000`, `20261123110000`, `20261123120000`).
5. **Firebase Hosting deploy:** yenilənmiş `Web/privacy/` və `Web/account-deletion/` səhifələrini dərc et.
6. **Google Play Console → Data safety:** FCM push tokeni (Device or other IDs / App functionality) əlavə et; fiziki Android cihazda (EEA/test GDPR) **Parametrlər → Reklam məxfiliyi** ilə razılığı geri götürüb Analytics + reklamların sıfırlanmasını yoxla.
