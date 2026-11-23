# Dominonline UI yenilənmə planı (2026-11-23)

Mənbələr: üç müstəqil baxış — [REVIEW_GEMINI.md](REVIEW_GEMINI.md) (Gemini 4 Neon, medium), [REVIEW_CODEX.md](REVIEW_CODEX.md) (GPT 6.2 Sol, medium), [REVIEW_OPUS.md](REVIEW_OPUS.md) (Opus 5.5). Materiallar: istifadəçinin telefon şəkilləri ([phone/](phone/), landşaft), `Saved/StitchUI/Screens/*-720.png` render-ləri və UI kodu. Bu sənəd yalnız plandır, kod dəyişməyib.

"Tezliklə" düymələri və əlavə oyun növləri ayrıca thread-dədir, burada yoxdur.

---

## 1. Qısa nəticə

Üç model eyni nəticəyə gəldi: problem rəng və ya şrift seçimi deyil, **sistemin olmamasıdır**. Hər ekran öz başlığını, öz kartını, öz düyməsini qurur. Hər şey eyni ölçüdə və eyni vurğudadır, ona görə heç nə seçilmir. Üstəlik telefonda gözəl 3D çayxana böyük qaranlıq düzbucaqlı ilə örtülür və bu, "sönük" hissinin ən böyük səbəbidir.

Plan üç addımdır: (1) gözə ilk dəyən buqları düzəlt, (2) bir dizayn sistemi qur (tokenlər + 8 komponent), (3) ekranları bu sistemlə yenidən qur, ən çox görünəndən başlayaraq: ana menyu, masa HUD-u, nəticə, onlayn otaq.

## 2. Diaqnoz (üç baxışın birləşməsi)

| # | Problem | Harada | Kim gördü |
|---|---------|--------|-----------|
| 1 | İerarxiya yoxdur: 4 rejim bir sıraya sıxılıb, 6 kart eyni çəkidə, qızılı hər yerdə | Ana menyu, Mağaza, Ayarlar | hər üçü |
| 2 | 3D çayxana menyu arxasında böyük boz-qara panellə örtülür, kartlar yarı-şəffaf olduğundan fonla qarışır | Ana menyu (telefon) | Opus |
| 3 | Mətn düymədən daşır (OYNA, Sürətli oyun alt yazıları) | Ana menyu | hər üçü |
| 4 | Lobbi arxadakı HUD-un üstünə minir, yer kartları düymələrlə toqquşur | Onlayn otaq | hər üçü |
| 5 | Matç sonu iki ayrı pəncərədir, arxada köhnə HUD görünür, ikincinin ortası boşdur, "ƏLÇATAN DEYİL" reklam düyməsi göstərilir | Matç sonu (telefon) | Opus |
| 6 | HUD mətn yığınıdır: sol üst panel 5 sətir, alt təlimat cümləsi, "KOMANDAN 0 : 0 RƏQİBLƏR", "Set 0:0 / 1-ə qədər / 101 xal / ..." | Masa HUD-u | hər üçü |
| 7 | Növbə kimdədir — vizual göstərilmir; "Pas et" yeganə hərəkət olanda belə boz ikinci düymədir | Masa HUD-u (telefon) | Opus, Codex |
| 8 | 6 fərqli yaşıl səth (`GlassSheet`, `Frosted`, `HudSheet`, `304C42`...), soyuq boz-yaşıl tonlar | `DominoPresentationStyle.h` | Gemini, Opus |
| 9 | Kölgə, dərinlik, faktura yoxdur; 1 px çərçivəli düz qutular "prototip" kimi görünür | bütün ekranlar | Gemini, Opus |
| 10 | 14 fərqli şrift ölçüsü, böyük/kiçik hərf qarışıqdır | bütün ekranlar | Opus, Codex |
| 11 | Ekranların alt 30–40%-i boş (portret), Mağazada filtrlər məzmunu sıxışdırır | Oyun növləri, Dostlar, Mağaza | hər üçü |
| 12 | Proqramçı dili: "Yer 0", "KOMANDA 0: 0+2", "Xəyali xal", "Keçid: 3 san" | Lobbi, HUD | hər üçü |
| 13 | DEV nişanı və Staging paneli (`Plugins/DominoDevQA`) | telefon şəkilləri | Opus |

Qeyd 13: DevQA plugin-i yalnız Development build-də yüklənir (`Dominonline.uproject:20-23`). İstifadəçinin şəkilləri Development APK-dandır. Shipping APK-da yoxlanmalıdır, kod dəyişikliyi çox güman lazım deyil.

