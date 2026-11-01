# MASTER 10.6 — Mobil İşıq Balansı və Sifət Kontrastının Tənzimlənməsi Hesabatı

- **Tarix:** 29 Oktyabr 2026
- **Layihə (aktiv kök qovluq):** `D:\Games\Unreal Projects\Dominonline` *(köhnə `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline` qovluğunda yalnız boş `Saved` qalıb; aktiv UE 5.8.3 layihəsi `D:\Games\Unreal Projects\Dominonline` ünvanındadır)*
- **Mühərrik və Hədəf Render Yolu:** Unreal Engine 5.8.3 — Mobile Forward Renderer (`ES3_1` / Android Vulkan & OpenGL ES, `r.MobileHDR=True`, `r.Mobile.EyeAdaptation=1`, `r.EyeAdaptationQuality=2`, `r.Mobile.Forward.EnableLocalLights=1`)
- **Ümumi Status:**
  - **Mühəndislik, Win64 ES3.1 mobil render doğrulaması, yaxın plan sifət testləri, 23 reqressiya testi və yeni Android Development ARM64 APK paketləmə/audit:** **KEÇİB**
  - **Fiziki Android telefonda yeni APK-nın canlı sınağı:** **HƏLƏ YOXLANMAYIB** *(bu mühitə fiziki ADB cihazı qoşulmayıb; Win64 ES3.1 mobil önizləməsi fiziki telefon sübutu kimi təqdim edilmir)*

---

## 1. Müəyyən Edilən Kök Səbəblər və Sübutlar

Fiziki Android cihazda müşahidə olunan **“ümumi səhnənin həddindən artıq işıqlı olması, personajların sifətlərinin masa tərəfinin ağarıb detallarını itirməsi, əks/kölgə tərəfinin isə həddindən artıq qaranlıq qalması”** simptomu tək bir parametrin deyil, beş müstəqil texniki amilin üst-üstə düşməsi nəticəsində yaranıb. Bütün səbəblər mühərrik mənbə kodu, render konfiqurasiyası və piksel ölçmələri ilə sübuta yetirilib:

### Kök Səbəb 1 — Fotometrik Vahid Uyğunsuzluğu (`113×` masa işığı gücü fərqi)
- **Sübut (`Engine/Source/Runtime/Engine/Private/Components/LocalLightComponent.cpp:190-214`, `GetUnitsConversionFactor`):**
  - UE 5.8-də `Unitless` nöqtə/düzbucaqlı işıq üçün daxili shader çarpanı `16.0`-dır: Desktop rejimindəki `TableKeyLight` (`1100 Unitless`) daxili olaraq `1100 × 16 = 17,600` vahid güc yaradır (kürəvi ekvivalenti təxminən **`22.12 lümen`**).
  - `Lumens` vahidində isə nöqtə işığı `10000 / (4π) ≈ 795.77` çarpanı ilə hesablanır: MASTER 10.5-də əlavə edilmiş `MobileTableFill = 2500 Lumens` daxili olaraq **`1,989,437`** shader intensivliyi yaradırdı — bu, Desktop əsas masa işığından **`113.0 dəfə`**, mobil arxa masa işıqlarından (`27.14 lm`) isə **`92.1 dəfə`** güclü idi.

### Kök Səbəb 2 — Auto Exposure Tavan Kilidlənməsi (`ExposureMaxLuminance = 4.0 cd/m²`) + `+2.2 EV` Bias
- **Sübut (`Source/Dominonline/DominoCafeEnvironmentV2.cpp`, `Saved/Master10_5_ExposureHotfix/Win64ES31/runtime-settings.json`):**
  - MASTER 10.5-də `AutoExposureApplyPhysicalCameraExposure = false` ilə `AEM_Histogram` seçilmişdi. Bu rejimdə Histogram onsuz da `[LowPercent, HighPercent]` aralığını orta boz səviyyəyə normallaşdırır; onun üzərinə əlavə edilən **`+2.2 EV` bias** görüntünü xətti olaraq **`2^2.2 = 4.59×`** parlaqlaşdırırdı.
  - Eyni zamanda `ExposureMaxLuminance = 4.0 cd/m²` (`EV100 ≈ +2.0`) tavanı `2500 lm` masa işığı altında dolub kilidlənirdi (`saturated ceiling`), yəni kamera səhnəni qaraltmaq (stop-down) imkanını itirirdi. Nəticədə MASTER 10.5 ES3.1 `02_Overhead_WorldOnly_ES31.png` görüntüsündə mərkəzi displey parlaqlığı **`0.8365`** səviyyəsinə qalxmışdı (MASTER 10.2 Desktop referansı isə **`0.4119`** idi).
  - Bundan əlavə, `AutoExposureLowPercent = 80 / HighPercent = 98` kölgəli piksellərin ilk 80%-ni nəzərə almamaqla yanaşı, yalnız ən parlaq sahələrə görə tənzimləmə aparırdı.

