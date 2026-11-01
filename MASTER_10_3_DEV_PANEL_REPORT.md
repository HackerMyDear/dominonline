# MASTER 10.3 — DEV PANEL & ANDROID DEVELOPMENT APK

Tarix: 22 oktyabr 2026. Sübutların yekunlaşdırılması: 2026-10-22T19:20:52.890836+00:00. Layihə: Dominonline / Unreal Engine 5.8.3.

**KEÇİB (PASS)** — Müvəqqəti mobil QA paneli yaradıldı, lokal oyun əməliyyatları və Shipping izolyasiyası yoxlandı, yenilənmiş Android Development APK yığıldı və installer yeni artefakta bağlandı. 2 yeni QA testi və MASTER 10.2 üzrə 39 regressiya testi keçib; uğursuz test yoxdur.

**HƏLƏ YOXLANMAYIB (UNTESTED)** — HONOR Magic5 Pro üzərində quraşdırma, fiziki touch/scroll, cihazın bütün kamera görünüşlərində parlaqlıq və performans, autentifikasiyalı canlı otaq/reconnect. Bu mərhələdə cihaz quraşdırması icra edilməyib.

## 1. Müvəqqəti panel və əməliyyatlar

- **KEÇİB (PASS)** — `UDominoDevPanelWidget`: sağ üstdə yığılan/açılan `DEV` düyməsi, portret və landşaft ölçülərinə uyğun scroll paneli. Ayrı UMG asset və Blueprint yoxdur. Tətbiq yalnız Development konfiqurasiyasında panel yaradır.
- **KEÇİB (PASS)** — `Raundu Bitir / End Round`: maksimum 256 sinxron qanuni gediş/pass addımı ilə mövcud qayda və xalhesablama yolunu işlədir. Qanuni yenidən paylamadan sonra da real `LastHandResult.Serial` artana qədər davam edir. Xal uydurulmur; nəticə və review mərhələsi mövcud oyun axını ilə açılır.
- **KEÇİB (PASS)** — `Növbəti Oyunçuya Keç / Force Next Turn`: növbəni növbəti yerə keçirir. Açılışda tələb olunan qanuni qoşa daşı əvvəlcə oynayır və bir dəfə növbə keçir; açılış qaydası pozulmur.
- **KEÇİB (PASS)** — `Bot Gedişini Sürətləndir / Auto-Play Bots`: maksimum 64 ardıcıl bot addımını eyni çağırışda, planlaşdırılmış gözləmə olmadan icra edir; insan növbəsində və ya raund bitəndə dayanır. Bu, birdəfəlik düymədir.
- **KEÇİB (PASS)** — `Ələ Daş Əlavə Et / Add Tile to Hand`: bir botdan lokal ələ mövcud fiziki daş keçirir; yeni və ya təkrar daş yaratmır. 28 daşın saxlanması, unikal olması və əl sayının +1 dəyişməsi sınaqdan keçirilib. Lokal əl 14 ilə məhdudlaşdırılıb, donorun son daşı götürülmür. QA əməliyyatları standart taymerin 7 daş limitinə ilişmədən adi move/pass qaydalarını istifadə edir.
- **KEÇİB (PASS)** — Panel başlıqları, düymələr, vəziyyət və əməliyyat cavabları AZ/EN arasında dinamik yenilənir. QA mətnləri əsas Shipping lokalizasiya kataloquna əlavə edilməyib.

## 2. Təhlükəsizlik və staging məlumatı

