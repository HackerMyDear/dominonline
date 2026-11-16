# Reklam planı — 2026-11-05

Şəbəkə: **Google AdMob**. Əvvəlcə yalnız Android-də; iOS hələ dayanıb. Banner yoxdur. "Reklamsız" paket sonra ayrıca iş olacaq.

## Qərarlar

| Yer | Növ | Qayda |
|---|---|---|
| **Pulsuz coin** | Mükafatlı video | Gündə 3 dəfə, pilləkənlə: **25 → 50 → 75** (gündə ən çox 150). Gün Bakı vaxtı ilə dəyişir. Yalnız hesabı olanlar üçündür. |
| **Gündəlik bonus x2** | Mükafatlı video | Bugünkü bonus alınandan sonra bir dəfə təklif olunur. Reklama baxan oyunçu həmin bonus qədər yenə coin alır. |
| **Matçlar arası** | Tam ekran (interstitial) | Yalnız kompüterlə matçlardan sonra çıxır. İlk 3 matçda çıxmır, sonra hər 3-cü matçdan sonra gəlir. İki reklam arasında ən az 3 dəqiqə keçməlidir. Reklam oyunçu nəticə ekranından çıxanda göstərilir: "Yenidən oyna" və ya "Əsas menyu" basılanda. Onlayn, turnir və dost otağı matçlarında heç vaxt çıxmır. Qonaqlara da göstərilir. |

Pilləkən rəqəmləri serverdə, `public.ad_reward_ladder` cədvəlində saxlanır. Dəyişmək üçün yeni build lazım deyil.

## Təhlükəsizlik: coin-i yalnız server verir

Oyun "reklama baxdım" desə belə, buna inanılmır. Coin yalnız Google-un imzaladığı server-side verification (SSV) gələndə verilir.

1. Oyun `begin_ad_reward('free_coins' | 'daily_double')` çağırır. Server limiti yoxlayır və bir **grant id** qaytarır.
2. Oyun mükafatlı reklamı açır. SSV seçimlərinə `userId = Supabase user id` və `customData = grant id` qoyulur.
3. Oyunçu reklamı sona qədər izləyir. Google bizim Worker-in `/ads/admob-ssv` ünvanını imzalı sorğu ilə çağırır.
4. Worker imzanı Google açarları ilə yoxlayır (ECDSA P-256, `verifier-keys.json`). Sonra service role ilə `confirm_ad_reward(...)` funksiyasını çağırır.
5. Supabase sorğunu kilid altında işləyir. Bugünkü limit, pilləkən pilləsi və bir dəfəlik `transaction_id` yoxlanılır. Sonra `apply_coins(..., 'ad_reward', 'ad:<grant>')` coin-i yazır.
6. Oyun `get_ad_reward(grant)` ilə nəticəni gözləyir, sonra profili yeniləyir və "+50 coin" göstərir. SSV gecikərsə, oyunçuya "Coin tezliklə hesabına düşəcək" yazılır. Server coin-i onsuz da verir.

Saxta müştəri `begin_ad_reward` çağıra bilər, amma imzalı SSV olmadan coin almır. Eyni SSV-ni təkrar göndərmək də heç nə vermir.

## Memarlıq və iş bölgüsü

**Claude:**
- `supabase/migrations/20261105150000_rewarded_ads.sql` və PGlite testi.
- Worker: `src/ads/AdMobSsv.ts`, `worker.ts`-də marşrut, testlər.
- `DominonlineAdsSubsystem.*`, `DominonlineAdProvider.*`, `DominoInterstitialPolicy.*`.
- Android UPL `DominonlineAds_Android.xml`: AdMob, UMP razılıq forması, JNI.
- Hesab xidmətinə üç RPC, `Config/DefaultGame.ini`-də reklam vahidləri, vahid testləri.
- `Web/app-ads.txt`, məxfilik səhifəsi, bu sənəd.

**Codex** (`CODEX_ADS_PROMPT.md`):
- Gündəlik paneldə "Pulsuz coin" kartı və "x2" düyməsi.
- Matç sonu ekranında interstitial çağırışı.
- Parametrlərdə "Reklam məxfiliyi" düyməsi.
- `DominoTextCatalogAdsUi.inl` və UI testləri.

Codex yalnız `DominonlineAdsSubsystem.h` API-sindən istifadə edir.

## Sənin addımların (sahibin işi)

1. **AdMob hesabı:** https://admob.google.com açılır, Play Console ilə eyni Google hesabından istifadə olunur. Ödəniş və vergi məlumatları doldurulur.
2. **Tətbiq:** AdMob-da Apps → Add app → Android → "Published on Google Play?" sualına cavab verilir. Paket `com.poslandika.dominonline`-dur. Buradan **App ID** alınır (`ca-app-pub-XXXX~YYYY`).
3. **İki reklam vahidi** yaradılır:
   - **Rewarded** "Pulsuz coin". Reward: `1 coin` (məbləğ fərq etmir, server özü təyin edir).
     - Server-side verification açılır.
     - Callback URL: `https://dominonline-secure-pilot.poslandika.workers.dev/ads/admob-ssv`.
   - **Interstitial** "Matç sonu".
