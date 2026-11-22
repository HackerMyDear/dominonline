# Review: Gemini 4 Neon — UE client (1-ci dalğa: G1, G2)

Yoxlayan: Supervisor, 22.11.2026. `RESULT_GEMINI_CLIENT.md` yoxdur. Main sessiyanın göstərişi ilə diff birbaşa yoxlanıb. G3 və G4 bu dalğada yalnız plan tələb edirdi, plan RESULT-da olmadığı üçün wave 2 prompt-unda tələb olunur.

## Qərar: QƏBUL

## Sərhədlər
Bu gecə (01:30-dan sonra) `Source/` və `Config/` içində yalnız bu fayllar dəyişib:
- `DominoVenueContent.cpp` (02:12);
- `DominoVenueContent.h` (02:12);
- `DominoVenueContentTest.cpp` (02:13).

Qadağan fayllara (`DominoVenues.*`, `DominoCharacterPresentation*`, `Dominonline.cpp`, `Config/*`) toxunulmayıb. Orada görünən dəyişikliklər istifadəçinin əvvəlki işidir.

## Build və testlər (özüm yoxladım)
- Editor build (`-NoUBA -MaxParallelActions=2`) PCH-ın HDD-də ilişməsi səbəbindən 02:13-dən dayanmışdı. PCH faylını keşə aldım, build 02:47-də bitdi, `UnrealEditor-Dominonline.dll` yeniləndi. Build Gemini-nin son redaktəsindən sonra başlayıb.
- `tools/run_automation_filter.ps1 -Filter 'Dominonline.Venues'` → **8 succeeded, 0 failed**. Yeni testlər `Download.CorruptMarker` və `Download.CorruptCatalog` də daxildir.

## Kod yoxlaması
- **G1** `DominoVenueContent.cpp`:
  - Marker (`~157-203`): bütün sahələr `TryGet*` ilə oxunur. Pozuq marker → venue "yarımçıq" sayılır, qovluq silinir, yenidən yüklənə bilir.
  - Fayl adı `IsSafeVenueFileName` ilə yoxlanır, ölçü sonlu və müsbət olmalıdır.
  - Katalog (`~269-360`): pozuq entry atılır və `Warning` loglanır, digər venue-lar işləyir. Kök səviyyədə pozuq JSON və ya `build`/`venues` olmaması → `false` (hamısı Unavailable).
  - Path traversal hər iki yolda rədd olunur.
- **G2** `:36-48`: `VenueContentUrl=` / `VenueContentPlatform=` `#if !UE_BUILD_SHIPPING` ilə əhatə olunub.
- Davranış dəyişikliyi (qəbul olunur): `Offers.Reset()` indi parse-dan əvvəl çağırılır, ona görə build mismatch zamanı köhnə təkliflər qalmır.

## Qeydlər
- RESULT faylı yazılmayıb. Wave 2 prompt-u əvvəlcə 1-ci dalğa RESULT faylını tələb edir: dəyişiklik siyahısı, G3 plan (`sha256`), G4 analiz.
- Client-in açıq işləri (wave 2-yə əlavə, FINAL_REPORT-da izlənir):
  - `achievement_not_earned` / `daily_task_not_earned` / `gift_sender_too_new` kodları;
  - `begin_offline_match` / `finish_offline_match` axını;
  - otaq siyahısı limiti `DominoOnlineTransport.cpp:24` (`>2`), 20-yə qaldırılmalıdır.

---

# Wave 2 — ilkin yoxlama (Gemini build-i gedərkən, RESULT gözlənilir)

## G8 formatlama: yalnız format (təsdiqləndi)
Yoxlama metodu: HEAD və işçi ağac whitespace silinərək müqayisə olundu, `#include` sırası nəzərə alınmadı. Nəticə:
- `DominonlineInventoryTest.cpp`, `DominonlineMatchRoutingVisualTest.cpp`, `DominonlineTournamentMatchTest.cpp`, `DominonlineTournamentOperationsSubsystem.cpp`, `DominonlineTournamentOperationsTest.cpp`, `DominonlineTournamentOperationsTypes.cpp`, `DominonlineTournamentTypes.cpp`, `DominonlineTournamentWidget.cpp`: fərq yalnız clang-format-ın əlavə etdiyi `// namespace …` şərhləridir. **Məntiq dəyişməyib.**
- Məntiq dəyişikliyi olan fayllar: `DominonlineMatchRoutingSubsystem.cpp/.h` (+1.7k simvol, `OnTournamentMatchLaunchRequested` bağlantısı) və `DominonlineTournamentTest.cpp` (yeni `Dominonline.Tournament.Unit.WorkerRouting` testi). Bunlar G7-yə aiddir, ayrıca review olunacaq.