### Kök Səbəb 3 — Mobil Forward Rendererdə Sıfır Qlobal İşıqlandırma (GI) və Sönülü Kamera/Yan Doldurucu İşıqlar ($\infty : 0$ Sifət Kontrastı)
- **Sübut (`Config/DefaultEngine.ini`, `Config/Android/AndroidEngine.ini`, `DominoCafeEnvironmentV2.cpp`):**
  - Layihədə `r.AllowStaticLighting=False` (lightmap yoxdur), Android/ES3.1-də Lumen GI (`r.DynamicGlobalIlluminationMethod=0`) və `SkyLight` yoxdur.
  - Desktop rejimində oyunçu kamerası tərəfindən personajların üzünü yumşaldan `SeatedFill` (`(-220, 0, 210)`) və yan divar bra işıqları (`PremiumSconceGlow`) mobil rejimdə **`SetVisibility(false)`** edilmişdi (`bDesktop == false`).
  - Nəticədə mobil səhnədə yeganə güclü işıq mərkəzdəki `MobileTableFill` `(0, 0, 310)` idi. Yan oturacaqlardakı rəqiblərin (`Left_Young` `(0, -88)`, `Right_Elder` `(0, +88)`) masaya baxan yanaq normalları $N \cdot L > 0.7$ ilə `2500 lm` işığı tam qəbul edib ağardığı halda, kameraya və çölə baxan yanaq/çənə/boyun normallarında $N \cdot L \le 0$ olduğu üçün birbaşa işıqlandırma **`0.0 lux`** olurdu.
  - **MASTER 10.5 üzərində aparılmış piksel ölçməsi (`03_Seated_WorldOnly_ES31.png`):**
    - `Left_Young`: işıqlı yanaqda `meanLuma = 0.833`, **`56.25%` ağarmış/klip olunmuş piksel (`RGB >= 250`)**; kölgəli yanaqda `meanLuma = 0.130`, **`75.83%` qaralmış piksel (`luma <= 0.04`)** (kontrast nisbəti **`6.43 : 1`**).
    - `Right_Elder`: işıqlı yanaqda `meanLuma = 0.875`, **`64.17%` ağarmış piksel**; kölgəli yanaqda `meanLuma = 0.242`, **`62.08%` qaralmış piksel** (kontrast nisbəti **`3.61 : 1`**).
    - `Across_Mature`: hər iki yanaqda **`47.50% – 48.75%` ağarmış piksel**.

### Kök Səbəb 4 — Mobil DefaultLit Dəri/Geyim Materialları və Subsurface Scattering (SSS) Fərqi
- **Sübut (`Saved/PremiumVisual4/material_audit.json`, `Source/Dominonline/DominoCharacterPresentation.cpp`):**
  - Personaj dəri materialları (`M_P0_Young_Skin`, `M_P0_Mature_Skin`, `M_P0_Elder_Skin`) mobil ES3.1 forward rendererdə `MSM_DefaultLit` kimi işləyir; işığı terminatordan kölgə tərəfə ötürən Subsurface Scattering yoxdur, buna görə də sərt Lambert kosinus kəsilməsi yaranır.
  - Üstəlik, runtime material instansiyalarında verilən xətti (linear) dəri rəngləri (`R = 0.90–0.92`, sRGB qarşılığı `~0.96`) və `Right_Elder` personajının açıq bej köynəyi (`R = 0.56`) yüksək intensivlikli işıq altında dərhal tonemapper çiynini aşaraq ağ ləkə yaradırdı.