4. ID-lər mənə göndərilir. Mən onları `Config/DefaultGame.ini` faylına yazacağam. O vaxta qədər Google-un test ID-ləri işləyir.
5. **Razılıq mesajı:** AdMob → Privacy & messaging → **GDPR** mesajı yaradılıb dərc olunur. Bu, Avropa istifadəçiləri üçün məcburidir.
6. **Bloklama (tövsiyə):** AdMob → Blocking controls → Sensitive categories. Burada qumar, tanışlıq və spirtli içki reklamları bağlanır.
7. **app-ads.txt:** `Web/app-ads.txt`-dəki `pub-` ID dəyişdirilir və sayt yenidən yüklənir. Bu fayl Play Store-dakı "Website" domeninin kökündə olmalıdır.
8. **Play Console:**
   - App content → Ads → **"Yes, contains ads"**.
   - Data safety → **Advertising ID** və "Device or other IDs" qeyd olunur. Məqsəd "Advertising", toplanma "Collected, shared with AdMob" kimi göstərilir.
   - Target audience 13+ olmalıdır, uşaqlar üçün deyil.
9. **Worker secret-ləri:**
   - `ADMOB_SSV=on` qoyulur.
   - `ADMOB_REWARDED_AD_UNITS` = rewarded vahidinin ID-si.
   - `SUPABASE_SERVICE_ROLE_KEY` artıq mövcuddur.
   - Deploy-u mən hazırlayacağam, sənin icazənlə.

Test qeydi: Google-un test vahidlərində SSV gəlmir. Coin axınını uçdan-uca yoxlamaq üçün sənin rewarded vahidin və telefonun AdMob-da **test cihazı** kimi qeyd olunmalıdır.

## Vəziyyət — 2026-11-16

- Hamısı commit olunub (push yox): `42dac69` backend/SSV, `0951648` klient+Android, `a82d156` UI, `09e8649` 1-set + BILLING + versionCode 3, `b3bd13a` sayt.
- Play internal testing: versionCode 3 (1.0.0-beta.1). Növbəti yükləmə `StoreVersion=4` olmalıdır.
- Telefon testi: Pulsuz coin videosu OK, reklamdan sonra qayıdış OK. Gözlənilir: 1-set oyunun sonu, 4-cü komputer oyunundan sonra tam ekran reklam.
- **Coin axını telefonda sübut olundu (2026-11-16 11:48 UTC):** real rewarded video → Google SSV → Worker 200 → `ad_reward_grants` `granted` (step 1, 25 coin, sonra step 2, 50 coin) → `coin_transactions` `ad_reward` +25 və +50.
  - Sahib `SUPABASE_SERVICE_ROLE_KEY` secret-ini qoydu. İlk açar Supabase-dən 401 alırdı, yenidən qoyulandan sonra işlədi.
  - Worker `03e78ca9` (commit `488e777`): `sb_secret_` açarları yalnız `apikey` başlığında göndərilir; 503-ün mərhələsi loga yazılır. Geri qaytarma: `c912bdf9`.
  - Açar qoyulmamışdan əvvəlki 10:50–11:38 grant-ları `pending` qalıb, bir saatdan sonra vaxtı keçir. Bu gözləniləndir.
- Sahibin qalan işləri: AdMob test cihazları, Supabase-də köhnə trycloudflare redirect URL-ni silmək, Play App content formaları (cavablar `GOOGLE_PLAY_BETA_CHECKLIST.md` sonunda), ekran şəkilləri (`Saved/StoreAssets`, sonra DEV nişanı olmayan Shipping şəkilləri ilə əvəz), closed testing (12+ tester, 14 gün, Azərbaycan), Play açılanda AdMob-da tətbiqi mağaza ilə əlaqələndirmək.

## Vəziyyət — 2026-11-07

**Hazırdır və yoxlanılıb (Claude):**

| Hissə | Sübut |
|---|---|
| Supabase migration `20261105150000_rewarded_ads.sql` | PGlite-da 18/18 yoxlama keçdi: `node supabase/tests/run-local-rewarded-ads.cjs Saved/GoogleSignin/pglite-deps`. Gündəlik testlər də 8/8 keçdi. |
| Worker `/ads/admob-ssv` | 7/7 test keçdi (`test/admob-ssv.test.ts`): imza, saxtalaşdırma, açarın dəyişməsi, təkrar, server xətası. `tsc --noEmit` təmizdir. |
| Unreal alt sistem, Android körpüsü, konfiqurasiya | Editor build keçdi. `Dominonline.Ads.*` 5/5 keçdi, hesab və gündəlik vahid testləri keçdi. Regression 57/57 keçdi. |
| Məxfilik səhifəsi, `app-ads.txt` | `Web/privacy/index.html`-də reklam bölməsi var. `app-ads.txt`-də `pub-` ID sənin hesabın açılanda dəyişdiriləcək. |

