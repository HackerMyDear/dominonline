# Codex — Reklam UI-ı: pulsuz coin, gündəlik bonus x2, matç sonu reklamı

Dominonline, UE 5.8, C++, `D:\Games\Unreal Projects\Dominonline`. Başlanğıc: `5f30866` və işçi qovluqdakı commit olunmamış dəyişikliklər.

Əvvəlcə oxu:
1. `ADS_PLAN.md`: qərarlar və axın.
2. `Source/Dominonline/DominonlineAdsSubsystem.h`: istifadə edəcəyin yeganə API.
3. `Source/Dominonline/DominonlineAdsTest.cpp`: saxta provider və saxta transport nümunəsi.

Reklam məntiqi tam hazırdır, Claude yazıb: server grant-ı, AdMob, SSV, interstitial tezliyi. Sənin işin yalnız UI və çağırış nöqtələridir. Məntiqi UI-da təkrarlama. Coin məbləğini, limiti və tezliyi həmişə subsystem-dən oxu.

## API qısa xülasə

```cpp
UDominonlineAdsSubsystem* Ads = GetGameInstance()->GetSubsystem<UDominonlineAdsSubsystem>();
Ads->IsSupported();          // Android-də true; editorda false
Ads->CanEarnCoins();         // dəstəklənir + hesab hazırdır
Ads->RefreshStatus();        // panel açılanda çağır
Ads->GetStatus();            // FreeCoinsUsed/Limit/Ladder, NextFreeCoins, bDailyDoubleAvailable/Done, DailyDoubleCoins
Ads->ShowRewarded(EDominonlineAdPlacement::FreeCoins | DailyDouble);
Ads->GetRewardedState();     // Idle, Starting, Loading, Showing, Verifying, Granted, Pending, Failed
Ads->GetActivePlacement(); Ads->GetLastGrantedCoins();
Ads->GetMessage();           // authored English → DominoText::Text(...)
Ads->RunAfterComputerMatch(TFunction<void()>);
Ads->IsPrivacyOptionsRequired(); Ads->ShowPrivacyOptions();
Ads->GetRevision();          // dəyişəndə paneli yenidən çək
```

## Tapşırıqlar (bu sıra ilə)

### A1. Gündəlik paneldə "Pulsuz coin" kartı
`DominoClubMenu.cpp`-də `DailyControls` var. Kartı 7 günlük bonus və tapşırıqlar arasına qoy.
1. Kartın quruluşu:
   - başlıq "PULSUZ COIN";
   - qısa izah "Reklama bax, coin qazan. Hər növbəti reklam daha çox verir.";
   - 3 xana: `+25`, `+50`, `+75`. Rəqəmləri `GetStatus().FreeCoinsLadder`-dən oxu. Görünüş 7 günlük xanalar kimidir: alınıb (solğun ✓), növbəti (qızılı), kilidli;
   - böyük düymə "Reklama bax · +50 coin". Rəqəm `NextFreeCoins`-dən gəlir.
2. Vəziyyətlər:

   | Vəziyyət | Göstərilən |
   |---|---|
   | `!IsSupported()` | Kart tam gizlədilir |
   | `!CanEarnCoins()` | Düymə söndürülür, mətn "Hesaba daxil ol". Qonaq da kartı görür, bu, hesab açmağa təşviqdir |
   | Starting/Loading | Düymə söndürülür, "Reklam yüklənir…" |
   | Verifying | "Mükafat yoxlanılır…" |
   | Granted | Qızılı, iri "+50 coin!" 3 saniyə görünür, sonra normal vəziyyətə qayıdır. Səs: mövcud UI səsi (`PlayClick` səviyyəsi) |
   | Pending, Failed | `GetMessage()` |
   | Limit dolub (`NextFreeCoins==0`) | Düymə söndürülür, "Sabah yenə gəl" |

3. `HandleDailyClicked`-də `Ads->RefreshStatus()` çağır. Panel `GetRevision()` dəyişəndə yenidən çəkilməlidir. Gündəlik panel indi necə yenilənirsə (bax `DominoMainMenuWidget.cpp` ~1232), elə et.
4. Düyməyə iki dəfə basmaq yalnız bir reklam açmalıdır. Subsystem bunu onsuz da qoruyur, düyməni də söndür.

### A2. Gündəlik bonus x2
1. Bugünkü bonus alınıbsa və `GetStatus().bDailyDoubleAvailable` doğrudursa, `DailyClaimButton`-un altında ikinci düymə çıxır: "Reklama bax, ikiqat al · +N". N `DailyDoubleCoins`-dir.
2. `bDailyDoubleDone` olanda düymə gizlənir. "Sabah yenə gəl" yazısı köhnəsi kimi qalır.
3. Bonus alınandan sonra `Ads->RefreshStatus()` çağır. Subsystem profil yenilənəndə statusu özü də yeniləyir, amma bu çağırış zərər vermir.
4. Düymə vəziyyətləri A1-dəki kimidir. `GetActivePlacement()==DailyDouble` olanda mesajı bu düymənin yanında göstər, kartda yox.

### A3. Matç sonu reklamı
1. `DominoMatchEndWidget::HandleRematch` və `HandleMenu` **kompüterə qarşı matçda** (kampaniya, səviyyə, blits daxil) hərəkəti birbaşa yox, belə etməlidir:
   `Ads->RunAfterComputerMatch([Weak]{ ...köhnə hərəkət... })`.
   Lambda daxilində widget-in və controller-in hələ mövcud olduğunu yoxla (`TWeakObjectPtr`).