- **KEÇİB (PASS)** — Hər əməliyyat düymənin aktivliyindən asılı olmadan handler-də yenidən yoxlanır: oyun thread-i, lokal controller/authority, `NM_Standalone`, NetDriver və pending network travel olmaması, dəqiq 3 bot və 1 lokal oyunçu, aktiv oyun mərhələsi tələb edilir. Hesab sessiyası, account readiness/busy, cloud/UDP-dən fərqli transport və managed server konteksti əməliyyatı rədd edir. Menyu və review mərhələsi də bağlıdır.
- **KEÇİB (PASS)** — Paneldə `Server`, `Client`, `NetMulticast`, `Exec` və ya BlueprintCallable cheat funksiyası yoxdur. Yeni reward/inventory/tournament/gift və balans yazı API-si çağırılmır. Sınaqlar hesabsız lokal guest/bot oyunu ilə aparılıb.
- **KEÇİB (PASS)** — `Staging Info` transport statusunu və yalnız validasiya olunmuş cari room ID-ni göstərir. Panel açıq olanda məlumat 0.5 saniyədə yenilənir; dəqiq compiled staging origin-ə yalnız autentifikasiyasız `GET /health` sorğusu ən tez 10 saniyədə bir göndərilir. Timeout 5 saniyədir. Panel bağlananda pending sorğu ləğv edilir.
- **KEÇİB (PASS)** — Staging ilə real HTTPS health əlaqəsi Windows fixture-də görüntü ilə təsdiqlənib. Göstərici `HTTPS sağlamlıq RTT / HTTPS health RTT` adlanır, WebSocket RTT-si deyil. Token/header və cavabın xam məzmunu paneldə göstərilmir.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — Autentifikasiyalı canlı room ID-nin cihaz üzərində göstərilməsi və Android şəbəkəsində RTT. Lokal guest görüntüsündə `Otaq: yoxdur / Room: none` gözlənilən nəticədir.

Production/pilot Worker-lərə, billing-ə və real XP/Coin balanslarına dəyişiklik edilməyib. MASTER 10.3 backend deploy tələb etmədi; mövcud MASTER 10.2 staging lobbi backend-i istifadə olunur. Parol, JWT, refresh token və ya secret sübutlara əlavə edilməyib.

## 3. Shipping izolyasiyası və silinmə planı

