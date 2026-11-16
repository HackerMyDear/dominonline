# Reklam UI hesabatı

Başlanğıc `5f30866` və mövcud işçi qovluq dəyişiklikləridir. Commit və staging edilməyib.

## Dəyişən fayllar

- `Source/Dominonline/DominoClubMenu.cpp` — server pilləkəni, pulsuz coin təklifi, gündəlik bonus x2 və mükafat geribildirimi.
- `Source/Dominonline/DominoMainMenuWidget.h` və `Source/Dominonline/DominoMainMenuWidget.cpp` — gündəlik panelin reviziya ilə yenilənməsi, mükafatdan sonrakı profil yenilənməsi və parametrlərdə reklam məxfiliyi.
- `Source/Dominonline/DominoMatchEndWidget.h` və `Source/Dominonline/DominoMatchEndWidget.cpp` — matçdan çıxış çağırışları, zəif obyekt istinadları və düymələrin qorunması.
- `Source/Dominonline/DominoTextCatalogAdsUi.inl` — Azərbaycan və ingilis mətnləri.
- `Source/Dominonline/DominoAdsWidgetTest.cpp` — saxta provider və transport ilə widget, matç sonu və görüntü testləri.
- `CODEX_ADS_REPORT.md` — bu hesabat.

## Matç növünün ayrılması

Reklam yalnız görünən yekun ekranda `bCanRematch` doğrudursa, kompüter səviyyəsi müsbətdirsə, controller-in net mode-u `NM_Standalone`-dursa, `IsCloudOnline()` yanlışdırsa və oyunçu hostlu otaq aktiv deyilsə çağırılır. Səviyyə yerli kompüter giriş nöqtəsində təyin olunur və kampaniya, səviyyə və blits üçün istifadə olunur. LAN və turnir matçları şəbəkə dünyasında oynanır. Cloudflare otağı standalone dünyada işləyə bildiyi üçün ayrıca yoxlanır. Hostlu dost otağı botlarla oynandıqda da istisna edilir.

Qonaq dəstəklənən cihazda kartı görür. Məbləğ xanaları server statusu gələndə doldurulur. Gündəlik bonus x2 üçün bugünkü bonusun alındığını reklam statusundakı `bDailyDoubleAvailable` bildirir. Mükafat təsdiqindən sonra eyni hesabın profili yenilənərkən açıq Gündəlik paneli görünən qalır.

## Testlər və build

- İlkin red-first build-də `Dominonline.Ads.UI.Daily` gözlənildiyi kimi uğursuz oldu. Səbəb `FreeCoinsCard` widget-inin olmaması idi. Jurnal `Saved/Automation/AdsUi/red.log`, nəticə `Saved/Automation/AdsUi/Red/index.json`.
- Win64 Development Editor build tamamlandı, 33/33 addım, 401.38 saniyə. Jurnal `Saved/Automation/AdsUi/build-retry.log`.
- Kompilyasiya ən çox iki paralel işlə aparıldı. D diskində `cl.exe` ləngiyəndə promptdakı 2,575,302,608 baytlıq PCH faylı ardıcıl oxundu. İlkin test build-i PCH-nin C diskindəki müvəqqəti nüsxəsi ilə bitdi. Yekun build iki paralel PCH yükləməsinin ləngiməsini `-CompilerArguments=/Y-` ilə keçdi.
- `tools/validate_master108_theme.ps1 -Suite Regression` — 57/57 keçdi, 0 uğursuz. Jurnal `Saved/Master10_8_UnifiedTheme/Regression/unreal.log`, nəticə `Saved/Master10_8_UnifiedTheme/Regression/summary.json`.
- İlk D3D11 run standart 10 FPS həddini keçmədiyinə görə testlər başlamadan dayandırıldı. Jurnal `Saved/Automation/AdsUi/ads.log`. Təkrar run Regression skriptinin 3 FPS həddindən və ayrıca test INI faylından istifadə etdi.

- `Dominonline.Ads.*` — 8/8 keçdi, 0 uğursuz. Beş mövcud subsystem testi, gündəlik widget testi, matç sonu testi və render testi. Jurnal `Saved/Automation/AdsUi/ads-validated.log`, nəticə `Saved/Automation/AdsUi/Ads/index.json`.
- Widget testi qonaq rejimini, 0/3 və 1/3 təkliflərini, dolmuş limiti, iki dəfə basmağı, təsdiqlənən məbləği, profil yenilənməsində açıq paneli, x2 geribildirimini və məxfilik düyməsini yoxlayır. Matç testi saxta provider ilə dördüncü kompüter matçında reklamı, reklam bağlanandan sonra tək davamı və şəbəkə/hostlu otaq şərtlərini yoxlayır. Onlayn şərt testdə bayraqla verilir.

## Ekran görüntüləri

`Saved/Automation/AdsUi/Screens/` qovluğunda 12 D3D11 PNG var. Hər vəziyyətin `-1280x720.png` və `-720x1280.png` faylı var.

- `01_Offer` — 0/3 təklif.
- `02_Verifying` — mükafat yoxlanılır.
- `03_Granted` — qızılı mükafat məbləği.
- `04_Limit` — gündəlik limit dolub.
- `05_DailyDouble` — gündəlik bonus x2.
- `06_Privacy` — parametrlərdə reklam məxfiliyi.

Hər iki ölçüdə reklam mətnləri və üç pilləkən xanası görüntülərdə yoxlandı. Landşaftda çəkilişlər reklam kartını göstərmək üçün sürüşdürülüb.

## Claude-un fayllarında lazım olan dəyişikliklər

UI inteqrasiyası mövcud `DominonlineAdsSubsystem.h` API-si ilə qurulub. UI üçün subsystem, provider, hesab xidməti və backend dəyişikliyi tələb olunmur. Parametrlər açıq olduqda UI razılıq tələbini yarım saniyə aralıqlarla oxuyur. SDK-nın `Ready` hadisəsi gəlməsə də məxfilik düyməsi yenilənə bilir.

## HƏLƏ YOXLANMAYIB

- Android APK və fiziki telefon. Google test reklamının açılması, UMP razılıq forması və faktiki ekran davranışı.
- Real AdMob rewarded vahidi və imzalı SSV ilə uçdan-uca coin yazılması.