## 3. Vizual üslub: "Gecə çayxanası"

**Prinsip:** 3D çayxana səhnənin əsas bəzəyidir, UI onu örtməməli, çərçivələməlidir. Panellər qeyri-şəffaf və tünd olur, aralarında səhnə açıq görünür. Qızılı yalnız ən vacib bir şey üçündür.

### Rəng tokenləri (yeni, `DominoPresentationStyle.h`)

| Token | Hex | Rol |
|-------|-----|-----|
| `BgDeep` | `#120C08` | ən tünd fon, overlay kölgə (70%) |
| `Surface` | `#1D2A23` | əsas kart/panel (qeyri-şəffaf və ya 94%) |
| `SurfaceRaised` | `#26372E` | basılan/seçilən kart, ikinci düymə |
| `Walnut` | `#291D15` | başlıq zolağı, alt naviqasiya, qoz akcent |
| `Felt` | `#0F3A27` | masa ilə bağlı elementlər, "hazır" |
| `Line` | `#FFFFFF` 10% | bütün çərçivələr (qızılı çərçivə yox) |
| `Gold` | `#F2C14E` → `#C99524` qradiyent | **yalnız** əsas düymə, coin, qələbə, aktiv növbə |
| `OnGold` | `#2B1D00` | qızılı üzərində mətn |
| `TeamA` | `#F2C14E` | bizim komanda (halqa, hesab) |
| `TeamB` | `#4FB3A3` | rəqib komanda |
| `Danger` | `#C8452D` / mətn `#FFB4AB` | taymer < 5 s, məğlubiyyət, silmə |
| `Text` | `#F7EBDD` | əsas mətn |
| `TextDim` | `#B9A994` | ikinci mətn |
| `TextOff` | `#7D6F60` | söndürülmüş |

Köhnə `GlassSheet`, `FrostedPanel`, `RaisedGlassButton` (`#304C42`, `#C5D7C0`) yeni tokenlərə yönləndirilir, sonra silinir.

### Tipoqrafiya

İki şrift qalır (Epilogue Bold başlıq, Plus Jakarta Sans mətn). Ölçülər iki kətan üçün:

| Rol | Landşaft 1280x720 | Portret 720 eni |
|-----|------|------|
| Display (QƏLƏBƏ, hesab) | 64 | 64 |
| H1 ekran başlığı | 32 | 40 |
| H2 kart başlığı | 22 | 30 |
| Düymə | 20 Bold | 28 Bold |
| Mətn | 16 | 24 |
| Caption / chip | 13 | 20 |

Başlıqlar cümlə hərfi ilə ("Oyun növləri"), böyük hərf yalnız kiçik kicker etiketlərdə. Hesab və taymer rəqəmləri sabit enli (tabular).

### Ölçü, forma, dərinlik

- Boşluq: 8 / 12 / 16 / 24 / 32 / 48. Ekran kənarı 24.
- Radius: chip 999, düymə 12, kart 16, modal 20.
- Kölgə: UMG-də kartın altında 0/4 px sürüşmüş `#000` 40% qat + üst kənarda 1 px `#FFE79E` 15% işıq xətti (Gemini təklifi).
- Toxunma sahəsi: landşaftda min 56, portretdə min 96 dizayn vahidi.
- İkonlar: bir set, eyni xətt qalınlığı, 28–40 vahid; rejim kartlarında 56 vahid dolu ikon.
- Hərəkət: düymə 0.96 miqyas 100 ms; panel açılışı solma + 14 vahid sürüşmə 180 ms; xal/coin count-up 250–600 ms; qələbədə bir dəfə qızılı parıltı + konfeti. Kubok davamlı yellənməsin (Codex).

## 4. Komponentlər (bir dəfə yazılır, hər yerdə işlənir)

Yeni fayl `Source/Dominonline/DominoUiKit.h/.cpp` (və ya `DominoPresentationStyle.h` içində):

1. `ScreenHeader` — sol: geri ox ikonu; orta: H1; sağ: istəyə görə coin pill. "GERİ" yazılı qutu ləğv.
2. `Card` — Surface + kölgə + `Line` çərçivə; variantlar: normal, seçilmiş, qızılı (hero).
3. `PrimaryButton` (qızılı qradiyent), `SecondaryButton` (SurfaceRaised), `GhostButton` (yalnız mətn), `DangerButton`.
4. `IconButton` — dairəvi 56/96, tooltip/əlçatan ad ilə.
5. `Chip` / `Pill` — status ("Tezliklə", "Hazır", "2/4"), coin, hesab.
6. `SegmentedTabs` — Mağaza/Əşyalarım kimi tablar, bir sıra.
7. `PlayerBadge` — avatar dairəsi + ad + daş sayı + komanda rəngli halqa + taymer halqası.
8. `Modal` — tam ekran tünd overlay (arxadakı HUD gizlənir) + mərkəzi kart + sabit alt düymə sahəsi.

