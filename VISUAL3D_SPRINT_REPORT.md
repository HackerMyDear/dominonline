# VISUAL3D sprint hesabatı — 2026-11-01

Tapşırıq: PARALLEL_VISUAL_SPRINT.md, A — 3D səhnə. Layihə: D:\Games\Unreal Projects\Dominonline.

Editor Win64 Development build uğurludur. 3D dəyişiklikləri tətbiq olunub, son testlər aşağıda göstərilir. Commit və staging edilməyib. UI/Config/gameplay/server/network mənbələrinə yazılmayıb. Əvvəldən olan commit olunmamış iş saxlanılıb.

## Yekun yoxlama

- Editor build: PASS, 35.09 saniyə. Log: [build-final.log](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/build-final.log>). İstifadə olunan son əmr planın `Build.bat DominonlineEditor Win64 Development ... -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=4` əmridir.
- Regression: 55/55 PASS. [Log](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_8_UnifiedTheme/Regression/unreal.log>), [summary](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_8_UnifiedTheme/Regression/summary.json>).
- UX102: 39/39 PASS, son desktop exposure gözləntisi daxil. [Nəticə və log qovluğu](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_2/Regression-20261101T014820Z-767d6a56b8e24133a0cf6bfb27479f8b>).
- Əlaqəli 3D testləri: 29/29 PASS — yeni 4 Visual3D testi, mövcud 13 BoardLayout testi, personaj/rig, preview və premium furniture/lighting yoxlamaları. [Log](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/final-related.log>), [automation index](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/FinalRelated/Automation/index.json>).
- ES31 landscape: 1/1 PASS. [Log](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_8_UnifiedTheme/ES31/unreal.log>).
- ES31 portrait: 1/1 PASS. [Log](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_8_UnifiedTheme/ES31Portrait/unreal.log>).
- Mobil işıq: 2/2 PASS, 6 world-only/face çəkilişi. [Log](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/MobileLightingFixed/unreal.log>), [ölçmələr](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/MobileLightingFixed/runtime-settings.json>). Seated üzlərdə kanal clipping-i 3%-lik həddin altındadır; test hədləri dəyişdirilməyib.
- Yekun GAME002B D3D11 render: 1/1 PASS, 65 screenshot, 235.46 saniyə. [Log](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/final-render.log>), [automation index](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/FinalRender/Automation/index.json>).
- Son render/ES31 loglarında material compile failure, default-material fallback və fatal error uyğunluğu tapılmadı.

## Əvvəl / sonra görüntüləri

Eyni kamera və ölçüdə ümumi baseline/yekun cütləri istifadə olunub. Bütün dəyişikliklər ayrıca təcrid olunmuş A/B deyil; canlı idle fazası, növbə və UI mətnləri fərqlənə bilər.

- 1600×900 üstdən: [əvvəl](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_011211/1600x900_03_OverheadHUD.png>) · [sonra](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_014925/1600x900_03_OverheadHUD.png>).
- 1600×900 oturaq: [əvvəl](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_011211/1600x900_04_SeatedHUD.png>) · [sonra](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_014925/1600x900_04_SeatedHUD.png>).
- 2000×920 geniş telefon, oturaq: [əvvəl](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_011211/2000x920_04_SeatedHUD.png>) · [sonra](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_014925/2000x920_04_SeatedHUD.png>).
- [Yekun 65 screenshot qovluğu](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_014925>).
- [Mobil səhnə və üz close-up çəkilişləri](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/MobileLightingFixed/Screens>).

## Prioritetlər üzrə dəyişikliklər

1. **Zəncir və daşlar.** `DominoBoardLayout.*`, `Domino3DPrototype.*`, `DominoTablePresentation.h`: V2 daş footprint-i və real mesh ölçüsü birlikdə 25% böyüdü (9.6×4.8 sm). Bütöv AABB mərkəzlənir; sərhəd hesabı xam başlanğıc nöqtəsinə deyil, mərkəzlənəcək bütöv footprint-ə baxır. 28 daş, qarışıq double/side və overlap testləri keçir. Yalnız qoyulmuş daşlara yumşaq kontakt lobe verilib; əldəkilərdə söndürülür. Üstdən eyni kadr cütündə mərkəz və ölçü fərqi görünür. Oturaq kadrda xallar daha görünəndir, lakin ən yaxın altı daşın bütün xallarının hər fiziki telefon ekranında rahat sayılması ayrıca qəbul yoxlaması olaraq qalır.

2. **Geniş telefon kamerası.** `DominoViewRig.cpp`: aspect >1.9 olduqda oturaq FOV tədricən 100°-dən 88°-yə sıxılır. 16:9 FOV/yerləşmə və portrait kompozisiyası əvvəlki qiymətlərinə qayıdır; resize testi keçir. 2000×920 cütündə masa və üç rəqib kadrı daha çox doldurur. Fiziki cihaz yoxlanmayıb.

