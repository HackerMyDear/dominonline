# MASTER FIX-001 — Android və Windows təqdimat/input təmiri

## Əhatə və status

Səkkiz təsdiqlənmiş problem üçün C++ təqdimat, UMG/Slate giriş marşrutu və lokal QA testləri yeniləndi. Serverin oturacaq, növbə, daş sahibliyi, Domino 101, GAME-003 13 xal, mükafat və hesab iqtisadiyyatı qaydalarına toxunulmadı. **Windows Editor yığımı və başsız avtomat testlər keçib; fiziki Android toxunuşu, Android işıqlandırması və müstəqil multiplayer E2E hələ UNVERIFIED-dir.**

| # | Problem və müəyyən edilmiş səbəb | Dəyişiklik | Hazırkı sübut |
|---|---|---|---|
| 01 | V2 baxış istiqaməti fiziki oturacağa bağlanırdı; yan oturacaqda masa uzanırdı. | Hər lokal müştəri üçün sabit V2 kamera və nisbi Local/Across/Left/Right lövbərləri; yalnız təqdimat dəyişir. | Dörd oturacaq vahid testi PASS; Android cihazında UNVERIFIED. |
| 02 | Kamera uyğunlaşdırması əl daşlarını da masa sərhədinə qatırdı. | `FitTableCamera` masa zəncirinə fokuslanır, sərhədi genişləndirir; mövcud proyeksiya və placement yolu saxlanır. | Uzun zəncir Windows D3D11 kadrlarında hər iki ucu görünür; Android toxunma UNVERIFIED. |
| 03 | 3D əl masa keçid zonasında idi və HUD ilə toqquşa bilirdi. | Fiziki əl lövbəri keçədən kənara çəkildi; aşağıdakı HUD əl sırası lokal təqdimat sırasını istifadə edir. | 540×960 və 1280×720 Windows kadrları yoxlandı; kiçik Android ekranları UNVERIFIED. |
| 04 | Mobil renderdə rect işıqların görünməməsi masanı qaranlıq qoya bilərdi. | V2 masasına yalnız Android-də görünən, kölgəsiz yerli point fill əlavə olundu. | Windows səhnəsi göstərildi; həqiqi Android parlaqlığı və FPS UNVERIFIED. |
| 05 | Profil bloku və loqo eyni yuxarı zonaya düşürdü. | Loqonun portret mövqeyi profilin ölçülmüş alt sərhədindən hesablanır; profil eni məhdudlaşdırılır. | 540×960 Windows renderində üst-üstə düşmə yoxdur; Android safe area UNVERIFIED. |
| 06 | Bütöv ekran account qatının hit-test-i digər menyu düymələrini uda bilirdi; menyuya qayıdış fokusu zəif idi. | Struktur qat `SelfHitTestInvisible`, profil uşaqları kliklənən, bağlanmış modal bloklamayan; menyu açılarkən `UIOnly` fokus real menyu widgetinə verilir. | Pass-through və panel aç/bağla avtomat testi PASS; Android toxunuşu UNVERIFIED. |
| 07 | Əl sırası birbaşa replikasiya sırasından qurulurdu. | Daş dəyərlərini və indekslərini dəyişməyən lokal sıra; şəxsiyyət üzrə uzlaşma, üfüqi sürüşdürmə, hədəf vurğusu. | Lokal sıra/yenilənmə testi PASS; Android jesti UNVERIFIED. |
| 08 | Əldən masaya birbaşa drag yolu yox idi. | Slate mouse/touch capture, istiqamət həddi, barmaq izləyən ghost, mövcud placement target və `RequestPlayLeft/Right` marşrutu; ləğvdə geri qayıtma animasiyası. | Jest təsnifatı və tək sorğu testləri PASS; real touch/drop UNVERIFIED. |

## Kamera və oturacaq dizaynı