- **KEÇİB (PASS)** — Panel ayrı `Plugins/DominoDevQA` modulundadır. `.uplugin` və `.uproject` yalnız `Development`, `Game/Editor` hədəflərini buraxır; platformalar Win64/Android-dir. `CanContainContent=false`. `Build.cs` Development xaricində bu modulun kompilyasiyasını xəta ilə dayandırır.
- **KEÇİB (PASS)** — Bütün native panel, əməliyyat, trigger/ticker və test kodu `#if !UE_BUILD_SHIPPING` ilə qorunur. Əsas oyun modulunda yalnız eyni guard daxilində `friend class FDominoDevActions` var; panel include-u, UI referansı, trigger və ya runtime asılılığı yoxdur.
- **KEÇİB (PASS)** — Reflected widget header-i `#if !CPP || !UE_BUILD_SHIPPING` UHT fasadından istifadə edir. UHT aparıcı `!CPP` qolunu görür; native Unreal kompilyasiyasında `CPP=1` olduğundan bütün sinif dəqiq `!UE_BUILD_SHIPPING` altında qalır. Shipping-də boş reflected widget saxlanmır: modul ümumiyyətlə Shipping target/UHT siyahısına daxil edilmir.
- **KEÇİB (PASS)** — MSVC-nin real preprosessoru `CPP=1, UE_BUILD_SHIPPING=1` ilə altı native faylda sıfır native kod çıxarıb. Android Shipping UBT JsonExport target graph-da `DominoDevQA` yoxdur; Development graph-da mövcuddur. Sübut: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/ShippingIsolation/verification.json`.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — Tam Release/Shipping APK yığımı və həmin yekun binarın/paketin ayrıca yoxlanması bu Development APK tapşırığı çərçivəsində icra edilməyib. Struktur və preprosessor yoxlamaları ayrıca sənədləşdirilib.

Kommersiya buraxılışından əvvəl silinmə ardıcıllığı:

1. `Dominonline.uproject` içindən `DominoDevQA` plugin referansını çıxarın və `Plugins/DominoDevQA` qovluğunu silin. Panel, lokallaşdırılmış QA mətnləri, HTTP health probe, düymələr və ticker həmin qovluqdadır; ayrıca content asset yoxdur.
2. `Source/Dominonline/DominoGameMode.h` içindəki `TEMP MASTER 10.3` şərhini və guard daxilindəki friend blokunu çıxarın. Əsas oyunda başqa QA panel bağlantısı yoxdur.
3. Müvəqqəti `tools/validate_master103_dev_panel.ps1` və `tools/verify_master103_shipping.ps1` yoxlamalarını arxivləyin və ya silin. Bu hesabatı və sübutları saxlayın. Final installer-i ayrıca audit olunmuş release artefaktına bağlayın.
4. Normal Unreal clean/rebuild ilə köhnə yaradılmış modul fayllarını yeniləyin. Shipping target graph-da modulun olmamasını, Shipping UHT manifestində widget-in olmamasını və final native library-də `DominoDevPanelWidget` / `TemporaryDevTrigger` qalıqlarının olmamasını yoxlayın.
5. Final Shipping APK üzərində DEV trigger-in olmamasını və normal oyun smoke testini cihazda yoxlayın. Bu son buraxılış yoxlaması hazırda **HƏLƏ YOXLANMAYIB (UNTESTED)**.

## 4. APK və paket sübutu

- **KEÇİB (PASS)** — BuildCookRun Development / Android ASTC / ARM64, Unreal Engine 5.8.3, NDK r27c (Clang 18), Android SDK 36, Java 21. Build exit code 0. Log: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/AndroidBuild_20261022T191800Z/build.log`.
- **KEÇİB (PASS)** — APK: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/AndroidDevelopment_20261022T191800Z/Dominonline-arm64.apk`; ölçü: `210,317,313` bayt.
- **KEÇİB (PASS)** — SHA-256: `64EDED3B89ABF972A2B21D3EE94263272BA13050A6183B0920D65CBE46A7894B`.
- **KEÇİB (PASS)** — Paket `com.YourCompany.Dominonline`, versionCode `1`, versionName `1.0`, minSdk `26`, targetSdk `36`, yalnız `arm64-v8a`, `application-debuggable`, giriş activity-si `com.epicgames.unreal.SplashActivity`.
- **KEÇİB (PASS)** — APK v2 imzası, bütün ZIP CRC-ləri, ARM64 ELF64 native library, ZIP 16 KiB alignment və native ELF PT_LOAD 16 KiB uyğunluğu yoxlanıb. Development widget və trigger marker-ləri yeni native library-də mövcuddur.
- **KEÇİB (PASS)** — Daxildəki `assets/main.obb.png` yeni `Saved/StagedBuilds/Android_ASTC.obb` ilə hash üzrə eynidir; paketdəki PAK staged PAK ilə eynidir. Köhnə `Binaries/Android/*.obb` istifadə edilməyib. Arxiv APK-sı `Binaries/Android/Dominonline-arm64.apk` ilə eynidir.
- **KEÇİB (PASS)** — Paketdən çıxarılmış AndroidGame.ini yalnız `Environment=Staging` və compiled staging origin göstərir. Cook manifestində CafeGameplay_V2, MASTER 10 şəkər mesh/material/teksturası və üç idle animasiyası var. Yeni native build MASTER 10.2 lobbi UI-sini, dinamik AZ/EN kataloqunu və shared exposure `1.85` (+0.5 EV) kodunu daxil edir.
- **KEÇİB (PASS)** — Installer-in default APK yolu/hash-ı MASTER 10.3-ə yenilənib; Windows PowerShell 5.1 `-PreflightOnly` hash, metadata, imza və staging source isolation yoxlamaları keçib. Sübut: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/Android-20261022T192042Z-7dc8117eca2b4f44b177b1eabe96e4a6/android-verification.json`.

Yeni arxiv son artefaktdır. Əvvəlki build qovluqları silinmədən saxlanıb və installer onlara işarə etmir. İlk son Editor kompilyasiyasında host virtual yaddaş xətası paralelliyi 1-ə endirməklə aradan qaldırılıb; son Editor və Android build-ləri uğurludur.

Paket yoxlamaları: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/AndroidBuild_20261022T191800Z/apk-verification.json` və `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/AndroidBuild_20261022T191800Z/payload-verification.json`.

## 5. Testlər və ekran görüntüləri

- **KEÇİB (PASS)** — `Dominonline.Master10_3.Policy`: 64 kontekst kombinasiyasından yalnız icazəli lokal guest/bot konteksti qəbul edilir; null controller ilə bütün birbaşa əməliyyatlar rədd edilir.
- **KEÇİB (PASS)** — `Dominonline.Master10_3.Runtime`: real lokal bot oyunu, növbə keçidi, eyni çağırışda bot gedişləri, daş transferi/28 unikal daş, real raund nəticəsi, review-da UI-dən asılı olmayan mutation rəddi və AZ/EN düymə mətninin ayrılmış hündürlüyə sığması. Sübut: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/Rendered-20261022T191708Z-6565d44db03945abbfdaf9190d6b661d/Automation/index.json`.
- **KEÇİB (PASS)** — MASTER 10.2-nin 39 UI, lokalizasiya, işıq, endpoint və protocol regressiyası: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Regression-20261022T185905Z-a0120117c11f4310b5ae5a88a4f2ec23/Automation/index.json`.
- **KEÇİB (PASS)** — 5 yeni D3D11 ekran görüntüsü, ölçüləri ayrıca yoxlanıb. Bunlar Windows lokal guest renderidir; Android cihaz sübutu deyil.

- `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/Rendered-20261022T191708Z-6565d44db03945abbfdaf9190d6b661d/Screens/DevPanel_1280x720_Collapsed.png`
- `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/Rendered-20261022T191708Z-6565d44db03945abbfdaf9190d6b661d/Screens/DevPanel_1280x720_Expanded.png`
- `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/Rendered-20261022T191708Z-6565d44db03945abbfdaf9190d6b661d/Screens/DevPanel_1280x720_RoundEnd.png`
- `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/Rendered-20261022T191708Z-6565d44db03945abbfdaf9190d6b661d/Screens/DevPanel_540x960_English.png`
- `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/Rendered-20261022T191708Z-6565d44db03945abbfdaf9190d6b661d/Screens/DevPanel_540x960_Expanded.png`

## 6. Operator əmrləri

Əvvəl yalnız artefaktı yoxlamaq üçün:

```powershell
Set-Location -LiteralPath 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/install_and_verify_android.ps1 -PreflightOnly
```

Operator HONOR cihazını qoşduqdan və USB debugging-i cihazda təsdiqlədikdən sonra quraşdırma və məhdud log kolleksiyası üçün:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/install_and_verify_android.ps1 -CollectSeconds 300
```

Birdən çox cihaz varsa `-Serial 'DEVICE_SERIAL'` əlavə edilir. Skript mövcud qeyri-Development paketi əvəz etmir və app data silmir. Parollar yalnız tətbiqin öz giriş ekranında daxil edilməlidir. QA əməliyyatlarını yoxlamaq üçün hesabsız guest rejimindən kompüter oyununu açın; DEV düyməsini açıb düymələri sınayın. Hesablı/onlayn kontekstdə mutation düymələri bağlı qalmalıdır. Staging diaqnostikası yalnız məlumat oxuyur. AZ/EN, portret/landşaft, scroll və review kilidini fiziki touch ilə yoxlayın.

Lokal təkrar yoxlamalar:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/validate_master103_dev_panel.ps1 -StagingDiagnostics
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/verify_master103_shipping.ps1 -ShippingTargetJson Saved/Master10_3/ShippingIsolation/AndroidShipping.json -DevelopmentTargetJson Saved/Master10_3/ShippingIsolation/AndroidDevelopment.json
```

Unreal yoxlamalarını və Android build-i ardıcıl işlədin. Köhnə JsonExport sübutunu yeni release mənbəyi üçün təzədən yaradın.

## 7. MASTER 10.3 fayl sərhədi

- `Dominonline.uproject`
- `Source/Dominonline/DominoGameMode.h`
- `tools/install_and_verify_android.ps1`
- `tools/validate_master103_dev_panel.ps1`
- `tools/verify_master103_shipping.ps1`
- `Plugins/DominoDevQA/DominoDevQA.uplugin`
- `Plugins/DominoDevQA/Source/DominoDevQA/DominoDevQA.Build.cs`
- `Plugins/DominoDevQA/Source/DominoDevQA/Private/DominoDevActions.cpp`
- `Plugins/DominoDevQA/Source/DominoDevQA/Private/DominoDevActions.h`
- `Plugins/DominoDevQA/Source/DominoDevQA/Private/DominoDevPanelWidget.cpp`
- `Plugins/DominoDevQA/Source/DominoDevQA/Private/DominoDevPanelWidget.h`
- `Plugins/DominoDevQA/Source/DominoDevQA/Private/DominoDevQA.cpp`
- `Plugins/DominoDevQA/Source/DominoDevQA/Private/DominoDevQATest.cpp`

Hesabat: `MASTER_10_3_DEV_PANEL_REPORT.md`. Yeni source hash manifesti: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_3/source-manifest.json`. Başlanğıc status və dəyişən mövcud faylların ehtiyat nüsxələri `Saved/Master10_3/Before` və `git-status-before.txt` içindədir. MASTER 10.0–10.2-nin əvvəlki dəyişiklikləri və mövcud dirty işlər reset edilməyib.