---

# Review: Gemini — Wave 2 (G9, G10, G11, G3, G5, G6, G7, G8) — yekun

## Qərar: QƏBUL (qeydlərlə, bloklayan problem yoxdur)

## Build və testlər (özüm)
- `Build.bat DominonlineEditor Win64 Development -NoUBA -NoXGE -MaxParallelActions=2` → **Succeeded** (target up to date, cari mənbə ilə).
- Geniş headless run (`CafeV2+Daily+Gift+Inventory+Master10_2+OfflineBot+Reward+Tournament+Venues+DominoAutoMove+MatchRouting`): **65 keçdi, 8 fail**.
  - 7 fail `*.Live.*` / `*.Manual.*` testləridir. Bunlar ayrıca fixture hesabları tələb edir ("isolated fixture credentials required") və normal run-da həmişə fail olur. Audit işi ilə əlaqəsi yoxdur.
  - 1 fail `Dominonline.Reward.Visual`-dır (`DominonlineRewardLiveTest.cpp:111`), `-Rendered` ilə də fail olur. Test faylı və onun fake HTTP-si dəyişməyib, Gemini-nin reward dəyişiklikləri isə claim yoluna toxunmur (yalnız offline begin/finish və `SafeError` fallback əlavə olunub). Test 2026-11-04-də keçirdi (`Saved/Automation/AfterSocialWide`). **Audit-dən əvvəlki reqressiya sayılır** (ehtimal ki, sonrakı reward/wallet commit-ləri), amma HEAD-də ayrıca təsdiqlənməyib. FINAL_REPORT-da növbəti iş kimi qeyd olunur.
- Gemini-nin 30 testi və AutoMove, Venues, Tournament.Unit testləri keçir.

## Bəndlər üzrə
- **G9** (`DominonlineDailySubsystem.cpp`, `DominonlineGiftTypes.cpp`, `DominonlineGiftSubsystem.cpp`): sahə adları Opus-un son miqrasiyası ilə eynidir (`matches/matches_needed/wins/wins_needed/online_only`, daily üçün `*_today`). `gift_sender_too_new` permanent rejection-dır. Raw kod istifadəçiyə göstərilmir.
- **G10** (`DominoPlayerController.cpp:1239-1241,1553-1555`, `DominonlineRewardSubsystem.cpp:127-195`):
  - begin yalnız Standalone, local və login olmuş halda çağırılır. Şəbəkə və ya server xətası olanda yalnız mükafat state-i `Error` olur, oyun axınına toxunulmur.
  - finish → `rewarded=true` olduqda mövcud `get_my_match_reward → claim_my_match_reward` axını işləyir. `match_id` server event-inin `match_id`-si ilə eynidir.
  - Generation sayğacı və weak pointer ilə köhnə cavablar atılır, logout zamanı `CancelOffline` çağırılır.
  - Kiçik qeydlər:
    - Login olmamış oyunçuda state-ə "Şəbəkəsiz başlanan matç üçün coin verilmir" yazılır. Widget yalnız claim zamanı göstərilir, ona görə görünmür, amma mətn qonaq üçün dəqiq deyil.
    - Account busy olanda begin buraxılır.
    - Təkrar finish cavabında `paid_today` yoxdur, ona görə limit mesajı `0/15` göstərə bilər.
