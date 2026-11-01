# Visual3D Sprint 2 — 2026-11-01

Tapşırıq: `AUDIT_2026-11-01_POST_SPRINT.md`, A0 → A2 → A1. Baza: `f228c54`. Yekun nəticə: A0, A2 və A1 icrası tamamlandı; aşağıdakı avtomatik yoxlamalar PASS..

## A0 — zəncirin təhlükəsiz çərçivələnməsi

`Domino3DPrototype.h/.cpp` oynanmış, ictimai daşların dünya koordinatlarındakı AABB-sini verir. Hesab cari yerləşmə/recenter vəziyyətini və yekun vəziyyəti birlikdə əhatə edir. `DominoViewRig.cpp` standart üstdən kameranı bu sərhədə uyğun arxaya/yuxarı çəkir; otağın hündürlük həddi çatarsa FOV-u genişləndirir. HUD üçün üst 160, alt 200 design px, əlavə 12 px və yanlarda 48 design px ayrılır; DEV küncü də daşdan aralanır.

Zoom və sürüşdürmə həmin uyğunlaşdırılmış kamera üzərindən hesablanır. İlk kiçik toxunuşda əvvəlki kameraya sıçrama ayrıca RED→GREEN testi ilə düzəldildi. Mövcud explicit Fit, oturaq və menyu yolları saxlanılıb.

28 daş, üç böyümə istiqaməti və 720×1070 / 1280×720 / 2000×920 üçün həqiqi UE proyeksiya matrisi ilə bütün daş küncləri yoxlanır. Mövcud board/preview/landing testləri də keçir.

Portrait müqayisəsi: [əvvəl](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261101T084424Z-b5cf3ee1b46845989eb9c5e57307e7f1/Screens/Gameplay_720x1070_Table.png>) · [sonra](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261101T124322Z-120262d7589b4f60ae0c6c24ed6e3173/Screens/Gameplay_720x1070_Table.png>). Dar portrait: [540×1070 sonra](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261101T124322Z-120262d7589b4f60ae0c6c24ed6e3173/Screens/Gameplay_540x1070_Table.png>). [1280×720 sonra](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261101T124322Z-120262d7589b4f60ae0c6c24ed6e3173/Screens/Gameplay_1280x720_Table.png>).

## A2 — oturaq kamera

Landscape kamera irəli baxışda 47 sm irəli çəkilib; hündürlük 156→158 sm, pitch −22→−25°, FOV 16:9-da 94°, geniş telefonda təxminən 84° olur. ±24° yan baxışa keçdikcə əvvəlki geniş kompozisiyaya yumşaq qayıdır ki, çay və şəkər qabı əl panelinin arxasına düşməsin. Menyu və portrait oturaq kompozisiyalarının ayrıca budaqları qorunub.

Eyni 104 sm-lik zəncir eni üçün ekran payı 1280×720-də **22.7%→32.2%**, 2000×920-də **27.2%→37.4%** oldu. Üç rəqibin baş mərkəzi kadrda qalır. Renderdə oyunçunun öz kreslosunun əvvəl tutduğu ön sahə azalıb.

Eyni mobil world-only fixture: [əvvəl](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/MobileLightingFixed/Screens/03_Seated_WorldOnly_ES31.png>) · [sonra](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/AcceptedMobileLighting/Screens/03_Seated_WorldOnly_ES31.png>).

Geniş telefon HUD-u: [2000×920 əvvəl](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_084027/2000x920_04_SeatedHUD.png>) · [2000×920 sonra](<D:/Games/Unreal Projects/Dominonline/Saved/GAME002B/Rendered_20261101_124649/2000x920_04_SeatedHUD.png>).

## A1 — personaj geometriyası və ifadələr

Across/Mature üçün bütöv, yivli saç geometriyası əlavə edildi. Young-un mövcud saç forması və Elder-in papağı saxlanıldı. Hər üçündə qeyri-şəffaf, səthə oturdulmuş iki qaş və iki qanadlı bığ geometriyası var. İlk renderdə buruna yaxın düşən bığ aşağı çəkildi və filtrum açıq saxlanıldı; DCC yoxlaması bu şərtləri də qoruyur.

Hər üç modelin hər iki LOD-unda `V3D_Think`, `V3D_Joy`, `V3D_Disappointed` morph-ları var. `DominoCharacterPresentation.cpp` mövcud ictimai növbə, pass və nəticə siqnallarından istifadə edərək onları yumşaq qarışdırır və neytral vəziyyətə qaytarır. Bot qərarları və oyun qaydaları dəyişməyib.

Dəriyə ortaq, prosedurla yaradılmış 256×256 normal/detail teksturası qoşuldu; boyun maskası və əvvəlki mobil işıq kalibrasiyası qorundu. Altı skin/hair materialında MorphTargets shader istifadəsi diskə saxlanıldı; cooked build-də fallback riski ayrıca unit testlə yoxlanır. Əsas gövdə koordinatları, UV-lər, çəkilər və 101 sümüklü rig müqaviləsi dəyişməyib. Skeleton, beş mövcud animasiya və iki geyim materialı üçün **8/8 paket hash-i eynidir**. Təkrar import da bu yoxlamadan keçib. LOD0 təxminən 34–35 min, LOD1 15–16 min üçbucaqdır.