### Kök Səbəb 5 — Əvvəlki Avtomatlaşdırılmış Testin Sifət Ağarmasını Qaçırma Səbəbi + Fiziki Ekran Konteksti
- **Test boşluğu (fakt):** `1280×720` kadrda 3 personajın sifəti ümumi piksellərin `< 2%`-ni tutur. MASTER 10.5 testi yalnız tam kadr üzrə `< 10%` klip həddini yoxladığı üçün (`3.33%`), sifətlərin `56–64%`-nin tam ağarmasını aşkar etməmişdi.
- **Fiziki cihaz konteksti (*fərziyyə*):** Fiziki Android telefonların əksəriyyətində yüksək parlaqlıqlı OLED panel və kontrast gücləndirici ekran profilləri istifadə olunur; bu amil ES3.1-də onsuz da mövcud olan `6.43:1` yanaq kontrastını və ağarmış sahələri insan gözü üçün daha da kəskin göstərə bilər *(fiziki telefon paneli birbaşa kalibrləyici cihazla ölçülmədiyi üçün bu hissə fərziyyə kimi qeyd olunur)*.

---

## 2. Tətbiq Edilən Həll və Seçilmiş Son Parametrlər

Yalnız `AutoExposureBias` azaltmaqla kifayətlənilməyib; işıq mənbələrinin fotometrik balansı, çoxtərəfli kölgəsiz mobil doldurucu işıqlandırma, ekspozisiya dinamik diapazonu və mobil dəri/geyim albedo kalibrlənməsi birlikdə tətbiq edilib. **Desktop (`High/Epic`) işıqlandırma və rəng dəyərləri tam qorunub.**

### 2.1. Kamera və Auto Exposure Balansı (`DominoPremiumTablePresentation.h`, `DominoCafeEnvironmentV2.cpp`)
| Parametr | MASTER 10.5 | MASTER 10.6 (Son Dəyər) | Texniki Məqsəd |
|---|---:|---:|---|
| `AutoExposureMethod` | `AEM_Histogram` | `AEM_Histogram` | Mobil HDR uyğunlaşma qorunur (`Manual 1/1` qara ekran riski yoxdur) |
| `MobileExposureBias` (ES3.1 / Android) | `+2.20 EV` | **`-0.30 EV`** | Həddindən artıq parlaqlığı aradan qaldırır, çayxana istiliyini qoruyur |
| `DesktopExposureBias` (SM5 / High-Epic) | `+2.20 EV` | **`+1.85 EV`** | Masaüstü referans parlaqlığını qoruyur |
| `ExposureMinLuminance` | `0.03 cd/m²` | **`0.03 cd/m²`** (`EV100 ≈ -5.06`) | Qaranlıq künc/menyuda qara ekranın qarşısını alır |
| `ExposureMaxLuminance` | `4.0 cd/m²` | **`16.0 cd/m²`** (`EV100 = +4.0`) | Parlaq masa/daş səthlərində ekspozisiya tavanının kilidlənməsini aradan qaldırır |
| `AutoExposureLowPercent` | `80.0%` | **`55.0%`** | Kölgəli sifət və kafe sahələrini ekspozisiya hesablamasına daxil edir |
| `AutoExposureHighPercent` | `98.0%` | **`94.0%`** | Kiçik spekulyar parıltıların kadrı qaraltmasının və ya ağartmasının qarşısını alır |
| `AutoExposureApplyPhysicalCameraExposure` | `false` | **`false`** | Fiziki kamera EV100 zəifləməsini söndürür |

### 2.2. Mobil 3-Nöqtəli + Yan-Bürüyücü (Wrap) İşıqlandırma Arxitekturası (`DominoCafeEnvironmentV2.cpp`)
Bütün mobil işıqlar **kölgəsiz (`CastShadows = false`)**, `Movable`, fiziki `ELightUnits::Lumens` vahidindədir (mobil GPU-da əlavə shadow-map yükü **`0`**-dır):

