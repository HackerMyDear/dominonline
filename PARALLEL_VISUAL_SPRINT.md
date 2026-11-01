# Paralel vizual sprint — Claude (UI) + Codex 6.1 (3D səhnə)

Tarix: 2026-11-01. Bu plan "start" əmri gələnə qədər icra olunmur.

## Audit — nə gördüm

Mənbə: GAME002B rendered screenshotlar (`Saved/GAME002B/Rendered_20261031_224529`), portrait çəkilişlər (`Saved/Master10_2/Rendered-20261031T072334Z-…/Screens`), telefondan göndərilən oturaq səhnə şəkli.

### 3D səhnə (Codex tərəfi)
1. **Masadakı zəncir oxunmur.** Üstdən görünüşdə oynanmış daşlar çox kiçikdir və zəncir masanın sağ yarısına sıxılıb, mərkəzdə deyil. Oturaq görünüşdə daşların xalları demək olar görünmür. Daşlar masanın üstündə "üzür", kontakt kölgəsi yoxdur.
2. **Personajlar plastik görünür.** Dəri ağ və parlaqdır, başlar eyni cür keçəldir, üz ifadəsi yoxdur. Əllər daş sırasının üstündə sabit asılı qalır, nəfəs və ya mikro hərəkət yoxdur. Köhnə hesabatlarda da açıq qalan bloklayıcılar: `FINAL_MAX_VISUAL_PASS.md` saç/ifadə, qeyri-şəffaf çay stəkanı, aşağı keyfiyyətli xal teksturası.
3. **Masa örtüyü həddən artıq açıq mint yaşılıdır** (xüsusən üstdən görünüşdə). İşıq yastıdır: masanın üstündə isti işıq hovuzu, kənarlarda isə qaranlıq çayxana atmosferi yoxdur.
4. **Rəqiblərin daşları masanın kənarında ağ çubuqlar kimi görünür**, tərs çevrilmiş domino daşı kimi oxunmur.
5. **Telefonda oturaq kamera çox genişdir.** Geniş ekranda (19.5:9) masa kiçik qalır, səhnənin çox hissəsi otağa gedir. Kamera FOV-u ekran nisbətinə uyğunlaşmır.

### UI (Claude tərəfi)
1. **Portrait HUD dağınıqdır.** Hesab və növbə panelləri ortağın üzünü örtür, "Keç" düyməsi masadakı daşların üstünə düşür, əl paneli lazımsız dərəcədə hündürdür.
2. **Oyunda "Dominonline" brend paneli** yer tutur, heç bir funksiyası yoxdur.
3. **Oyunçu panelləri** ("Sol / 7") kiçik avatar və quru mətndən ibarətdir. Növbə animasiyası, taymer halqası və kompüter səviyyəsi nişanı yoxdur.
4. **Əsas menyu:** 1600×900-da aşağıdakı "Dostlarla oyna" kartı kəsilir. DEV düyməsi hər yerdə görünür.
5. **Oyun menyusu:** uzun izah mətni var, jiroskop və həssaslıq düymələri tapılmır.
6. **GAME002B testi əvvəldən FAIL olur:** əsas menyunun Ayarlar pəncərəsində "scroll footer-dən əvvəl bitməlidir" yoxlaması 3 dəfə keçmir.
7. **Mikro-animasiyalar azdır:** düymə basılması, panel keçidləri, xalın sayılaraq artması.

## Fayl sahibliyi (toxunulmaz sərhəd)

| Sahə | Sahib | Fayllar |
|---|---|---|
| 3D səhnə, işıq, material, personaj, daş aktorları, kamera rig | **Codex** | `DominoCafeEnvironmentV2.*`, `DominoCafeEnvironment.*`, `DominoCafeBackgroundActivity.*`, `DominoCharacterPresentation.*`, `DominoShufflePresentation.*`, `Domino3DPrototype.*`, `DominoBoardLayout.*`, `DominoPremiumTablePresentation.h`, `DominoTablePresentation.h`, `DominoViewRig.*`, `Content/Art/**`, `Content/Maps/**`, `ArtSource/**`, onların öz testləri (`DominoCharacterPresentationTest.cpp`, `DominoMaster102Test.cpp` yalnız exposure sətirləri, yeni `Domino*Visual3D*Test.cpp`) |
| UMG UI, menyular, HUD, mətn, controller | **Claude** | `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget.*`, `DominoMainMenuWidget.*`, `DominoCafeMenu.cpp`, `DominoHandEndWidget.*`, `DominoMatchEndWidget.*`, `DominoTileFaceWidget.*`, `DominoPresentationStyle.h`, `DominoMobilePresentation.*`, `DominoTextCatalog.inl`, `DominonlineAccountWidget.*`, `DominoSeatLobbyWidget.*`, `DominoPlayerController.*`, `DominoGame002BVisualTest.cpp`, `DominoMobilePresentationTest.cpp` |
| Oyun qaydaları, server, şəbəkə, iqtisadiyyat | **heç kim** | `DominoGameMode.*`, `DominoGameState.*`, `DominoBoard.*`, `Dominonline*Subsystem*`, `Dominonline.Build.cs`, `Config/**`, Worker/Supabase |