- **G11:** `DominoOnlineTransport.cpp:24` `>20`. Room list `UScrollBox` içindədir, `Master10_2.RoomBrowser.PrivacyContract` testi keçir. Server limiti hələ 2-dir (istifadəçi addımı).
- **G3** (`DominoVenueContent.cpp:24,223,489,633-650`): `<openssl/sha.h>` istifadə olunur.
  - UE 5.8 bütün platformalarda (Android daxil) **OpenSSL 1.1.1t** ilə gəlir, `SHA256_*` API orada tam dəstəklənir.
  - `Dominonline.Build.cs:16` artıq `AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenSSL")` sətrini ehtiva edir (dəyişməyib), digər fayllar (`DominoReconnect.cpp`, `DominonlineSecureGameInstance.cpp`) da OpenSSL-ə link olunur. **Android link riski yoxdur.**
  - Qeydlər:
    - Hash-siz köhnə marker rədd olunur, ona görə mövcud quraşdırmalarda venue bir dəfə yenidən yüklənəcək (hazırda yalnız Windows canlıdır).
    - `mtime` uyğunsuz olanda hash `Initialize()` zamanı sinxron hesablanır, böyük pak üçün açılışda qısa gecikmə ola bilər.
- **G5:** `UnseenPipTiles=7` və double bir dəfə sayılır. Eyni uclu halda `PassMemoryWeight` bir dəfə sayılır. Düşünmə vaxtı `FRandRange(0.6,1.8)`, deal stream-ə toxunulmur. Test keçir.
- **G6** (`DominoPresentationAudio.cpp`): preload `Initialize()`-da asinxrondur. Mövcud `LoadObject` fallback-i qalır, ona görə preload bitməsə də davranış eynidir.
  - Qeyd: `CafePreloadHandle` app ömrü boyu saxlanılır. Kafe mesh və material-ları seçilmiş venue başqa olsa da yaddaşda qalır. Android yaddaşı üçün növbəti işdə ilk kafe spawn-dan sonra handle-ı buraxmaq tövsiyə olunur.
- **G7:** O5 müqaviləsi ilə tam uyğundur.
  - `8443` portu `https://<host>`-a çevrilir (port göstərilmir). Join body yalnız `join_token`/`encryption_token`-dir. Ardıcıllıq join → ticket → ws.
  - `GetWorkerRoutePrefix()` `/tournament-sessions/<id>` verir. `StopActiveTransport` session id-ni silmir, ona görə ticket və WS düzgün prefix ilə gedir.
  - UE AES açarı atılır. Lobby `leave_match` bloklanır (`DominoOnlineTransport.cpp:333`). URL `IsAllowedByCurrentBuild` ilə pin olunur.
- **G8:** 9 faylda fərq yalnız `// namespace …` şərhləridir (whitespace-siz müqayisə ilə təsdiqləndi). Məntiq dəyişməyib, bölünmə yalnız plandır.
- **Sərhəd:** qorunan fayllara (`DominoVenues*`, `DominoCharacterPresentation*`, `Dominonline.cpp`, Android config, AutoMove) toxunulmayıb (main sessiya təsdiqlədi).

---

# Review: Gemini — Wave 3 (G4 Android qrafika, G12 Firebase)

## Qərar: QƏBUL — supervisor 2 kiçik düzəliş edib (aşağıda)

## İstifadəçinin işi qorunub (baseline diff)
Gemini başlamazdan əvvəl fayllar scratchpad-a köçürüldü və sonra müqayisə olundu:
- `AndroidEngine.ini` (+2), `DefaultDeviceProfiles.ini` (+10), `Dominonline.Build.cs` (+1), `DominoCafeEnvironmentV2.h` (+2): **heç bir sətir silinməyib**, yalnız əlavə olunub.
- `AndroidGame.ini`, `DefaultEngine.ini` və 4 mövcud UPL (`DominonlineAccount/Ads/Brand/Network_Android.xml`): dəyişməyib.
- `DominoCafeEnvironmentV2.cpp`: +30/−3. Silinən 3 sətir mövcud `SetVisibility` şərtləridir, indi tier ilə gate olunur. Default tier 2-də nəticə əvvəlki ilə eynidir, desktop-a (`bDesktop`) təsir yoxdur.
- `google-services.json`: `.gitignore:66`-da var, `git check-ignore` təsdiqləyir. UPL fayl olmadıqda warning yazır və plugin-siz build edir.