| İşıq Komponenti | Mövqe `(X, Y, Z)` sm | Güc (`Lumens`) | Rəng Temp. (`K`) | Attenuation Radius | Source / Soft Radius | Rolu |
|---|---|---:|---:|---:|---:|---|
| `MobileTableFill` (Əsas masa işığı) | `(-28, 0, 285)` | **`680 lm`** | `4250 K` | `720 sm` | `28 / 45 sm` | Masa mahudunu, fil sümüyü daşları və ön üzləri bərabər, ağartmadan işıqlandırır; `-28X` sürüşməsi oturmuş oyunçulara təbii ön bucaq verir |
| `MobileSeatedFill` (Kamera doldurucu) | `(-215, 0, 178)` | **`250 lm`** | `4200 K` | `680 sm` | `32 / 55 sm` | Oyunçu kamerası tərəfdən rəqiblərin kameraya baxan üz yarısını yumşaq doldurur |
| `MobileLeftWrapFill` (Sol yan doldurucu) | `(-85, -260, 152)` | **`210 lm`** | `3750 K` | `580 sm` | `30 / 50 sm` | Sol personajın (`SK_V2_Seated_Young`) çöl/kölgə yanağını, boynunu və qulağını isti çayxana əksi ilə oxunaqlı saxlayır |
| `MobileRightWrapFill` (Sağ yan doldurucu) | `(-85, +260, 152)` | **`210 lm`** | `3750 K` | `580 sm` | `30 / 50 sm` | Sağ personajın (`SK_V2_Seated_Elder`) çöl/kölgə yanağını və çənə xəttini qara kölgədən çıxarır |
| `MobileRearFill` (Arxa dərinlik doldurucu) | `(+235, 0, 240)` | **`240 lm`** | `3550 K` | `560 sm` | `30 / 48 sm` | Qarşı personajın (`Across_Mature`) çiyin/saç konturunu və arxa kafe dərinliyini balanslaşdırır |
| `BgLeftLight` / `BgRightLight` | `(-285, ∓300, 215)` | **`175 lm`** | `3300 K` | `440 sm` | — | Arxa masaların isti atmosferini fiziki lümen miqyasına qaldırır (əvvəl `27.1 lm` idi) |
| `NicheLight` | `(388, 0, 232)` | **`140 lm`** | `3200 K` | `340 sm` | — | Arxa taxça və samovar zonasını isti saxlayır (əvvəl `22.1 lm` idi) |
| `PremiumSconceGlow` (`×4` divar brası) | Divar браları | **`105 lm`** | `2950 K` | `265 sm` | `10 sm` | Mobil rejimdə də aktivləşdirilib, divarlarda isti çayxana halosu yaradır |

### 2.3. Mobil Personaj Material Albedo Kalibrlənməsi (`DominoCharacterPresentation.cpp`)
Yalnız mobil platforma / `ES3_1` səviyyəsində (`PLATFORM_ANDROID || FeatureLevel <= ERHIFeatureLevel::ES3_1`) `DefaultLit` materialların həddindən artıq parlaq xətti rəng çarpanları təbii insan dərisi və parça diapazonuna endirilib (Desktop dəyərlərinə toxunulmayıb):
- **Dəri (`Skin`):** `Across_Mature = (0.76, 0.70, 0.64)`, `Right_Elder = (0.78, 0.73, 0.66)`, `Left_Young = (0.78, 0.73, 0.68)` (əvvəlki `0.85–0.92` ağarmış hədd əvəzinə təbii isti dəri tonu).
- **Saç (`Hair`, `Right_Elder`):** `(0.74, 0.71, 0.65)` (gümüşü saç detallarını klip olmadan qoruyur).
- **Üst geyim (`Upper`):** `Right_Elder = (0.34, 0.27, 0.20)`, `Across_Mature = (0.38, 0.35, 0.28)`, `Left_Young = (0.28, 0.08, 0.065)` (köynəklərdə parlaq ləkə yaranmır).