Başqasının faylında dəyişiklik lazım gələrsə, onu etmə: hesabatda "X faylında Y lazımdır" kimi yaz.

## Ortaq qaydalar (hər iki tapşırıqda)
- Git: `reset`, `checkout -- .`, `clean`, `stash`, force push, remote əlavə etmək, fayl silmək **qadağandır**. Commit və staging yalnız istifadəçi istəyəndə.
- İşçi qovluqda başqasının commit olunmamış işi var. Ona toxunma, formatlama və ya "təmizləmə" etmə.
- Build: `Build.bat DominonlineEditor Win64 Development "-Project=<uproject>" -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=4`. Build sənin toxunmadığın faylda sınarsa, onu düzəltmə. Digər agent həmin faylı hələ redaktə edir, 2–3 dəqiqə gözlə və yenidən cəhd et.
- Unreal prosesləri ardıcıl işləyir. Editor və ya test açmazdan əvvəl `Get-Process UnrealEditor*` ilə yoxla. Proses varsa, bitməsini gözlə. Eyni anda iki Unreal prosesi açma.
- **Render (-d3d11, GAME002B, -game) build ilə eyni vaxtda işlətmə.** Kompüterdə Intel UHD 770 var, video yaddaşı sistem RAM-ı ilə bölüşür. 2026-11-01 03:41-də GAME002B render başlanğıcda `E_OUTOFMEMORY` ilə çökdü, çünki eyni anda C++ build gedirdi. Renderdən əvvəl `Get-Process cl,UnrealBuildTool,dotnet,UnrealEditor* -ErrorAction SilentlyContinue` boş olmalıdır.
- Remote production/pilot Worker, real Supabase datası, billing, real Coin/XP: toxunma.
- Keystore yaratma, parol yazma.
- Sübut olmadan PASS yazma. Fiziki cihaz yoxlaması həmişə "HƏLƏ YOXLANMAYIB" kimi qeyd olunur.
- Hər iş sonunda qısa hesabat yaz: nə dəyişdi, hansı testlər keçdi (log yolu ilə), screenshot yolları, nə yoxlanmayıb.

---

## TAPŞIRIQ A — Codex 6.1 (3D səhnə və personajlar)

Kopyala və Codex-ə ver:

```
Sən Dominonline (Unreal Engine 5.8, C++) layihəsində 3D vizual tərəfi işləyirsən. Layihə: D:\Games\Unreal Projects\Dominonline. Paralel olaraq başqa agent (Claude) UI/HUD/menyu fayllarında işləyir. Fayl sərhədlərinə ciddi əməl et.

SƏNİN FAYLLARIN (yalnız bunlara yaz):
Source/Dominonline/DominoCafeEnvironmentV2.*, DominoCafeEnvironment.*, DominoCafeBackgroundActivity.*, DominoCharacterPresentation.*, DominoShufflePresentation.*, Domino3DPrototype.*, DominoBoardLayout.*, DominoPremiumTablePresentation.h, DominoTablePresentation.h, DominoViewRig.*, Content/Art/**, Content/Maps/**, ArtSource/**, DominoCharacterPresentationTest.cpp, DominoMaster102Test.cpp (yalnız exposure gözləntisi), yeni test faylların (məs. DominoVisual3DTest.cpp).
TOXUNMA: DominoCafeHUD.cpp, DominoPrototypeHUDWidget.*, DominoMainMenuWidget.*, DominoCafeMenu.cpp, DominoHandEndWidget.*, DominoMatchEndWidget.*, DominoTileFaceWidget.*, DominoPresentationStyle.h, DominoMobilePresentation.*, DominoTextCatalog.inl, DominoPlayerController.*, DominoGameMode.*, DominoGameState.*, DominoBoard.*, Config/**, Dominonline.Build.cs. Bunlarda dəyişiklik lazımdırsa, etmə, hesabatda yaz.

PRİORİTET SIRASI:
1. Masadakı zəncirin oxunması: oynanmış daşları masada daha böyük və aydın et, zənciri örtüyün mərkəzində saxla və kənara çıxmasın. Daşlara kontakt kölgəsi (və ya yumşaq AO) ver ki, "üzməsinlər". Hədəf: 1600x900 üstdən görünüşdə xallar rahat sayılsın; oturaq görünüşdə ən azı ən yaxın 6 daşın xalları oxunsun. Mövcud board layout testləri keçməlidir (zəncir dönmələri, 28 daş).
2. Telefonda oturaq kamera: geniş ekranlarda (aspect > 1.9) masa ekranda çox kiçik qalır. DominoViewRig-də FOV/kamera məsafəsini ekran nisbətinə görə uyğunlaşdır ki, masa və 3 rəqib kadrı doldursun. 16:9 görünüşü dəyişməsin.
3. Personajlar: dəri ağ-plastik görünür. Skin materiallarını (M_P0_*_Skin) daha isti, mat, subsurface hissli et. Başlara variasiya ver (saç və ya papaq). Oturan personajlara yüngül nəfəs və baş hərəkəti əlavə et. Əllər daş sırasına təbii otursun.
4. İşıq və örtük: örtük çox açıq mint yaşılıdır. Onu daha tünd, zəngin yaşıla çək və incə parça teksturası/vignette ver. Masanın üstündə isti işıq hovuzu, kənarlarda daha qaranlıq və isti çayxana atmosferi yarat. Desktop exposure hazırda .80, mobil -0.30-dur (DominoPremiumTablePresentation.h). Mobil ES3.1 ilə vizual paritet saxla.
5. Rəqiblərin daşları: masanın kənarındakı ağ çubuqlar tərs çevrilmiş domino daşları kimi oxunsun.
6. Qalan vaxt olarsa: çay stəkanının şəffaflığı, xal teksturasının keskinliyi.

YOXLAMA:
- Build: Build.bat DominonlineEditor Win64 Development "-Project=D:\Games\Unreal Projects\Dominonline\Dominonline.uproject" -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=4. Editor bağlı olmalıdır. Sənin toxunmadığın faylda build sınarsa, onu düzəltmə: 2-3 dəqiqə gözlə və yenidən cəhd et.
- Testlər: tools/validate_master108_theme.ps1 -Suite Regression (55/55 olmalıdır), -Suite ES31 və -Suite ES31Portrait, tools/validate_master106_mobile_lighting.ps1. Rendered yoxlama: UnrealEditor.exe "<uproject>" /Game/Maps/CafeGameplay_V2 -game -d3d11 -windowed -ForceRes -unattended -nop4 -nosplash -nosound -NoAutoSave -Game002BVisual -ExecCmds="Automation RunTests Dominonline.GAME002B.Rendered.Review" -TestExit="Automation Test Queue Empty". Screenshotlar Saved/GAME002B/Rendered_*/ qovluğuna düşür. GAME002B-də MainSettings "scroll footer" xətası əvvəldən var, o sənin işin deyil.
- Hər Unreal prosesindən əvvəl Get-Process UnrealEditor* yoxla. Başqa proses gedirsə, gözlə. Eyni anda iki Unreal prosesi açma.
- Hər prioritetdən əvvəl və sonra eyni kameradan screenshot çək və müqayisə et.

QADAĞALAR: git reset/checkout -- ./clean/stash/force push/remote əlavə etmək/fayl silmək olmaz. Commit və staging etmə. İşçi qovluqdakı başqa commit olunmamış işə toxunma. Remote Worker, real Supabase, billing, real Coin/XP-yə toxunma. Keystore yaratma, parol yazma. Sübutsuz PASS yazma, fiziki telefon yoxlamasını "HƏLƏ YOXLANMAYIB" kimi qeyd et.

SONDA: VISUAL3D_SPRINT_REPORT.md yaz. Hər prioritet üçün: nə dəyişdi (fayllar), əvvəl/sonra screenshot yolları, test nəticələri (log yolu ilə), nə yoxlanmayıb, UI tərəfinə lazım olan istəklər.
```

---

## TAPŞIRIQ B — Claude (UI, HUD, menyular)

Mən "start" deyiləndə bunu işləyəcəyəm:

1. **Cari HUD işini bitirmək:** geniş ekranda HUD kənarlara çəkilir və bir az kiçilir, ətrafa bax düymələri yoxdur, jiroskop standart olaraq bağlıdır. Build/test nəticəsini yoxlayıb render screenshotları ilə təsdiqləyəcəyəm.
2. **Portrait HUD-u yenidən düzmək:** brend, hesab və növbə bir yığcam üst zolağa birləşir və ortağın üzünü açıq qoyur. "Keç" düyməsi masadan çıxır, əl paneli kiçilir.
3. **Oyunda brend panelini çıxarmaq** və boşalan yeri növbə/taymer üçün istifadə etmək.
4. **Oyunçu panellərini təzələmək:** daha böyük avatar, daş sayı çipi, aktiv növbədə yumşaq parıltı və taymer halqası, kompüter matçında səviyyə nişanı ("Səviyyə 3").
5. **Əsas menyu:** 1600×900-da kəsilən kartı düzəltmək, DEV düyməsini yalnız dev build-də göstərmək, kart hündürlüklərini bərabərləşdirmək.
6. **Oyun menyusu:** izah mətnini qısaltmaq; jiroskop, giro və toxunma həssaslığını "Kamera" bölməsində görünən açar şəklində toplamaq.
7. **GAME002B MainSettings xətasını həll etmək:** "scroll footer-dən əvvəl bitməlidir" yoxlaması.
8. **Mikro-animasiyalar:** düymə basılanda kiçilmə, panel açılıb-bağlanma keçidləri, əl sonunda xalın sayılaraq artması.

Yoxlama: Regression 55/55, UX102 39/39, ES31/ES31Portrait, GAME002B render (MainSettings xətası daxil hamısı PASS), portrait screenshotları (720×1560, 1080×2400) və geniş telefon (2000×920) gözlə yoxlanır. Commit olmayacaq.