## Build və testlər (özüm)
- **Android compile-only** (`Build.bat Dominonline Android Development -NoUBA -NoXGE -MaxParallelActions=2 -SkipDeploy`, paketləmə və Gradle olmadan):
  - əvvəlcə **FAIL** etdi: `DominoPlayerController.cpp:1242-1561` — `DominoTelemetry` və `UDominonlineRewardSubsystem` elan olunmamışdı;
  - düzəlişdən sonra **Succeeded** (arm64).
  - SDK burada tapıldı: `D:\Game\Android\Sdk`, NDK `27.2.12479018` (r27c). İstifadəçinin `ANDROID_HOME`/`NDKROOT` env dəyişənləri artıq mövcud olmayan `%LOCALAPPDATA%\Android\Sdk`-ə işarə edir. Gemini-nin "Sdk not found" xətasının səbəbi budur.
- **Windows editor** build Succeeded. Automation `Telemetry+CafeV2+Reward.Unit+Venues+DominoAutoMove` → **32/32**.

## Supervisor düzəlişləri
1. **`DominoPlayerController.cpp:41-46`** (wave 2 G10 + wave 3 G12 bug-ı): `DominonlineRewardSubsystem.h` və `DominoTelemetry.h` `#if WITH_EDITOR && !UE_BUILD_SHIPPING` daxilində idi.
   - Windows-da unity build sayəsində gizli qalırdı, amma **Android və Shipping build-də kompilyasiya xətası** verirdi. Hər ikisi bloku xaricinə köçürüldü.
   - Android compile və Windows build-in hər ikisi keçir.
2. **`DominoFirebase_Android.xml` `AndroidThunkJava_DominonlineTelemetrySetConsent`** (gizlilik):
   - AdMob `Ready` (UMP `canRequestAds`) EEA-da şəxsi reklamı rədd edən istifadəçi üçün də true olur. Əvvəlki kod bu halda bütün 4 Firebase consent-i (ad_user_data və ad_personalization daxil) GRANTED edirdi.
   - İndi:
     - `ad_storage`, `ad_user_data`, `ad_personalization` həmişə DENIED-dir (Firebase reklam üçün istifadə olunmur).
     - `analytics_storage` GDPR tətbiq olunmursa (`IABTCF_gdprApplies != 1`) və ya TCF purpose 1 razılığı varsa GRANTED olur.
   - XML well-formed-dur. Java yalnız Gradle zamanı kompilyasiya olunur, ona görə **ilk paketləmədə təsdiqlənməlidir**.

## Kod yoxlaması
- **G4:**
  - `r.GenerateMeshDistanceFields=False`, `r.Substrate=False` yalnız `AndroidEngine.ini`-dədir. Gemini `Content/`-də Substrate-only node tapmayıb (0 hit).
  - `domino.MobileLocalLightTier` default 2-dir, `Android_Low/Mid/High` profillərinə 0/1/2 bağlanıb.
- **G12:**
  - **PII:** `SetUserId` yalnız Supabase UUID ötürür. Test e-poçt və ad qəbul olunmadığını yoxlayır. Bütün mətnlər sanitize olunur və uzunluğu məhdudlaşdırılır, breadcrumb-larda yalnız kod və venue ID var.
  - **Consent:** manifest default-ları `firebase_analytics_collection_enabled=false` və 4 consent=false-dur.
  - **Test crash:** `dom.TelemetryTestCrash` yalnız `!UE_BUILD_SHIPPING`-də qeydiyyatdan keçir.
  - **Gradle:**
    - UE 5.8 AGP `8.13.0` və Gradle `8.13` istifadə edir. `firebase-crashlytics-gradle:3.0.3` (AGP ≥ 8.1) və `google-services:4.4.2` bununla uyğundur.
    - BoM `33.10.0` + `play-services-ads:24.4.0` + `user-messaging-platform:3.2.0`: AdMob UPL heç bir Firebase və ya measurement artefaktını pin etmir. Dublikat elan yoxdur, Gradle tək versiya seçəcək.
    - **Real resolve (`:app:dependencies`) və Crashlytics NDK simvol yükləməsi (`unstrippedNativeLibsDir`) yalnız ilk paketləmədə yoxlana bilər.**