### 2.4. Dəyişdirilmiş və Əlavə Edilmiş Fayllar
- `Source/Dominonline/DominoPremiumTablePresentation.h` — mobil/desktop ekspozisiya və fiziki lümen sabitləri.
- `Source/Dominonline/DominoCafeEnvironmentV2.cpp` — `ApplyCafeExposure`, 4 yeni mobil kölgəsiz doldurucu işıq (`MobileSeatedFill`, `MobileLeftWrapFill`, `MobileRightWrapFill`, `MobileRearFill`), yenilənmiş `MobileTableFill` və aktivləşdirilmiş mobil praktiki işıqlar.
- `Source/Dominonline/DominoCharacterPresentation.cpp` — mobil/ES3.1 üçün balanslaşdırılmış dəri, saç və köynək albedo dəyərləri.
- `Source/Dominonline/DominoMaster105ExposureHotfixVisualTest.cpp` — yeni `Dominonline.Master10_6.MobileLightingBalance.MobileES31WorldAndFaces` avtomatlaşdırılmış ES3.1 testi, 6 dünya-yalnız (Slate/UMG-siz) ekran görüntüsü, sümüklərə (`CC_Base_L_Eye`, `CC_Base_R_Eye`) bağlanmış `FOV=50°` yaxın plan portret kameraları və hər sifət üçün ciddi işıqlı/kölgəli yanaq yoxlamaları.
- `Source/Dominonline/DominoMaster102Test.cpp`, `DominoMaster104Test.cpp`, `DominoPremiumGameplayTest.cpp` — yenilənmiş mobil/desktop ekspozisiya və işıq müqaviləsi testləri.
- `tools/validate_master106_mobile_lighting.ps1` — Win64 ES3.1 mobil işıq balansı + virtual joystick doğrulama skripti.
- `tools/verify_master106_apk.py` — 23 yoxlamalı Android APK bütövlük, imza, 16 KiB alignment, ELF GNU Build ID, OBB/stage və MASTER 10.6 işıq siyasəti yoxlayıcısı.
- `tools/prepare_master9_android.ps1` və `tools/install_and_verify_android.ps1` — `D:\Game\Android\Sdk` daşınmış SDK dəstəyi və yeni APK yolu + SHA-256 inteqrasiyası.

---

## 3. Win64 ES3.1 Mobil Önizləmə, Yaxın Plan Sifət və Reqressiya Testlərinin Nəticələri

### 3.1. Ümumi Səhnə Parlaqlığı Müqayisəsi (Slate/UMG olmadan yalnız 3D dünya, `1280×720`, `D3D11_ES31`)

| Kamera Mərhələsi | Metrika | MASTER 10.2 Desktop (Referans) | MASTER 10.5 ES3.1 (Əvvəlki) | MASTER 10.6 ES3.1 (Yeni) | Qiymətləndirmə |
|---|---|---:|---:|---:|---|
| **Menu** (`01_Menu_WorldOnly_ES31`) | Orta luma (`meanDisplayLuma`) | `0.382` | `0.592` | **`0.323`** | Həddindən artıq parlaqlıq aradan qalxdı, isti çayxana atmosferi bərpa olundu |
| **Menu** | Klip olunmuş piksel (`RGB >= 250`) | — | `3.83%` | **`0.98%`** | `3.9×` azalma (yalnız kiçik lampa/samovar refleksi) |
| **Menu** | Görünən qeyri-qara piksel (`> 0.04`) | — | `95.68%` | **`99.06%`** | Kölgələr daha oxunaqlıdır |
| **Overhead** (`02_Overhead_WorldOnly_ES31`) | Orta luma (`meanDisplayLuma`) | `0.412` | `0.738` | **`0.368`** | Desktop referansı (`0.412`) ilə tam uyğun |
| **Overhead** | Mərkəz luma (`centerMeanDisplayLuma`) | — | `0.836` | **`0.440`** | Mahud və ağ daşlarda yuyulmuş ağarma tam aradan qalxdı |
| **Overhead** | Klip olunmuş piksel (`RGB >= 250`) | — | `2.53%` | **`0.064%`** | **`39.5×` azalma** — daş xalları (pips) kəskin oxunur |
| **Seated** (`03_Seated_WorldOnly_ES31`) | Orta luma (`meanDisplayLuma`) | `0.391` | `0.537` | **`0.301`** | Təbii, sakit və balanslı oyunçu baxışı |
| **Seated** | Klip olunmuş piksel (`RGB >= 250`) | — | `3.33%` | **`0.88%`** | `3.8×` azalma |
| **Seated** | Görünən qeyri-qara piksel (`> 0.04`) | — | `93.75%` | **`97.10%`** | Ümumi parlaqlıq azalsa da, qara kölgələr azalıb (`+3.35%` daha çox oxunaqlı piksel) |