Mobil üz müqayisəsi: [Across əvvəl](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint/MobileLightingFixed/Screens/05_Face_Across_WorldOnly_ES31.png>) · [Across sonra](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/AcceptedMobileLighting/Screens/05_Face_Across_WorldOnly_ES31.png>). [Left sonra](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/AcceptedMobileLighting/Screens/04_Face_Left_WorldOnly_ES31.png>) · [Right sonra](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/AcceptedMobileLighting/Screens/06_Face_Right_WorldOnly_ES31.png>).

İfadələr: [neytral](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/Expressions/Screens/Across_Neutral_ES31.png>) · [düşünür](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/Expressions/Screens/Across_Think_ES31.png>) · [sevinir](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/Expressions/Screens/Across_Joy_ES31.png>) · [narazı](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/Expressions/Screens/Across_Disappointed_ES31.png>).

## Yoxlama və sübut

- Standart Win64 Development Editor build: **PASS, 160.29 s** — [log](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/build-side-qa.log>).
- Əlaqəli testlər: **34/34 PASS** — [log](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/final-accepted-related.log>). BoardLayout, preview/landing, kamera, identity, morph-ların hər iki LOD-u və reaksiyalar daxildir.
- Regression: **55/55 PASS** (6 test warning ilə; guest/transport xəta ssenariləri və transient widget world-context mesajları) — [sübut](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/AcceptedRegression/Automation/index.json>).
- UX: **39/39 PASS** — [sübut](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_2/Regression-20261101T123802Z-a9eb6810bfb048bea31b5fb5b474f85d/Automation/index.json>).
- Mobil işıq: **2/2 PASS**, altı world/face çəkilişi, dəyişdirilməmiş parlaqlıq/cheek hədləri — [summary](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/AcceptedMobileLighting/summary.json>).
- ES3.1 landscape və portrait: **hər biri 1/1 PASS** — [landscape](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/AcceptedES31/summary.json>), [portrait](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/AcceptedES31Portrait/summary.json>).
- İfadə renderi: **1/1 PASS**, **12 PNG**, **9/9** üz piksel müqayisəsi — [log](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/accepted-expressions.log>). İfadələrdə ən az 3427 üz pikseli dəyişir. İfadə testinin sabit EV2 kamerası yalnız müqayisə üçündür; oyunun avtomatik ekspozisiyası ayrıca mobil işıq testində yoxlanıb.
- UI/kamera Capture: **1/1 PASS, 50/50 PNG ölçü yoxlaması** — [summary](<D:/Games/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261101T124322Z-120262d7589b4f60ae0c6c24ed6e3173/summary.json>).
- GAME002B rendered review: **1/1 PASS, 65 PNG** — [log](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/final-render.log>), [index](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/FinalRender/Automation/index.json>).
- DCC: [geometriya/rig sübutu](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/character-dcc.json>), [qəbul testi](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/character-green.json>), [Unreal importu və hash-lər](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/character-import.json>).

İlkin uğursuz testlər silinməyib: `Red`, `CameraGreenFaceRed`, `NavigationRed`, `ExpressionsInitial` və uyğun loglar. İlk Capture 50 şəkil çıxarsa da, altı yan-baxış prop/HUD toqquşması üzündən FAIL idi; şəkil sayı təkbaşına PASS sayılmadı. İfadə testinin ilk ROI-si qaşları əhatə etmirdi; sahə düzəldildi, eyni 80 piksel həddi saxlanıldı. Materialların morph istifadəsi barədə warning-lər də saxlanmış bayraqlar vasitəsilə həll edildi. [Rəy və düzəlişlər](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/review-findings.md>).

## Sərhədlər və HƏLƏ YOXLANMAYIB

Yazılan mövcud source faylları: `Domino3DPrototype.h/.cpp`, `DominoViewRig.cpp`, `DominoCharacterPresentation.cpp`, `DominoVisual3DTest.cpp`. İki yeni Visual3D test faylı, dörd Blender/Unreal skripti və ayrıca `Visual3DSprint2` DCC çıxışları əlavə edilib. Doqquz mövcud art paketi (3 mesh, 6 material) və bir yeni normal teksturası dəyişiklik sahəsidir. Tam siyahı: [manifest](<D:/Games/Unreal Projects/Dominonline/Saved/Visual3D_Sprint2/change-manifest.json>).

Claude-un UI/audio/controller, Config, gameplay, backend və Build.cs fayllarına yazılmayıb. Başqa prosesin import/build növbəsi görüləndə öz build-i dayandırılıb; başqa proses dayandırılmayıb. Testlər ardıcıl işlədilib. Commit və staging edilməyib. Əvvəldən mövcud engine Python plugin startup xətası (audit T1) saxlanılıb. Yekun işıq, ifadə, Capture və GAME002B loglarında morph usage/material fallback və shader compile xətası aşkarlanmadı.

- **Fiziki Android: HƏLƏ YOXLANMAYIB.** Cihaz FPS/frame time, istilik, batareya və toxunma yoxlaması yoxdur; bu nəticələr Win64 D3D11 ES3.1 preview-dur.
- Fiziki telefonda altı yaxın daşın xallarının rahat sayılması və bütün notch/safe-area variantları ayrıca cihaz qəbuludur.
- Yaw/translated rig-lərin bütün kombinasiyaları və animasiyanın hər aralıq kadrı üzrə exhaustive görüntü testi aparılmayıb.
- Əvvəl/sonra şəkilləri eyni mövcud fixture/kameralardan götürülüb; personaj və kamera dəyişikliklərinin hər biri ayrıca izolyasiya olunmuş A/B run deyil.

UI sahibinə bloklayan əlavə dəyişiklik tələbi yoxdur.