3. **Personajlar.** `DominoCharacterPresentation.cpp`, üç `M_P0_*_Skin` və üç `A_V2_Idle_*`: isti tint, mat roughness floor, aşağı specular, subsurface və ES3.1 üçün .70 albedo headroom. Mövcud ayrı saç/papaq modelləri saxlanılıb. Spine/head treklərinə .25°/.65° əlavə nəfəs/baş mikro-hərəkəti verilib. Rig, klip müddəti, root/pelvis və digər lokal treklər qorunub; əllərin mövcud masa/rack pozu dəyişdirilməyib. [Animasiya readback hesabatı](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/idle-presence.json>). Oturaq 1600×900 cütü və mobil close-up-lar baxılıb.

4. **İşıq və örtük.** `DominoCafeEnvironmentV2.cpp`, `DominoPremiumTablePresentation.h`, `M_V2_HeroFelt`, `MI_V2_TableFelt`: zəngin tünd yaşıl, mövcud weave və kənar vignette; desktop otaq fill-ləri azaldılıb. Renderdə qalan bleaching-ə görə desktop exposure .80-dən -.30-a endirilib; mobil -.30 saxlanılıb. `DominoMaster102Test.cpp`-də yalnız icazəli desktop exposure gözləntisi yenilənib. Yekun overhead/seated kadrlarında örtük daha tünddür. Mobil səhnə və yanaq metrikləri PASS-dır.

5. **Rəqib daşlarının arxası.** `DominoCharacterPresentation.cpp`, yeni `M_V3D_TileBack`: tünd yaşıl üz və fil sümüyü kənar. Bir instanced komponent və yalnız public daş sayı saxlanılır; private pip məlumatı istifadə edilmir. 7→2→0 say testi keçir. Overhead və oturaq kadrlar müqayisə olunub.

6. **Xal materialı / qalan art.** `M_DominoPackPalette`: mövcud UV adacıqlarından sabit rəng seçilir, palette mip bleeding-i çıxarılıb; mesh, UV və daş dəyərləri dəyişməyib. Procedural-six fallback WPO sərhədi böyük daş ölçüsü üçün 4.25 sm edilib. Çay şüşəsinə əlavə dəyişiklik edilməyib. Çox uzaq və foreshortened sıx xallar hələ ekranın piksel sayından asılıdır.

## Tapılan və düzəldilən problemlər

- İlk iki Visual3D testi əvvəlcə mərkəzdən qaçma və geniş telefon FOV-u üçün FAIL verdi. Layout/kamera düzəlişindən sonra uyğun testlər PASS oldu.
- Scoped reviewer prospective preview-nun mövcud daşa üst-üstə düşməsini tapdı. Yeni test problemi təkrarladı. Preview və confirmed landing mövcud opening-ə bağlanır; daş endikdən sonra bütöv zəncir .35 saniyədə mərkəzə keçir. Mövcud preview/final bərabərliyi müqaviləsi saxlanılıb, UI dəyişikliyi tələb olunmadı. [Review qeydi](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/review-findings.md>). Reviewer minor tapmadı.
- Yeni sintetik 28-daş stress-i xam opening-distance limitinin istifadəyə yararlı sıraları rədd etdiyini göstərdi. Opt-in centered Fits bütöv AABB span-ına keçirildi; V1 hesabı saxlanılıb. [19/19 düzəliş yoxlaması](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/MathFixed/Automation/index.json>).
- İlk mobil işıq cəhdində seated yanaqlar clipping verdi. ES3.1-only albedo headroom ilə eyni test 2/2 PASS oldu; əvvəlki FAIL sübutu `Saved/Visual3D_Sprint/MobileLighting`-də saxlanılır.
- İlk geniş NullRHI seçimə render tələb edən `PremiumGameplay.Visual.Runtime` də düşmüşdü; o, tələb etdiyi flag olmadığına görə FAIL verdi. Unit seçimi açıq adlarla düzəldildi, 29/29 PASS alındı. Bu, məhsul xətası kimi təqdim edilmir.
- Build ləngliyi zamanı UBA və birbaşa cl müqayisə edildi. 2.575 GB PCH SATA HDD-də yerləşir. Faylı dəyişmədən 17.6 saniyə ardıcıl oxumaq keşlənməni sürətləndirdi; birbaşa cl exit0, ardınca normal build 106.17 saniyə, son build 35.09 saniyə ilə tamamlandı. OS/security/build config dəyişdirilməyib.

## Sərhədlər və qalan yoxlamalar

Fiziki Android: **HƏLƏ YOXLANMAYIB**. ES3.1 nəticələri Windows D3D11 mobile preview-dur. APK/cook bu nəticə kimi iddia edilmir. Oturaq altı daşın bütün xallarının fiziki ekranda rahat sayılması və çay şüşəsinin yekun vizual qəbulu açıqdır. Hər prioritet ayrıca təcrid edilmiş pixel A/B testindən keçirilməyib.

UI tərəfinə məcburi kod dəyişikliyi istəyi qalmayıb. Başqasının fayllarına yazılmayıb. Stage/commit yoxdur.

[Öz dəyişikliklərimizin manifesti](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/change-manifest.json>). Başlanğıc mənbə surətləri `Saved/Visual3D_Sprint/BaselineSource`, əvvəlki art paketləri `ArtBaseline` daxilində saxlanılıb. Yeni materialların ilk yaradılmış reviziyalarının əlavə surətləri manifestdə ayrıca işarələnib.