### 3.2. Personaj Sifətlərinin Kəmiyyət və Vizual Qiymətləndirməsi (Əvvəl vs Sonra)

| Kamera / Personaj | İşıqlı Yanaq Luma | İşıqlı Yanaq Ağarma (`Clip %`) | Kölgəli Yanaq Luma | Kölgəli Yanaq Qaralma (`Near-Black %`) | Yanaq Kontrast Nisbəti |
|---|---:|---:|---:|---:|---:|
| **MASTER 10.5 — Seated `Left_Young`** | `0.833` | **`56.25%`** (Ağarmış) | `0.130` | **`75.83%`** (Qaralmış) | `6.43 : 1` |
| **MASTER 10.6 — Seated `Left_Young`** | **`0.648`** | **`0.00%`** | **`0.510`** | **`0.00%`** | **`1.27 : 1`** |
| **MASTER 10.5 — Seated `Across_Mature`** | `0.803` | **`47.50%`** (Ağarmış) | `0.817` | `2.50%` | `1.02 : 1` |
| **MASTER 10.6 — Seated `Across_Mature`** | **`0.586`** | **`0.00%`** | **`0.572`** | **`0.00%`** | **`1.03 : 1`** |
| **MASTER 10.5 — Seated `Right_Elder`** | `0.875` | **`64.17%`** (Ağarmış) | `0.242` | **`62.08%`** (Qaralmış) | `3.61 : 1` |
| **MASTER 10.6 — Seated `Right_Elder`** | **`0.656`** | **`0.00%`** | **`0.507`** | **`0.00%`** | **`1.29 : 1`** |
| **MASTER 10.6 — Yaxın Plan `04_Face_Left` (`Left_Young`)** | **`0.619`** | **`0.00%`** | **`0.466`** | **`0.00%`** | **`1.33 : 1`** |
| **MASTER 10.6 — Yaxın Plan `05_Face_Across` (`Across_Mature`)** | **`0.470`** | **`0.00%`** | **`0.468`** | **`0.00%`** | **`1.01 : 1`** |
| **MASTER 10.6 — Yaxın Plan `06_Face_Right` (`Right_Elder`)** | **`0.529`** | **`0.00%`** | **`0.355`** | **`0.00%`** | **`1.49 : 1`** |

**Vizual Yoxlama Qeydi:** Hər 6 dünya-yalnız ES3.1 ekran görüntüsü birbaşa nəzərdən keçirilib:
1. `Saved/Master10_6_MobileLightingBalance/Win64ES31/Screens/01_Menu_WorldOnly_ES31.png` — Kafe taxta panelləri, xalçalar, bra işıqları, samovar və masa isti, təbii çayxana tonundadır.
2. `Saved/Master10_6_MobileLightingBalance/Win64ES31/Screens/02_Overhead_WorldOnly_ES31.png` — Yaşıl mahud, taxta çərçivə və fil sümüyü domino daşları tam balanslıdır; ağ daşların üzərindəki qara xallar və mərkəz xətti heç bir parıltı itkisi olmadan oxunur.
3. `Saved/Master10_6_MobileLightingBalance/Win64ES31/Screens/03_Seated_WorldOnly_ES31.png` — Oyunçu oturacağından baxdıqda hər üç rəqibin üzü, geyimi və önündəki daşlar bərabər və təbii işıqlanır.
4. `Saved/Master10_6_MobileLightingBalance/Win64ES31/Screens/04_Face_Left_WorldOnly_ES31.png` — Sol gənc rəqibin masaya baxan yanağında dəri teksturası tam qorunur (`0%` ağarma), əks yanaq və boyun isə isti yan işıqla yumşaq və aydın görünür (`0%` qaralma).
5. `Saved/Master10_6_MobileLightingBalance/Win64ES31/Screens/05_Face_Across_WorldOnly_ES31.png` — Qarşıdakı rəqibin üz cizgiləri, bığı və qaş kölgələri simmetrik və təbii kontrastdadır.
6. `Saved/Master10_6_MobileLightingBalance/Win64ES31/Screens/06_Face_Right_WorldOnly_ES31.png` — Sağ yaşlı rəqibin ağ/gümüşü saçı, qırışları, masaya baxan yanağı və kölgə tərəfindəki yanaq-çənə keçidi tam oxunaqlıdır (`1.49:1` yumşaq portret nisbəti).