2. Onlayn, turnir, dost otağı, LAN və "botlarla dost otağı" matçlarında `RunAfterComputerMatch` **heç vaxt** çağırılmır. Hərəkət indiki kimi qalır.
   - Bunu hansı şərtlə ayırdığını hesabatda yaz. `bCanRematch` təkbaşına kifayət olmaya bilər, yoxla.
3. `bLeaving` qorunması qalır: iki dəfə basmaq iki reklam açmamalıdır.
4. Reklam açıq olarkən (`IsFullscreenAdShowing()`) matç sonu ekranındakı düymələr söndürülür.

### A4. Parametrlərdə "Reklam məxfiliyi"
`IsPrivacyOptionsRequired()` doğrudursa, parametrlər panelində "Reklam məxfiliyi" düyməsi çıxır və `ShowPrivacyOptions()` çağırır. Bu, Avropa istifadəçiləri üçün məcburidir. Əks halda düymə tam gizlədilir.

### A5. Mətnlər
Bütün yeni mətnlər `DominoTextCatalogAdsUi.inl`-ə gedir. Fayl boşdur və `DominoText.cpp` onu artıq include edir. Azərbaycan dili əsasdır, ingilis variantı da olmalıdır. Subsystem mesajlarının tərcüməsi `DominoTextCatalogAds.inl`-dədir. O faylı dəyişmə.

## Testlər (red-first)
Saxta provider və transport nümunəsi `DominonlineAdsTest.cpp`-dədir. Onu öz test faylına köçür, Claude-un testinə toxunma.
- **Widget testi** (`DominoAdsWidgetTest.cpp`):
  - dəstəklənməyəndə kart gizlidir;
  - qonaqda düymə sönülüdür;
  - status 0/3 olanda düymə "+25", 1/3 olanda "+50", 3/3 olanda "Sabah yenə gəl";
  - Granted vəziyyətində "+N coin!" görünür;
  - x2 düyməsi yalnız `bDailyDoubleAvailable` olanda görünür;
  - iki dəfə basmaq bir `AdBegin` göndərir.
- **Matç sonu testi:** kompüter matçında `RunAfterComputerMatch` çağırılır, yəni saxta provider-də 4-cü matçda reklam göstərilir. Onlayn matç bayrağı ilə çağırılmır.
- **Rendered screenshot-lar**, 1280×720 landscape və 720×1280 portrait:
  - gündəlik panel üç vəziyyətdə: təklif 0/3, Verifying, Granted;
  - limit dolmuş kart;
  - x2 düyməsi;
  - parametrlərdə məxfilik düyməsi (saxta provider `true` qaytaranda).

  Mətn kəsilməməlidir. Xanalar telefon enində sığmalıdır.
- Mövcud regression keçməlidir: `tools/validate_master108_theme.ps1 -Suite Regression` və `Dominonline.Ads.*`.

## Fayl sərhədləri

**Sənin fayllarındır:**
- `DominoClubMenu.cpp`, `DominoMainMenuWidget.h/.cpp` (yalnız gündəlik panel və parametrlər hissəsi);
- `DominoMatchEndWidget.h/.cpp`;
- `DominoTextCatalogAdsUi.inl`;
- yeni `DominoAdsWidgetTest.cpp` və rendered testin.

**Toxunma (Claude-un faylları):**
- `DominonlineAds*`, `DominonlineAdProvider*`, `DominoInterstitialPolicy*`, `DominonlineAds_Android.xml`;
- `DominonlineAccount*`, `DominoTextCatalogAds.inl`, `DominoText.cpp`, `Dominonline.Build.cs`;
- `Config/**`, `supabase/**`, `Backend/**`, `Web/**`, `ADS_PLAN.md`.

API-də nəsə çatmırsa, onu özün əlavə etmə. Hesabatda "X lazımdır" kimi yaz.

## Qaydalar
- Git: `reset`, `checkout -- .`, `clean`, `stash`, force push və fayl silmək qadağandır. Commit və staging etmə. Başqa commit olunmamış işə toxunma.
- Build:
  ```
  Build.bat DominonlineEditor Win64 Development "-Project=<uproject>" -WaitMutex -NoHotReload -NoXGE -NoUBA -MaxParallelActions=2
  ```
  - Bu PC-də 16 GB RAM var. 4 paralel işdə `cl.exe` yaddaş çatışmazlığından ilişib qalır, ona görə **2-dən çox qoyma**.
  - Layihə `D:`-dədir, bu disk HDD-dir. `cl.exe` dəqiqədə ~1 saniyə CPU artırırsa, 2.58 GB-lıq PCH diskdən səhifə-səhifə oxunur. Build gedərkən onu bir dəfə ardıcıl oxu (~1.5 dəqiqə), sonra build sürətlənir:
    `cat "Intermediate/Build/Win64/x64/DominonlineEditor/Development/UnrealEd/SharedPCH.UnrealEd.Project.ValApi.ValExpApi.Cpp20.h.pch" > /dev/null`
  - Başlamazdan əvvəl `Get-Process UnrealBuildTool,UnrealEditor*,cl -ErrorAction SilentlyContinue` yoxla. Proses varsa, bitməsini gözlə.
- Real AdMob ID-lərinə, Supabase-ə və production Worker-ə toxunma.
- Sübutsuz PASS yazma. Telefon yoxlaması həmişə "HƏLƏ YOXLANMAYIB" kimi qeyd olunur.

## Hesabat
`CODEX_ADS_REPORT.md`-yə yaz:
- dəyişən fayllar;
- test nəticələri (log yolları ilə);
- screenshot yolları;
- matç növünü necə ayırdığın;
- Claude-un fayllarında lazım olan dəyişikliklər;
- "HƏLƏ YOXLANMAYIB" bölməsi.
