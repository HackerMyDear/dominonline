[UI_PASS2_PLAN.md](file:///D:/Games/Unreal%20Projects/Dominonline/Docs/UI-Redesign-2026-11-24/UI_PASS2_PLAN.md) planı [UI_REDESIGN_PLAN.md](file:///D:/Games/Unreal%20Projects/Dominonline/Docs/UI-Redesign-2026-11-23/UI_REDESIGN_PLAN.md), [DominoPresentationStyle.h](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPresentationStyle.h), telefon menyu görüntüsü ([01_main_menu.jpg](file:///D:/Games/Unreal%20Projects/Dominonline/Docs/UI-Redesign-2026-11-23/phone/01_main_menu.jpg)) və portret mağaza render-i ([Shop-720.png](file:///D:/Games/Unreal%20Projects/Dominonline/Saved/StitchUI/Screens/Shop-720.png)) əsasında yoxlanıldı.

Ümumi fikir: **"Şüşə çayxana"** istiqaməti və vahid `DominoUi::` kitinə keçid düzgündür, lakin hazırkı alfa/hex dəyərləri Android-də `blur=0` şəraitində parlaq 3D çayxana fonunda kontrastı pozur və bir neçə semantik/layout ziddiyyəti yaradır.

---

### P0 — Kritik (kontrast, texniki ziddiyyət, daşma)

1. **`GlassFill` (0.64) və `GlassRaised` (0.72) Android-də `blur=0` ikən kontrastı pozur və "çirkli plastik" effekti verir**
   - [01_main_menu.jpg](file:///D:/Games/Unreal%20Projects/Dominonline/Docs/UI-Redesign-2026-11-23/phone/01_main_menu.jpg) göstərir ki, kartların arxasındakı işıqlı pəncərələr `#E8A852`–`#F0B860` parlaqlığındadır (planın test etdiyi `#C08850`-dən xeyli açıq). `#13201B @ 0.64` + `GlassSheen @ 0.055` bu fonda `#685B3A` (bulanıq zeytun-qəhvəyi) verir: `TextMain` ~6.1:1 (hədəf ≥7:1 pozulur), `TextDim` (`#C6B8A5`) ~3.5:1 (WCAG 4.5:1 pozulur). Blur olmadan 0.64 şəffaflıq 3D kənarlarını Azərbaycan diakritiklərinin (`ə, ğ, ş, ç, ö, ü`) içindən keçirir.
   - **Dəyişiklik:** Mobil (`dom.UiGlassBlur = 0`) default alfasını yüksəlt:
     - `GlassFill`: `#0F1A16` @ **`0.80`** (PC `blur=1` olanda `0.70`)
     - `GlassFillStrong`: `#0B1411` @ **`0.90`** (PC `blur=1` olanda `0.82`)
     - `GlassRaised`: `#182822` @ **`0.84`** (PC `blur=1` olanda `0.74`)
     - `GlassPressed`: `#08100D` @ **`0.92`**
   - `Dominonline.UI.Glass.Contrast` testində ən pis fonu `#C08850` əvəzinə **`#E8A852`** götür və `GlassSheen` qatını da kompozit hesaba daxil et.

2. **Qızılı qradiyent (Bölmə 2.1/3.1) ilə ES3.1 qradiyent qadağası (Bölmə 2.2) ziddiyyətlidir + `OnGold` tokeni yoxdur**
   - Plan əsas düymə üçün `#F4C25A → #C9952A` "lent qradiyent" yazır, amma Bölmə 2.2-də ES3.1-də `MakeGradient` işləmədiyi üçün qradiyent olmayacağı deyilir. Eyni zamanda `OnGold` Palitra v2-də verilməyib ([DominoPresentationStyle.h](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPresentationStyle.h#L44)-də köhnə `#3C2F00` qalıb).
   - **Dəyişiklik:** Qızılı hero/primary düyməni ES3.1-ə uyğun laylı `FSlateRoundedBoxBrush` ilə təyin et: baza `#EBB746`, yuxarı 38% isti parıltı `#FFF0C2 @ 0.20`, kənar `1.5px` `#FFE5A3 @ 0.70`, basılı hal `#C48E22`. Palitra v2-yə **`OnGold = #241700`** əlavə et (~9.5:1 kontrast).

3. **`Mint` (`#52C7B4`) semantik toqquşma yaradır ("Hazır/Seçim" = "Rəqib komanda")**
   - [UI_REDESIGN_PLAN.md](file:///D:/Games/Unreal%20Projects/Dominonline/Docs/UI-Redesign-2026-11-23/UI_REDESIGN_PLAN.md#L52)-də `TeamBColor` rəqib komandanın rəngidir. Onu eyni zamanda "hazır" və "seçilmiş" üçün işlətmək onlayn otaqda Komanda A oyunçusunu rəqib rəngində göstərəcək.
   - **Dəyişiklik:** `Mint` (`#52C7B4`) yalnız `TeamBColor` və fokus/seçim kənarı üçün qalsın; "Hazır / Uğur" statusu üçün ayrıca **`Success`** tokeni əlavə et: doldurma `#143B2A @ 0.90`, mətn/kənar `#5EDB9C`.

4. **Mağazada 4 sekme 720px portretdə bir sıraya sığmayacaq**
   - [Shop-720.png](file:///D:/Games/Unreal%20Projects/Dominonline/Saved/StitchUI/Screens/Shop-720.png) göstərir ki, "Əşyalarım" və "Göndərilən" kimi sözlər uzundur. 4 sekmeni (`MakeSegmentedTabs`) bir sıraya yığmaq 720px portretdə (`TypeSize::Body` 24px / `Caption` 20px ilə) kəsilmə və ya sətir qırılması yaradacaq.
   - **Dəyişiklik:** 1-ci keçiddəki kimi üst tabları **3 sekme** et (`Mağaza`, `Əşyalarım`, `Hədiyyələr`); `Gələn / Göndərilən` yalnız `Hədiyyələr` içində alt-chip olsun. Portret 2-sütunlu mağaza kartında "Hədiyyə" yazısını çıxarıb kompakt ikon-düymə qoy ki, "Al" düyməsi daralmasın.

---

### P1 — Yüksək (vizual istiqamət, ekranlar arası ardıcıllıq)

5. **Aşağıdan-yuxarı scrim 3D çayxananın işıq xəritəsinə tərsdir**
   - [01_main_menu.jpg](file:///D:/Games/Unreal%20Projects/Dominonline/Docs/UI-Redesign-2026-11-23/phone/01_main_menu.jpg)-də ən parlaq sahə **yuxarıdadır** (işıqlı pəncərələr başlıq və OYNA kartının arxasındadır), aşağı mərkəz isə onsuz da tünd yaşıl domino masasıdır. Aşağıdan-yuxarı scrim tünd masanı gizlədib parlaq pəncərələri açıq saxlayır.
   - **Dəyişiklik:** Aşağıdan-yuxarı scrim-i çıxar. Əvəzinə yuxarıdan-aşağı başlıq scrim-i (yuxarı 30%: `#0B0E0C @ 0.62 → 0.0`) və yalnız menyu bloklarının arxasında lokal yumşaq vinyet (`#0B0E0C @ 0.36 → 0.0`) işlət.

6. **Təmiz ağ (`#FFFFFF`) kənar/parıltı və `#0A100E` tonu isti çayxana ilə soyuq kontrast yaradır**
   - İsti qoz-kəhrəba 3D səhnə üzərində soyuq yaşıl-qara və `#FFFFFF @ 0.16–0.30` xətlər "çayxana" yox, soyuq korporativ/fintech paneli kimi görünür.
   - **Dəyişiklik:** Şüşə əkslərini isti krem tonuna çək:
     - `Ink` / `BgDeep`: **`#0D110F`**
     - `GlassRim`: **`#FFF3DC @ 0.14`**
     - `GlassRimStrong`: **`#FFE8BA @ 0.32`**
     - `GlassHighlight`: **`#FFF5E0 @ 0.24`**
     - 3 qatlı kölgə: təmiz qara əvəzinə isti-tünd **`#080604`** (`@ 0.24 / 0.14 / 0.06`).

7. **Yuxarı 46%-lik düz `GlassSheen` kəskin horizontal xətt yaradır**
   - Qradiyentsiz 46% hündürlüklü ağ zolaq (`0.055`) tək sətirli düymələrin və kartların düz ortasından kəskin xətt çəkir (köhnə "glossy" effekt) və mətnin arxasında kontrast sıçrayışı yaradır.
   - **Dəyişiklik:** `GlassSheen`-i 3 pilləli yumşaq lentə böl (yuxarı 14% `#FFF5E0 @ 0.045`, 26% `@ 0.022`, 38% `@ 0.008`), yaxud tək qat qalırsa hündürlüyü 35%-ə, alfanı `0.035`-ə endir.

8. **Köhnə tokenlərin (`Surface`, `Charcoal`) şüşə alfasına yönləndirilməsi və `Input v2` boşluğu**
   - [DominoPresentationStyle.h](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPresentationStyle.h#L65-L67)-dəki `Surface`-i aşağı alfalə `GlassFill`-ə yönləndirmək sheen/kölgəsi olmayan köhnə qutuları düz, oxunmaz şəffaf lövhələrə çevirəcək. Həmçinin [Input()](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPresentationStyle.h#L270-L281) hələ qəhvəyi `Walnut`/`SurfaceLow` işlədir və Palitra v2-də `Input v2` tokenləri yoxdur.
   - **Dəyişiklik:** Köhnə `Surface` tokenini **`#13201B @ 0.92`** olaraq saxla (təhlükəsiz fallback); real şüşə yalnız `MakeGlass` / `UDominoGlassBorder` ilə verilsin. Palitra v2-yə `Input v2` əlavə et: fon **`#0B1411 @ 0.88`**, normal kənar `#FFF3DC @ 0.18`, fokus kənarı `#52C7B4 @ 0.85` (1.5px), placeholder `#9C9082`.

9. **Ana menyuda 6 ayrıca plitə kartı 3D masanı yenidən bağlayır + modal dimmer zəifdir**
   - 1-ci keçid ([UI_REDESIGN_PLAN.md](file:///D:/Games/Unreal%20Projects/Dominonline/Docs/UI-Redesign-2026-11-23/UI_REDESIGN_PLAN.md#L107)) 6 kartı alt naviqasiyaya yığaraq 3D masanı açmışdı; 2-ci keçid yenidən 6 plitə kartı gətirir (cəmi 10+ şüşə qutu). Həmçinin `dimmer 0.45` parlaq 3D fonda modallar (Hesab, Matç sonu, Mağaza) üçün çox açıqdır.
   - **Dəyişiklik:** 6 ayrıca plitə kartını çıxarıb alt **şüşə dock-zolaq** (5 ikon + qısa ad) saxla. Modal dimmer-i `0.45`-dən **`#080C0A @ 0.62`**-yə qaldır.

---

### P2 — Təkmilləşdirmə (tipoqrafiya, hərəkət, batareya)

10. **`TextOff` kontrastı və landşaft `Caption 13px` mobil oxunaqlılığı**
    - `TextOff` (`#867A6C`) şüşə üzərində ~2.1–2.8:1 verir ([01_main_menu.jpg](file:///D:/Games/Unreal%20Projects/Dominonline/Docs/UI-Redesign-2026-11-23/phone/01_main_menu.jpg)-dəki "Tez 2x2 onlayn matç" kimi oxunmaz olur). 1280×720 landşaftda `13px` kiçik ekranda `ə/ğ/ş` işarələrini sıxır.
    - **Dəyişiklik:** `TextOff` → **`#9C9082`**, `TextDim` → **`#CFC3B2`**. Landşaftda `Caption` minimum **`14px`** olsun; chip mətnlərində `14 Bold` istifadə et.

11. **`UDominoAmbientGlow` və sonsuz `Breathe` 3D səhnə ilə uyuşmur və batareya yeyir**
    - Canlı 3D çayxana işıqlanmasının üzərində 20–30 san dövrlə üzən 2 konsentrik dairə (`AmbientGlow`) yad "veb-sayt" effekti yaradır; sonsuz `Breathe` ilə birlikdə mobil GPU/tick-i fasiləsiz oyaq saxlayır.
    - **Dəyişiklik:** `UDominoAmbientGlow` və `Breathe` animasiyalarını çıxar. Hero OYNA kartında yalnız **`UDominoGlassShine`** parıltı keçidini (hər 7–8 saniyədə bir, 550 ms) saxla — həm zərifdir, həm də aralıqda 0 CPU yükü yaradır.

12. **Hərəkət detalları: `Stagger` gecikməsi, `easeOutBack` və kəsilən (interrupt) keçidlər**
    - `Step = 0.035s` 10+ elementdə ~600 ms gecikmə yaradır; düymədə `easeOutBack` tüstülü şüşə üçün çox elastik/oyuncaq görünür; modal dimmer-in fade-i və sürətli klikdə `ExitPanel`-in ləğvi qeyd olunmayıb.
    - **Dəyişiklik:** `Stagger` addımını **`0.025s`** et və maksimum **6 elementlə** məhdudlaşdır (qalanlar 6-cı ilə birlikdə görünsün). `AttachPress` buraxılışını **`easeOutCubic` (110 ms)** et. `SegmentedTabs` aktiv indikatoru üçün `160 ms easeOutCubic` sürüşmə, modal dimmer üçün `180 ms` opacity fade və eyni widget-də `EnterPanel`/`ExitPanel` üst-üstə düşəndə əvvəlki tween-in ləğvini əlavə et.