### 3.3. Keçirilmiş Avtomatlaşdırılmış Test Paketləri
- **ES3.1 Mobil İşıq Balansı + Virtual Joystick (`tools/validate_master106_mobile_lighting.ps1`):** `2/2 PASS`, `0 FAIL` (`Saved/Master10_6_MobileLightingBalance/Win64ES31/summary.json`, `runtime-settings.json`). Bütün mərhələlərdə `bShowVirtualJoystick=False`, `DefaultTouchInterface=None`, `CurrentTouchInterface == nullptr` təsdiqlənib.
- **MASTER 10.5 Reqressiya Paketi (`tools/validate_master105.ps1`):** `20/20 PASS`, `0 FAIL` (`Saved/Master10_6_MobileLightingBalance/Win64Regression/summary.json`) — Stitch UI, qonaq (guest) rejimi qoruyucuları, şəbəkə transport retry/cancel, otaq məxfiliyi və ekspozisiya bərpası tam işləkdir.
- **Scalability, Lokalizasiya və Personaj Həyat Dövrü Testləri:** `3/3 PASS`, `0 FAIL` (`Saved/Master10_6_MobileLightingBalance/Win64ScalabilityAndCharacterTests/Automation/index.json`) — Desktop (`+1.85 EV`) və Mobile (`-0.30 EV`) rejim keçidləri və personaj materialları təsdiqlənib.

---

## 4. Yeni Android Development ARM64 APK və Doğrulama Məlumatları

- **APK Yolu:** `D:\Games\Unreal Projects\Dominonline\Saved\Master10_6_MobileLightingBalance\AndroidDevelopment_20261029T133000Z\Dominonline-arm64.apk`
- **SHA-256 Yan Faylı:** `D:\Games\Unreal Projects\Dominonline\Saved\Master10_6_MobileLightingBalance\AndroidDevelopment_20261029T133000Z\Dominonline-arm64.apk.sha256`
- **SHA-256 Hash:** `7772917294C9DE95B18CE42D9E18463F26B174C87F64D9492888BEA1D0F416F9`
- **Ölçü:** `210,569,210` bayt (`200.81 MiB`)
- **Paket Məlumatları:** `com.YourCompany.Dominonline`, `versionCode=1`, `versionName=1.0`, `arm64-v8a`, `minSdk=26`, `targetSdk=36`, `Development` (`debuggable=true`)
- **Native GNU Build ID (`libUnreal.so`):** `1A455DF4825E3E8D0DB103B067FD7EBB98D06193` *(təzə qurulmuş `Binaries/Android/Dominonline-arm64.so` ilə 1:1 üst-üstə düşür)*
- **Embedded OBB SHA-256:** `57FC91A6728F6D9BDB79FAE702681C755C635238A386EEBE7A715F222444F6BD` *(təzə `Saved/StagedBuilds/Android_ASTC.obb` və bütün 5 `.pak/.ucas/.utoc` konteyneri ilə 1:1 üst-üstə düşür)*
- **Mənbə Bütövlüyü:** Paketləmə zamanı bütün `301` `Config/` və `Source/` faylının SHA-256 hash-i dəyişməz qalıb (`Saved/Master10_6_MobileLightingBalance/AndroidBuild_20261029T133000Z/source-manifest-verification.json`).
- **APK Audit Yoxlaması (`tools/verify_master106_apk.py`):** **`23/23 PASS`** (`Saved/Master10_6_MobileLightingBalance/AndroidBuild_20261029T133000Z/apk-verification.json`) — APK v2/v3 imzası (`apksigner`), ZIP CRC, `16 KiB` `zipalign` və ELF `PT_LOAD` səhifə hizalanması, kompilasiya olunmuş `MobileSeatedFill`/`MobileWrapFill` simvolları, CA sertifikat paketi, TLS/staging konfiqurasiyası, söndürülmüş virtual joystick və mobil HDR/EyeAdaptation qaydaları təsdiqlənib.
- **Quraşdırma Skripti (`tools/install_and_verify_android.ps1`):** Yeni APK yoluna və `7772917294C9DE95B18CE42D9E18463F26B174C87F64D9492888BEA1D0F416F9` SHA-256 hash-inə yenilənib; `-PreflightOnly` yoxlaması **`PASS`** nəticəsi ilə keçib (`Saved/Master10_6_MobileLightingBalance/Android-20261029T133956Z-3245bfa0a007472d88b6582dead7eb91/android-verification.json`).