## 5. Ekran-ekran dəyişikliklər

Telefonda oyun landşaftdır (şəkillər), portret düzülüş də dəstəklənir. Hər ekran üçün əvvəl landşaft.

### 5.1 Ana menyu
- **Böyük qaranlıq arxa panel silinir.** 3D çayxana tam görünür; yalnız sol kənarda yumşaq qradiyent kölgə (mətn oxunsun deyə).
- **Sol sütun (~36%):** loqo + ad; altında profil kartı (avatar, ad, səviyyə XP zolağı ilə, coin pill + "+"); tənzimləmə ikonu sağ üst küncə.
- **Sağ sütun:** 
  1. Hero **OYNA** kartı (qızılı, iri domino ikonu, bir sətir alt yazı, daşma yoxdur).
  2. Rejim sırası 3 bərabər kart: Sürətli oyun, Dostla botlara qarşı, Təlim — ikon + ad + bir sətir; "Tezliklə" lazım olsa küncdə `Chip`.
  3. Alt naviqasiya zolağı (ikon + qısa ad): Mağaza, Dostlar, Turnirlər, Gündəlik (qırmızı nöqtə ilə), Daha çox (Nailiyyətlər, Qaydalar).
- "XOŞ GƏLMİSİNİZ", "ÇAYXANA HESABINIZ" etiketləri silinir.
- **Portret:** başlıq zolağı → profil sətri → hero OYNA → 3 rejim kartı (bir sıra və ya 2+1) → alt naviqasiya (5 ikon). Boş qalan aşağı hissə alt naviqasiyaya gedir.

### 5.2 Oyun növləri / Dostlar
- `ScreenHeader` + 3 sətir-kart (solda fərqli ikon, ortada ad + bir sətir, sağda ›). Təkrarlanan domino təsviri və boş ikon zolağı silinir. Dostlarda ikinci başlıq ("Bir masa, dörd dost") silinir, düymə yazıları bir sətirdə.

### 5.3 Masa HUD-u (landşaft)
- **Yuxarı mərkəz:** hesab pill — `Biz 42 : 18 Onlar` (TeamA/TeamB rəngi), altında hədəf və set nöqtələri `●●○ · 101`. Venue adı və "1-ə qədər" texniki sətri silinir. "KOMANDAN" səhvi düzəlir.
- **Oyunçular:** 3 `PlayerBadge` (Sol, Ortaq, Sağ): avatar + ad + daş sayı. Növbəsi olanın avatarının ətrafında geri sayan halqa, son 5 s-də qırmızı. Sol üstdəki 5 sətirlik status paneli ləğv olunur.
- **Status:** "Uyğun daş yoxdur", "Sizin növbəniz" kimi tək qısa mesaj masanın üstündə pill kimi, 2 s sonra yox olur. Açıq uclar və 13-xal statusu ("Xəyali xal") kiçik ikonlu chip-ə çevrilir.
- **Sağ üst:** yalnız bir menyu ikonu (☰); Masa/Kamera, Səs onun içində.
- **Əl rafı:** panel fonu nazik və şəffaf; "ƏLİNİZDƏ / 7 DAŞ" başlığı silinir; oynana bilən daşlar qalxıq + parıltılı, oynanmayanlar 50% tünd.
- **Pas:** yalnız pas lazım olanda, qızılı əsas düymə, rafın sağında; alt təlimat cümləsi yalnız ilk dəfə (təlim rejimində) göstərilir.
- **Portret:** Gemini-nin tapdığı toqquşma (`CafeActions` ↔ `CafeTurn`, `DominoCafeHUD.cpp:673-676`) düzəlir, `BoardTextBlock` gizlənmir, oyun menyusu tək sütun olur.

### 5.4 Əl sonu
- Masanın üstündə kompakt `Modal`: nəticə başlığı + səbəb (1 sətir) → iri `+34 xal` (count-up) → iki komandanın `X / 101` zolağı → "Növbəti əl: Sol" → tam enli **Növbəti əl**; altında kiçik `Təfərrüatlar` (açılıb-yığılır) və `Təkrar`.