**Hələ edilməyib:**
- **UI hazırdır və qəbul olunub.** Codex yazdı (`CODEX_ADS_REPORT.md`), Claude yoxladı. `Dominonline.Ads.*` 8/8 keçdi (2026-11-07, Claude yenidən işə saldı). Bir düzəliş edildi: mükafat anında panel "gündəlik mükafatlar əlçatan deyil" yazmır.
- **Android kodu kompilyasiya olunur** (2026-11-07, `Dominonline Android Development`). C++ və Gradle/Java keçdi. APK-nın içində yoxlanıldı: `AD_ID` icazəsi, real App ID, `AdActivity`, Java metodları, ixrac olunmuş JNI simvolu. Bu build-də yeni cook işləməyib, APK-da köhnə data faylı var, ona görə o, telefonda yoxlamaq üçün yaramır.
- **Telefonda heç nə yoxlanmayıb:** reklamın açılması, UMP razılıq forması, reklamdan sonra oyuna qayıtma, coin axını. Bunun üçün cook olunmuş test APK-sı və qoşulu telefon lazımdır.
- **Migration-lar production-dadır** (2026-11-05, sahibin icazəsi ilə): `20261104160000` (gündəlik bonus), `20261104170000` (reytinq), `20261105120000` və `20261105130000` (sosial), `20261105150000` (reklam). Əvvəl dry-run edildi, sonra push. Yoxlama:
  - `confirm_ad_reward` yalnız service role üçündür;
  - oyunçu RPC-ləri yalnız `authenticated` üçündür;
  - pilləkən 25/50/75-dir;
  - ledger və `apply_coins` `ad_reward`-u qəbul edir;
  - grant cədvəlində RLS aktivdir.
- **Worker deploy olunub** (2026-11-05). Versiya `27f7b83b-fa92-4b12-8ba1-4e71444a9204`, `ADMOB_SSV=on` və rewarded vahid allowlist-dədir. Əvvəlki versiya `2da71751-05a9-44be-a86f-12dc02747d7c` idi, geri qaytarmaq üçün: `wrangler rollback 2da71751-05a9-44be-a86f-12dc02747d7c --config wrangler.pilot.local.jsonc`. Worker testləri 169/169 keçdi. AdMob URL yoxlaması Google-un real imzası ilə uğurlu oldu.
- **Worker-də `SUPABASE_SERVICE_ROLE_KEY` secret-i yoxdur.** Onu sahib özü qoymalıdır. Açar qoyulmayana qədər SSV real grant-lara 503 qaytarır və Google onları sonra yenidən göndərir.
- Sayt (`https://dominonline-az.web.app`) yeni məxfilik səhifəsi və `app-ads.txt` ilə dərc olunub. Play Console-da "Website" sahəsi bu domen olmalıdır.
- Tətbiq Play mağazası ilə əlaqələndirilməyib, ona görə statusu "Sınırlı reklam sunumu"dur. Bu, tətbiq Play-də açıq yayımlananda edilir.

## AdMob — 2026-11-05 quruldu (Claude, brauzerdə)

| Nə | Dəyər |
|---|---|
| Publisher | `pub-1140210803072152` |
| App ID | `ca-app-pub-1140210803072152~8017704664` (`com.poslandika.dominonline`) |
| Rewarded "Pulsuz coin" | `ca-app-pub-1140210803072152/8173829366`, mükafat: 1 `coin`. SSV: `https://dominonline-secure-pilot.poslandika.workers.dev/ads/admob-ssv` (yoxlanılıb) |
| Interstitial "Matç sonu" | `ca-app-pub-1140210803072152/3033805443` |
| GDPR mesajı "Dominonline GDPR" | Dərc olunub. İngiliscə, məxfilik linki `https://dominonline-az.web.app/privacy/`, "Do not consent" düyməsi 34 regionun hamısında aktivdir, ən çox istifadə olunan 158 reklam tərəfdaşı seçilib. |

ID-lər `Config/DefaultGame.ini`-də və `Web/app-ads.txt`-dədir. Development build-lər yenə Google-un test vahidlərini istifadə edir. Shipping/beta build real vahidləri işlədir. Ona görə beta-nı telefonda yoxlamazdan əvvəl telefon AdMob → Ayarlar → **Test cihazları**-na əlavə edilməlidir, yoxsa öz reklamına baxmaq "invalid traffic" sayıla bilər.