---

## 5. Yekun Status Cədvəli

| Yoxlama Bəndi | Status | Sübut / Qeyd |
|---|---|---|
| Kök səbəb araşdırması (işıq vahidləri, ekspozisiya, GI/kölgə, dəri materialları) | **KEÇİB** | `113×` lümen/unitless fərqi, `MaxLuminance=4.0` tavan kilidi + `+2.2 EV`, sönülü doldurucu işıqlar və `DefaultLit` albedo riyazi və piksel sübutları ilə təsdiqləndi |
| Mobil ekspozisiya və çoxnöqtəli kölgəsiz doldurucu işıq balansı | **KEÇİB** | `AEM_Histogram`, `-0.30 EV`, `0.03–16.0 cd/m²`, `55–94%` + `MobileTableFill (680 lm)`, `MobileSeatedFill (250 lm)`, `MobileLeft/RightWrapFill (210 lm)`, `MobileRearFill (240 lm)` |
| Sifətlərin parlaq tərəfində ağarmanın və kölgə tərəfində qaralmanın aradan qaldırılması (Win64 ES3.1) | **KEÇİB** | Hər 3 personajda oturmuş və yaxın plan (`FOV=50°`) kameralarda **`0.00%` ağarma** və **`0.00%` qaralma**, yanaq kontrastı `1.01:1 – 1.49:1` |
| Menyu, yuxarıdan masa və oturmuş oyunçu kameralarında vizual/kəmiyyət balansı (Win64 ES3.1) | **KEÇİB** | `Saved/Master10_6_MobileLightingBalance/Win64ES31/Screens/01..06_*.png` (Slate/UMG daxil edilmədən) |
| Virtual joystick-in deaktiv qalması | **KEÇİB** | `bShowVirtualJoystick=False`, `DefaultTouchInterface=None`, `CurrentTouchInterface == nullptr` |
| Stitch UI, qonaq rejimi, şəbəkə və Desktop rejim qorunması | **KEÇİB** | `23/23` reqressiya və scalability testi `PASS` (`0` xəta); mövcud iş ağacı dəyişiklikləri tam qorunub |
| Yeni Android Development ARM64 APK qurulması, imzalanması və 23 bəndlik paket auditi | **KEÇİB** | `Dominonline-arm64.apk` (`210,569,210` bayt), SHA-256 `7772917294C9DE95B18CE42D9E18463F26B174C87F64D9492888BEA1D0F416F9` |
| `tools/install_and_verify_android.ps1` yenilənməsi və `-PreflightOnly` doğrulaması | **KEÇİB** | Hash, paket metadata, APK imzası və staging izolyasiyası `PASS` |
| Fiziki Android telefonda quraşdırma və real ekran üzərində vizual yoxlama | **HƏLƏ YOXLANMAYIB** | Bu mühitdə ADB-yə qoşulmuş fiziki telefon yoxdur (`adb devices` boşdur). Telefon qoşulduqda `powershell -ExecutionPolicy Bypass -File tools/install_and_verify_android.ps1` ilə birbaşa quraşdırılıb yoxlanmalıdır |