V2 lokal görünüşdə `Local = -SeatX`, `Across = +SeatX`, `Left = -SeatY`, `Right = +SeatY` lövbərləri istifadə olunur. İstənilən server oturacağı həmin cihazda aşağıdakı lokal əl mövqeyinə təqdim edilir. Serverin `SeatIndex`, cari növbə, dünya/masa transformu və qayda hesablamaları yerində qalır. Masa yerləşdirmə hədəfləri mövcud dünya proyeksiyasından alınır. Uyğunlaşdırma hesabında 3D əl masanın oynanan sərhədini böyütmür. Uzun zəncirin iki ucu Windows D3D11 540×1070 məhdud portret və 1280×720 landşaft kadrlarında görünür.

## Menyu və giriş mülkiyyəti

Account overlay bütün ekranı tutsa da onun struktur hissəsi keçidlidir. Profil düymələri və həqiqi modal uşaqları ayrıca giriş alır. Hesab paneli bağlandıqda başqa menyu düymələrinin üzərində şəffaf tutucu qalmır. `ADominoPlayerController` əsas menyu göstəriləndə `FInputModeUIOnly` fokusunu menyunun Slate widgetinə verir. QA bağlananda mövcud `NativeDestruct` menyu və ya oyun input rejimini qaytarır.

Əl sətrində üst Slate səth həm toxunuşu, həm siçanı tutur. `Pressed → Reorder` və `Pressed → BoardDrag` keçidi məsafə və istiqamət həddi ilə edilir; rejim seçildikdən sonra dəyişmir. Üfüqi buraxma yalnız lokal sıranı dəyişir. Yuxarı hərəkət mövcud qanuni hədəfləri göstərir; buraxma `TapAtLocalPosition` vasitəsilə əvvəlki turn/revision/server yoxlamalarından keçir. Etibarsız buraxma heç nə göndərmir və ghost qısa geri dönüş animasiyası oynadır. Uğurlu göndəriş üçün təkrar sorğu pending gate ilə saxlanır. Klassik tap ilə seç və masaya toxun davranışı qalır.

## DominoQA

Editor Standalone PIE-də konsolda `dominoQA` yazın və **MASTER FIX / MOBİL UX** bölməsini seçin. Bölmə oturacaq, kamera, fokus/input, modal, jest, son buraxma, göndəriş sayı, viewport və DPI-ni yalnız oxuyur. Beş düymə müvafiq `Dominonline.MasterFix001.*` lokal avtomat testlərini növbəyə qoyur: **KAMERA / 4 OTURACAQ**, **MENYU KEÇİDLƏRİ**, **ƏL SIRALAMASI**, **DAŞ SÜRÜŞDÜRMƏ**, **BÜTÜN UX TESTLƏRİ**. Bu düymələr canlı matç və hesabı simulyasiya ilə dəyişmir. Mövcud Standalone PIE, Shipping və hesab təhlükəsizlik məhdudiyyətləri saxlanıb.

## Dəyişən fayllar

- `Source/Dominonline/DominoPlayerController.cpp/.h`, `DominoViewRig.cpp`: kamera, təqdimat lövbərləri, menyu fokusu, QA diaqnostika girişi.
- `Source/Dominonline/DominoPrototypeHUDWidget.cpp/.h`, `DominoCafeHUD.cpp`, yeni `DominoHandGestureWidget.cpp/.h`: lokal əl sırası, toxunma/siçan jesti, ghost və placement.
- `Source/Dominonline/DominoMainMenuWidget.cpp/.h`, `DominoCafeMenu.cpp`, `DominonlineAccountWidget.cpp/.h`: menyu hit-test və responsiv profil/loqo.
- `Source/Dominonline/DominoCafeEnvironmentV2.cpp`: Android üçün kölgəsiz masa fill işığı.
- `Source/Dominonline/DominonlineQAControlCenter.cpp/.h`: mobil UX diaqnostikası və təhlükəsiz test düymələri.
- Yeni `Source/Dominonline/DominoMasterFix001Test.cpp`, yenilənmiş `DominoMobilePresentationTest.cpp`: avtomat yoxlamalar və test widgetlərinin ömür idarəsi.
- `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp`: bu işə aid ekran görüntüləri üçün ayrıca `Saved/MasterFix001/Screens` yolu.