### 5.5 Matç sonu (bir pəncərə)
- Tam ekran tünd overlay, **arxadakı HUD tam gizlənir** (indi "MATÇ BİTDİ / Yekun netice" və "SİZİN KOMANDA QAZANDI" görünür).
- Kubok (bir dəfə animasiya) → **Qələbə!** / **Məğlubiyyət** → iri set hesabı `1 : 0` → son set xalı → mükafat sırası: `+10 Coin` və `+5 XP` kartları count-up ilə, XP zolağı dolur; yeni səviyyə açılıbsa ayrıca qızılı chip.
- Düymələr: **Növbəti səviyyə / Yenidən oyna** (qızılı, əsas), **Ana menyu** (ikinci). Reklamla ikiqat mükafat yalnız əlçatan olanda kiçik `SecondaryButton` kimi; "ƏLÇATAN DEYİL" heç vaxt göstərilmir.
- İndiki ikinci "Matç nəticəsi" pəncərəsi (Normal mükafatı al + Bağla) bu pəncərəyə birləşir, mükafat avtomatik götürülür.

### 5.6 Onlayn otaq (yer seçmə)
- Lobbi açıq olanda `CafeScore`, `CafeView`, əl rafı gizlənir (`DominoSeatLobbyWidget.cpp:98-99`).
- Üst: otaq adı + kod (kopyala ikonu), `2/4 oturub · 1/4 hazır` chip, çıxış ikonu.
- Mərkəz (landşaftda masanın özü üzərində): 4 `PlayerBadge` masanın dörd tərəfində; boş yer "+ Otur"; dolu yer avatar + ad + ✓. Komandalar rəngli halqa ilə: **Komanda A** (yer 1 və 3), **Komanda B** (yer 2 və 4). Nömrələr 1-dən.
- Alt sabit sahə: **Hazıram** (qızılı); söndürülübsə altında səbəb ("4 oyunçu lazımdır"); yanında `Dəvət et` ikon düyməsi; "Yerdən qalx" və "Otaqdan çıx" kiçik ghost düymələr.
- Boş `USizeBox` qabıqları gizlənsin (`DominoSeatLobbyWidget.cpp:67-68, 104-109, 171`), scroll göstəricisi görünsün.

### 5.7 Digər ekranlar
- **Mağaza:** `ScreenHeader` ("Mağaza", sağda coin) → `SegmentedTabs` (Mağaza / Əşyalarım / Hədiyyələr; Gələn/Göndərilən Hədiyyələr içində) → bir sıra sürüşən kateqoriya chip-ləri → mallar şəbəkəsi (landşaft 4, portret 2 sütun), kartda önizləmə + qiymət pill + Al. "YENİLƏ" başlıqdan çıxır (aşağı çəkib yeniləmə və ya ikon).
- **Ayarlar:** sətirlər — sol ad, sağda açar/stepper; qruplar: Səs → Görünüş → Bildirişlər → Dil → Hesab.
- **Turnirlər / Bildirişlər / Hesab:** `ScreenHeader`, filtrlər bir sıra chip, məzmun dərhal sonra; hesab silmə aşağıda ayrıca `DangerButton`.

## 6. Düzəldiləcək buqlar (P0)

| Bug | Fayl |
|-----|------|
| OYNA və Sürətli oyun alt yazıları daşır | `DominoCafeMenu.cpp:689`, `DominoMainMenuWidget.cpp:1570-1574` |
| Lobbi HUD-un üstünə minir; mərkəz mətni qırılır; boş SizeBox-lar; gizli scroll | `DominoSeatLobbyWidget.cpp:21-22, 47, 67-68, 98-109, 171`, `DominoCafeHUD.cpp:693` |
| Matç sonunda arxa HUD görünür, iki pəncərə, "ƏLÇATAN DEYİL" düyməsi | `DominoMatchEndWidget.cpp`, `DominonlineRewardWidget.cpp`, `DominoCafeHUD.cpp` |
| Mağaza başlığı YENİLƏ ilə toqquşur, məhsul kartı kəsilir | `DominonlineInventoryWidget.cpp:65, 86` |
| Portret HUD: `CafeActions` ↔ `CafeTurn` toqquşması, gizli `BoardTextBlock`, oyun menyusu iki sütun | `DominoCafeHUD.cpp:673-676, 691, 698, 750` |
| "KOMANDAN" → "Biz", "Yer 0/KOMANDA 0" → 1-dən, "REFRESH ROOMS" tərcüməsiz | `DominoTextCatalog.inl:140`, `DominoSeatLobbyWidget.cpp`, `DominoMainMenuWidget.cpp:542` |
| Nəticə düymələri portretdə 68 (96 olmalı), Təfərrüatlar mətni sətrə keçmir | `DominoHandEndWidget.cpp:106`, `DominoMatchEndWidget.cpp:155` |
| DEV/Staging panelinin Shipping-də olmadığını yoxla | `Dominonline.uproject`, Shipping APK |

