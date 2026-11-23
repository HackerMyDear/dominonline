## 1. Ümumi diaqnoz

1. **Solğun və bulanıq rəng sistemi (bütün ekranlar):** [DominoPresentationStyle.h](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoPresentationStyle.h#L61-L140) faylında 4 fərqli yarımşəffaf yaşıl/boz səth (`GlassSheet`, `FrostedPanel`, `HudSheet`, `RaisedGlassButton`) bir-birinin üstünə düşür. `#304C42` düymələri `#152C27` fonun üstündə yastı və solğun görünür; qoz ağacı istiliyi (`#291D15`) demək olar itirilib.
2. **İyerarxiya çatışmazlığı (Ana menyu, Ayarlar, Mağaza):** `Settings-720.png`-də bütün parametrlər eyni ölçülü, eyni rəngli düzbucaqlı düymələrdir (toggle, stepper və naviqasiya seçilmir). `MainMenu-720.png`-də 4 əsas rejim bir sıraya sıxışdırılıb, qalan 6 kart isə eyni çəkidədir.
3. **Dağınıq üst hissə və qat üst-üstə düşməsi (Onlayn otaq, Masa HUD):** `OnlineLobby-720.png`-də lobbi paneli arxadakı HUD xal/menyu zolağının üstünə minir. Portret Masa HUD-da yuxarı 222 vahid 3 ayrı qutu sırasına bölünüb (`CafeScore` + `CafeView`, `CafeTurn`, `SeatPanel1–3`).
4. **Dərinlik, kölgə və faktura yoxdur:** Bütün kartlar və düymələr yalnız 1–1.5 px nazik çərçivəli düz `FSlateRoundedBoxBrush`-dır; işıq vurğusu (top specular), kölgə və səth kontrastı olmadığı üçün "prototip" təsiri yaradır.
5. **Şaquli boşluq balanssızlığı:** `MainMenu-720.png`, `PlayModes-720.png` və `Friends-720.png` ekranlarının alt 30–40%-i tam boş qara boşluqdur; əvəzində `Shop-720.png`-də üst filtrlər ekranın 70%-ni tutur və əsas məhsul kartı aşağıdan kəsilir.
6. **Sürüşdürmə (scroll) indikatoru gizlidir:** `Settings-720.png` və `OnlineLobby-720.png`-də `ScrollBarVisibility = Collapsed` olduğundan ekranın davamı olduğu hiss olunmur, aşağıdakı elementlər kəsilmiş kimi görünür.

---

## 2. Vizual üslub təklifi

**Əhval:** İsti Bakı çayxanası — tünd qoz ağacı, zümrüd mahud, parıltılı mis/qızıl və isti fil sümüyü. Soyuq boz-yaşıl tonlar (`#304C42`, `#C5D7C0`) çıxarılmalıdır.

**Rəng palitrası (HEX):**
- Fon / dərin kölgə: `#120C08` (Əsas qaranlıq), `#1D130D` (Qoz panel)
- Kart səthi (2 səviyyə): `#261A12` (Standart kart), `#113022` (Zümrüd vurğu / aktiv masa)
- Əsas CTA (Qızıl qradient): `#F6CE55` → `#C99524` (Mətn: `#261A00`)
- İkinci dərəcəli vurğu (Çay kəhrəbası / Yaşıl): `#1B5E3F` (Aktiv/hazır), `#D4AF37` (Çərçivə 35%–60% opacity)
- Mətn: `#FAF0E4` (Əsas), `#BFA992` (İkinci dərəcəli), `#7E6C5B` (Passiv)
- Xəbərdarlıq / Məğlubiyyət: `#9E2A2B` (Fon), `#FFB4AB` (Mətn)

**Tipoqrafiya (720 enli portret şkalası):**
- Ekran başlığı: `28–30 pt` Bold (qısa, tək sətir)
- Bölmə başlığı / Kart başlığı: `20–22 pt` Bold
- Düymə mətni: `18–20 pt` Bold
- Əsas mətn / izah: `16–17 pt` Regular
- Kiçik etiket / badge: `13–14 pt` SemiBold (12 pt-dən aşağı enməmək)
- Böyük rəqəm (xal / mükafat): `52–64 pt` Bold

**Boşluq və ölçülər:**
- Şkala: `8 / 12 / 16 / 24 px` (kənar padding `20 px`, kartlararası `12 px`, bölmələrarası `20 px`).
- Künc radiusu: Böyük panel `20 px`, kart `14 px`, düymə `12 px`, badge/pill `999 px` (tam yumru).
- Kölgə/parıltı: UMG-də real drop-shadow olmadığı üçün kartın altında 2–3 px sürüşdürülmüş `#000000` (40% opacity) fon qatı + kartın üst kənarında 1 px `#FFE79E` (18% opacity) parıltı zolağı istifadə edin.
- İkonlar: Xətti ikonların qalınlığı eyni olsun, ikonlar dairəvi/kvadrat tünd zümrüd və ya qızıl konteyner (`44x44`) içində otursun.
- Animasiya/keçidlər: Düymə basıldıqda `scale 0.96` (`80ms`), panel açılışında `opacity 0→1` + `Y +14→0` (`180ms` EaseOut), xal/növbə dəyişikliyində qısa qızıl flash.

---

## 3. Ekran-ekran dəyişikliklər

### Ana menyu (`MainMenu-720.png`)
- **Düzülüş (yuxarıdan aşağı):**
  1. **Üst zolaq:** Sol tərəfdə kiçik loqo + `DOMİNONLİNE`, sağda kompakt profil pill-i (avatar + ad + Səviyyə) + Coin pill-i (`2000`) + Ayarlar ikonu. Böyük profil qutusunu yığcamlaşdırın.
  2. **Əsas CTA bloku (tam eni):** Böyük qızıl **OYNA** kartı (`672x116`), içində iri domino ikonu + qısa alt yazı.
  3. **Sürətli rejimlər (2x1 və ya 3-lü simmetrik sıra):** `Sürətli oyun` (2x2 onlayn) və `Dostla botlara qarşı` yan-yana (`50% / 50%`, hündürlük `104 px`). `Təlim` düyməsini `Oyun qaydaları` bölməsinə və ya kiçik pill kimi alt sıraya köçürün.
  4. **İkinci dərəcəli naviqasiya (2x3 şəbəkə):** `Mağaza`, `Dostlar`, `Turnirlər`, `Gündəlik`, `Nailiyyətlər`, `Qaydalar` — kartlara ikon badge-i və qısa status (məs. Gündəlikdə yaşıl nöqtə) əlavə edin.
- **Nəyi silmək/böyütmək:** 4 düyməni 1 sıraya sığışdırmağı ləğv edin; `ÇAYXANA HESABINIZ` və `XOŞ GƏLMİSİNİZ` kimi artıq etiketləri silin.

### Oyun növləri (`PlayModes-720.png`)
- **Düzülüş:** Üst başlıq + kompakt `←` geri düyməsi → 3 geniş üfüqi kart (solda böyük ikon + domino daşı illüstrasiyası, ortada başlıq + 1 sətir izah, sağda ox `›`).
- **Dəyişiklik:** Hər kartın içindəki boş qutunu (`Visual` banneri) ləğv edin; `ONLAYN OYUN` kartını qızıl çərçivə ilə vurğulayın ki, əsas seçim seçilsin.

### Masa HUD-u (`DominoPrototypeHUDWidget.cpp`, `DominoCafeHUD.cpp`)
- **Düzülüş (portret 720x1280):**
  1. **Yuxarı tək zolaq (hündürlük `64 px`):** Solda yığcam xal (`BİZ 42 : 18 RƏQİB` + altında kiçik `Set 1:0`), sağda yalnız 2 ikon-düymə (`Kamera` və `Menyu/Səs`). `Səs` düyməsini menyuya köçürüb 3 sıx düyməni 2 toxunuş-dostu (`48x48`) ikona endirin.
  2. **İkinci zolaq (kompakt):** Ortada `Tərəfdaş` avatar+daş sayı; sol və sağ kənarlarda `Sol` və `Sağ` oyunçu pill-ləri (daş sayı + növbə parıltısı).
  3. **Növbə + Açıq uclar pill-i (masanın üst kənarında):** `SİZİN NÖVBƏNİZ · 14s` + açıq uclar `[4 | 6]` (və ya 13-xal xəbərdarlığı). İndi portretdə gizlənən `BoardTextBlock`-u bura çıxarın.
  4. **Aşağı əl paneli:** Şəffaf qoz/zümrüd rəf üzərində domino daşları; `SİZİN ƏLİNİZ / 7 DAŞ` yazısını silin (daşlar özü görünür). Yalnız `Pas` lazım olanda sağ üstündə qızıl/qırmızı pill kimi çıxsın.

### Əl sonu (`DominoHandEndWidget.cpp`)
- **Düzülüş:** Mərkəzləşdirilmiş kompakt kart (təfərrüatlar bağlı olanda hündürlüyü ekranın 65%-i, bütün ekranı tutmasın):
  1. Qələbə/Məğlubiyyət başlığı + səbəb (1 sətir).
  2. İri qızıl mükafat (`+34 xal`) + 2 komandanın `X / 101` progress bar-ı.
  3. Matç hesabı pill-i (`Setlər 1 : 0 · 3-ə qədər`) + `Növbəti əl: ...`.
  4. Düymələr: Üstdə tam enli qızıl **NÖVBƏTİ ƏL** (`64 px`), altında 2 kiçik düymə yan-yana (`Təfərrüatlar` | `Təkrar izlə`).
- **Dəyişiklik:** 3 düyməni bir sıraya sığışdırmağı ləğv edin; `HandEndSpacer` boşluğunu azaldın.

### Matç sonu (`DominoMatchEndWidget.cpp`)
- **Düzülüş:** Mərkəzi qələbə kartı: Kubok (qızıl halo ilə) → `QƏLƏBƏ!` / `MƏĞLUBİYYƏT` → İri set hesabı (`3 : 1`) + son set xalı → Mükafat/səviyyə açılışı üçün yaşıl/qızıl `RewardCard` bloku → Aşağıda 2 düymə (tam enli qızıl `YENİDƏN OYNA` / `NÖVBƏTİ SƏVİYYƏ`, altında ikinci dərəcəli `ANA MENYU`).

### Onlayn otaq (`OnlineLobby-720.png`, `DominoSeatLobbyWidget.cpp`)
- **Düzülüş:** Lobbi açılanda arxadakı `CafeScore` və `CafeView` tam gizlənsin (`Collapsed`).
  1. Başlıq `YERİNİ SEÇ` + sağda kiçik `Çıxış / Menyu` ikonu.
  2. Tək sətir status pill-i (`Oturub 2/4 · Hazır 1/4`).
  3. Zümrüd masa sxemi: 4 yer kartı (avatar + ad + yaşıl `Hazırdır` / boz `Gözləyir` nişanı), mərkəzdə 2 sətir `Komanda A (0+2)` / `Komanda B (1+3)`.
  4. Sabit alt panel (scroll-dan kənar!): Qızıl `HAZIRAM` (tam enli), altında 2 düymə (`Yeri boşalt` | `Dəvəti kopyala`).

### Digər ekranlar (`Settings-720.png`, `Shop-720.png`, `Friends-720.png`)
- **Ayarlar:** Düymə yığınını real sətirlərə çevirin: sol tərəfdə ad, sağda `AÇIQ/BA
﻿## 4. Gördüyün buglar

1. **Lobbi arxadakı HUD-un üstünə minir (`OnlineLobby-720.png`):** [DominoCafeHUD.cpp:693](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoCafeHUD.cpp#L693) portretdə `SeatSelectionLobby`-ni `Y=24`-də yerləşdirir, [DominoSeatLobbyWidget.cpp:98-99](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L98-L99) isə `CafeScore` (`Y=12`) və `CafeView` (`Y=12`) panellərini gizlətmir. Nəticədə `YERİNİ SEÇ` başlığı `DÖRD OYUNÇULU OTAQ` və `Oturaq/Menyu/Səs` düymələrinin üstündə çəkilir.
2. **Lobbidə sətir qırılması, gizli scroll və boş slotlar (`OnlineLobby-720.png`):**
   - [DominoSeatLobbyWidget.cpp:47](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L47): mərkəz qutusu `184 px` enində olduğundan `KOMANDA 0: 0 +` / `2` iki sətrə qırılır.
   - [DominoSeatLobbyWidget.cpp:22](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L22): `ScrollBarVisibility = Collapsed` verildiyindən altdakı `SeatLobbyConnectionHint` (sətir 80) kəsilmiş görünür.
   - [DominoSeatLobbyWidget.cpp:67-68](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L67-L68), [104-109](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L104-L109), [171](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp#L171): `LobbyStandButton`, `LobbyLeaveButton` və `LobbyStartButton` gizlədiləndə onların özü `Collapsed` olur, lakin onları bürüyən `USizeBox` (`MinDesiredHeight = MobileControlHeight`) açıq qalaraq boş şaquli sahə yaradır (`LobbyFillBotsButton` sətir 176-da `GetParent()`-i gizlədir).
3. **Ana menyuda mətn düymə sərhədindən daşır (`MainMenu-720.png`):** 4 əsas düymə bir sıraya sıxışdırıldığı üçün `OYNA` alt mətni sağdan kəsilir (`Kompüter,`) və aşağıdan daşıb `Mağaza` kartının üstünə minir; `Sürətli oyun` düyməsində `matç` sözü kənardan çıxır (`DominoCafeMenu.cpp` düzülüşü; [DominoMainMenuWidget.cpp:1570-1574](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1570-L1574) yalnız `CafePrimaryActionSize`-ı miqyaslayır).
4. **Mağazada başlıq toqquşması və kart kəsilməsi (`Shop-720.png`):** `MAĞAZA VƏ HƏDİYYƏLƏR` başlığındakı `R` hərfi `YENİLƏ` düyməsinin sol çərçivəsinə dəyir; üst tab və filtrlər ekranın ~65%-ni tutduğundan ilk məhsul kartının (`Qızılı ad`) `AL` / `HƏDİYYƏ` düymələri aşağıdan kəsilir.
5. **Portret Masa HUD toqquşması və itən məlumat:**
   - [DominoCafeHUD.cpp:673-676](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoCafeHUD.cpp#L673-L676): `CafeActions` `(468, 88, 224x64)` birbaşa `CafeTurn` `(24, 84, 672x72)` panelinin sağ hissəsinin üstünə düşür.
   - [DominoCafeHUD.cpp:698](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoCafeHUD.cpp#L698): `BoardTextBlock` portretdə `Collapsed` edildiyi üçün açıq uclar və 13-xal statusu görünmür.
   - [DominoCafeHUD.cpp:691](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoCafeHUD.cpp#L691), [750](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoCafeHUD.cpp#L750): `InGameSettings` portretdə `640 px` enində açılsa da, 2 sütunlu `GameMenuColumns` (`UHorizontalBox`) tək sütuna keçmir.
6. **Ölü kod və dil uyğunsuzluğu:** [DominoMainMenuWidget.cpp:1401-1420](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L1401-L1420)-də sətir 1403 `bFriendsVsBotsConnecting = false` etdiyindən sətir 1407-dəki xəta/404 emalı heç vaxt icra olunmur. [DominoMainMenuWidget.cpp:542](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp#L542)-də `OnlineJoinButton` mətni `REFRESH ROOMS` olaraq qalıb.

---

## 5. Prioritet

| Prioritet | İş | Həcm | Dəyişəcək fayllar |
| :--- | :--- | :---: | :--- |
| **P0** | Rəng/səth tokenlərini yenilə (isti qoz + zümrüd + qızıl CTA, kölgə/parıltı qatı) | **S** | `DominoPresentationStyle.h` |
| **P0** | Ana menyuda mətn daşmasını düzəlt (`OYNA` tam enli CTA, sürətli rejimlər alt sırada) | **S** | `DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp` |
| **P0** | Onlayn lobbi üst-üstə düşməsini düzəlt (`CafeScore`/`CafeView` gizlət, `USizeBox` parent-lərini gizlət, mərkəz enini artır, sabit alt panel) | **S** | `DominoSeatLobbyWidget.cpp`, `DominoCafeHUD.cpp` |
| **P1** | Portret Masa HUD-u yığcamlaşdır (`CafeTurn`/`CafeActions` toqquşmasını sil, açıq ucları göstər, 2 ikonlu üst zolaq) | **M** | `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget.cpp` |
| **P1** | Mağaza başlığını və üst filtrləri yığcamlaşdır (başlıq toqquşmasını və kart kəsilməsini aradan qaldır) | **M** | `DominonlineAccountWidget.cpp` (və mağaza alt-widget-i) |
| **P1** | Əl sonu və Matç sonu kartlarını kompaktlaşdır, əsas CTA-nı tam enli et | **M** | `DominoHandEndWidget.cpp`, `DominoMatchEndWidget.cpp` |
| **P2** | Ayarlar və Oyun menyusunu toggle/stepper sətirlərinə keçir, portretdə tək sütun et | **M** | `DominoCafeMenu.cpp`, `DominoCafeHUD.cpp` |
| **P2** | Oyun növləri kartlarını yenilə, mikro-animasiyalar əlavə et, ölü kodu təmizlə | **S** | `DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp` |