Bu tapşırıqda `.uasset` və xəritə aktivləri dəyişdirilmədi. İş sahəsində əvvəlcədən başqa dəyişikliklər mövcud idi; onlar sıfırlanmadı.

## Yığım və test sübutu

- Windows `DominonlineEditor Win64 Development` (`-NoXGE -MaxParallelActions=1`): son düzəlişdən sonra **PASS**.
- Birləşdirilmiş yekun avtomat sıra: **22 PASS, 0 FAIL** (`Saved/Automation/MasterFix001FinalTests/index.json`). Buraya 5 yeni `Dominonline.MasterFix001.*` və 17 seçilmiş UI, placement, GameFlow, bot, QA, reward, GAME-003 regresiyası daxildir. GAME-003 13 xal ssenariləri bu sırada keçib.
- Windows D3D11 tam vizual və menyu–oyun–menyu turu: **0 PASS, 1 FAIL** (`Saved/Automation/MasterFix001VisualBrandTourFinal/index.json`); 36 kadr `Saved/MasterFix001/Screens` altında yaradıldı. Yeddi xəta yalnız 1170/1200 tələb olunan pəncərə hündürlüyünün bu monitor tərəfindən 1070-ə məhdudlaşdırılmasıdır. Menyu fokusu üzrə əvvəl görülən iki xəbərdarlıq son düzəlişlə **0** oldu. Keçid turu tamamlandı, lakin bütöv vizual test viewport səbəbindən FAIL olaraq qalır; 540×960 və 1280×720 kadrları əl ilə yoxlandı.

## Qalan məhdudiyyətlər

Başsız testlər real Android toxunmasını, Android GPU işığını, klaviatura/safe area davranışını və şəbəkəli iki cihazı yoxlamır. Windows vizual kadrlar bu yoxlamaların əvəzi sayılmır. Menyu düymələrinin təkrar real toxunuşları, əl dragının fiziki jest hissi, 4 oturacaq üzrə çox cihazlı baxış və mobil performans **UNVERIFIED** qalır. Tam portret 540×1170/1200 masaüstü kadrları monitor limiti səbəbindən **BLOCKED** oldu.

Android build, cook, APK/AAB/OBB package və sign edilmədi. Cloudflare deploy, Supabase istehsal data/balans dəyişikliyi, canlı reward əməliyyatı, Git stage və commit edilmədi. `PILOT_ENABLED=false` saxlanıldı.

## Android Manual QA Checklist

1. Dörd cihaz/oturacaqda lokal əl aşağıda, komanda yoldaşı qarşıda, rəqiblər solda/sağda və masa rahat görünürmü? Növbə/yerləşdirmə uyğunluğunu yoxlayın.
2. Portret və landşaftda uzun zəncirin hər iki ucu görünür və toxunula bilirmi? HUD hədəfləri örtürmü?
3. Yeddi daşın hamısı rahat oxunur/toxunulurmu və əl masadakı kritik daşları gizlətmir?
4. Kafe hər oturacaqda qara boşluq olmadan görünürmü? Real cihaz FPS və batareya/istilik göstəricisini yoxlayın.
5. Hesab paneli, loqo və əsas düymələr müxtəlif safe area/aspektlərdə ayrıdırmı?
6. Menyu → oyun → menyu, hesab → bağla, ayarlar → bağla, şifrə paneli → geri dövrələrini bir neçə dəfə toxunma ilə keçin.
7. Daşı üfüqi sürüşdürüb əl daxilində yenidən düzün; yeni əl gələndə sıra sabit qalırmı və gediş göndərilmir?
8. Daşı yuxarı çəkib sol/sağ qanuni uca buraxın; qeyri-qanuni hədəf və ləğv zamanı daş qayıdırmı, yalnız bir gediş göndərilirmi, tap ilə yerləşdirmə qalırmı?