## 7. İş ardıcıllığı və model bölgüsü

Layihə qaydasına görə: Codex əsas icraçı, Gemini böyük kontekstli işlər, Opus plan və yoxlama, Sonnet xırda düzəlişlər. Eyni vaxtda iki icraçı eyni faylı dəyişmir. Hər mərhələdən sonra build + `tools/validate_stitch_ui.ps1` + yeni HUD/nəticə screenshot-ları, Opus render-lərə baxır, sonra telefon APK yoxlaması.

| Mərhələ | İş | İcraçı | Fayllar | Həcm |
|---|---|---|---|---|
| **0** | P0 buqları (bölmə 6) və mətnlər | Sonnet 5.5 | bölmə 6-dakı fayllar | S |
| **0** | HUD, əl sonu, matç sonu, lobbi üçün landşaft+portret screenshot fixture-ləri (indi yoxdur) | Codex | `tools/validate_stitch_ui.ps1`, `DominoPaletteVisualTest.cpp` | S |
| **1** | Tokenlər + 8 komponent (bölmə 3–4), köhnə səthləri yönləndir | Codex | `DominoPresentationStyle.h`, yeni `DominoUiKit.*` | M |
| **2a** | Ana menyu + alt naviqasiya + 3D fonu açmaq | Codex | `DominoCafeMenu.cpp`, `DominoMainMenuWidget.*` | L |
| **2b** | Masa HUD-u (hesab pill, PlayerBadge + taymer halqası, menyu ikonu, Pas) | Codex (ayrı run, 2a ilə paralel) | `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget.*` | L |
| **2c** | Əl sonu + vahid matç sonu + lobbi | Codex | `DominoHandEndWidget.cpp`, `DominoMatchEndWidget.cpp`, `DominonlineRewardWidget.cpp`, `DominoSeatLobbyWidget.cpp` | M |
| **3** | Qalan ekranların yeni komponentlərə köçürülməsi (Mağaza, Ayarlar, Turnir, Hesab, Bildiriş, Dostlar) — çox faylı birlikdə görmək lazımdır | Gemini 4 Neon | `Dominonline*Widget.cpp`, `DominoCafeMenu.cpp` (2a bitəndən sonra) | L |
| **4** | Animasiyalar (count-up, konfeti, panel keçidləri), ikon seti, səslər | Codex | `DominoPresentationStyle.h`, yeni assetlər | M |
| hər mərhələ | Render-lərə baxış, plana uyğunluq, qəbul | Opus 5.5 | — | — |

2a, 2b və 2c fərqli fayllardadır, mərhələ 1 bitəndən sonra paralel gedə bilər. Mərhələ 3 2a-dan sonra başlayır (`DominoCafeMenu.cpp` ortaqdır).

## 8. Modellər arasında fərqlər və seçimim

- **Fon:** Codex və Gemini köhnə `#1C110A` qozu saxlamağı təklif edir. Telefon şəkilləri göstərir ki, menyu arxasında 3D səhnə var; ona görə tək rəngli fon əvəzinə səhnəni açıq saxlayıb panelləri qeyri-şəffaf etməyi seçdim.
- **Oyun növləri ekranı:** Opus ləğv etməyi, Codex/Gemini saxlamağı təklif etdi. Seçim: hələlik saxlanır (Kompüter / LAN / Onlayn seçimi lazımdır), amma sətir-kart düzülüşü ilə.
- **İkinci aksent:** Gemini yaşıl, Opus firuzə təklif etdi. Komanda rəngi qızılı ilə qarışmasın deyə firuzə (`#4FB3A3`) seçildi; "hazır" vəziyyəti üçün `Felt` yaşılı qalır.
- **Portret şrift ölçüləri:** Codex daha iri (mətn 26–28), Gemini daha kiçik (16–17) təklif etdi; 720 kətanda 48 dp hədəfə uyğun olaraq orta yol (mətn 24, düymə 28) seçildi.

## 9. Ayrıca qeyd (başqa thread üçün)

Gemini `DominoMainMenuWidget.cpp:1401-1420`-də "Dostla botlara qarşı" bağlantı xətasının emalının heç vaxt işləmədiyini (ölü kod) qeyd etdi. Bu, "Tezliklə" düymələri ilə bağlı thread-ə ötürülür.
