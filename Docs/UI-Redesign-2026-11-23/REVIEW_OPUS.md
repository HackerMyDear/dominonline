# Opus UI baxışı (2026-11-23)

Mənbə: `Saved/StitchUI/Screens/*-720.png` render-ləri (bu gün 11:10) və `DominoPresentationStyle.h`, `DominoMainMenuWidget.cpp`, `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget.cpp`, `DominoMatchEndWidget.cpp`. Masa HUD-u, əl sonu və matç sonu üçün render yoxdur, onları koddan qiymətləndirdim.

## 1. Ümumi diaqnoz

1. **İerarxiya yoxdur.** Ana menyuda 6 eyni ölçülü, eyni rəngli, eyni çərçivəli kart var (Mağaza, Dostlar, Turnirlər, Gündəlik, Nailiyyətlər, Qaydalar). Göz harada başlayacağını bilmir. Qızılı rəng hər yerdədir (başlıq, mətn, çərçivə, düymə, coin), ona görə heç nə seçilmir.
2. **Ekranın yarısı boşdur.** Ana menyuda y≈840–1280 arası, Oyun növləri və Dostlar ekranlarında aşağı 40% tamamilə boş qalır. Bu "sadə" və "yarımçıq" hissini yaradır.
3. **Fon düz rəngdir.** `Charcoal #1C110A` üzərində heç bir işıq, faktura, çayxana atmosferi yoxdur. Oyunun 3D çayxanası, videoları və loqosu var, amma menyu bunlardan istifadə etmir. "Sönük" hissinin əsas səbəbi budur.
4. **Yeşil tonlar qarışıqdır.** Kodda ən azı 6 yaşıl var: `Emerald 0D3B26`, `GlassSheet`, `304C42` (RaisedGlass), `152C27` (Frosted), `142621` (fallback), `HudSheet`. Render-lərdə kartlar boz-yaşıl (#2C4A3F civarı) görünür, bu da palitranı bulanıq edir.
5. **Tipoqrafiya şkalası yoxdur.** Widget-lərdə 4-dən 72-yə qədər 14 müxtəlif şrift ölçüsü işlənir (15, 16, 17, 19, 20, 22...). Klassik HUD (`AddText`, `DominoPrototypeHUDWidget.cpp:1196`) Stitch şriftini ümumiyyətlə tətbiq etmir. Böyük hərf / kiçik hərf qarışıqdır: "OYUN NÖVLƏRİ", "Dostlar", "MAĞAZA VƏ HƏDİYYƏLƏR".
6. **Komponent sistemi yoxdur.** Hər ekran öz başlığını, öz "GERİ" düyməsini, öz kartını qurur. Nəticədə hər ekran bir az fərqli görünür ("qarışıq").
7. **HUD-da texniki mətn.** Mətnlər kataloqla tərcümə olunur, amma məzmun texnikidir: "KOMANDAN 0 : 0 RƏQİBLƏR" (`DominoTextCatalog.inl:140`, "KOMANDAN" səhvdir), "Set 0:0 / 1-ə qədər / 101 xal / ...", "Keçid: 3 san", "Xəyali xal". Lobbidə "Yer 0", "KOMANDA 0: 0 + 2" proqramçı dilidir.
8. **DEV nişanı və Staging paneli** `Plugins/DominoDevQA` plugin-indəndir, yalnız Development build-də yüklənir (`Dominonline.uproject:20-23`). Shipping APK-da görünməməlidir; istifadəçinin şəkilləri Development APK-dandır. Yenə də yoxlanmalıdır.

## 2. Gördüyüm buglar (render-lərdə)

- **Ana menyu:** "OYNA" kartının alt yazısı ("Kompüter, onlayn və yerli şəbəkə") düymədən daşıb "Mağaza" kartının üstünə düşür. Yuxarı sırada 4 düymə 720 eninə sıxışdırılıb; "Dostla botlara qarşı" başqa şriftlə (Body, nazik) yazılıb, "Sürətli oyun" isə Heading ilə.
- **Onlayn otaq:** "YERİNİ SEÇ" başlığı arxadakı HUD-un "DÖRD OYUNÇULU OTAQ" yazısı və "Oturaq / Menyu / Səs" düymələri ilə üst-üstə düşür (lobbi HUD-u örtmür). Yer kartlarında mətn 4 sətrə bölünür, "Yer 2" kartı masanın kənarını kəsir, ən aşağıdakı düymə kəsilib.
- **Mağaza:** başlıq 2 sətrə düşür və "YENİLƏ/GERİ" düymələrinə dəyir. Məzmundan əvvəl 9 düymə (4 tab + 5 kateqoriya) var, mallar ekranın yalnız 40%-ni alır.
- **Dostlar:** düymə yazıları boş yer olduğu halda 2 sətrə bölünür ("Onlayn otaqlara / bax"); başlıq iki dəfə təkrarlanır ("Dostlar" + "Bir masa, dörd dost").
- **Oyun növləri:** "GERİ" böyük kvadrat qutudur, başlığın yanında yersiz görünür.

## 2b. Telefon ekran şəkilləri (istifadəçidən, `phone/*.jpg`, landşaft 2848x1312)

Telefonda oyun **landşaftdır** və menyu arxasında canlı 3D çayxana var. Bu, render-lərdən fərqli və daha yaxşı bir başlanğıcdır.

- **Ana menyu (01):** gözəl 3D çayxana tam ekran böyük boz-qara düzbucaqlı ilə örtülüb, səhnə solğunlaşır. Bu, "sönük" hissinin ən böyük səbəbidir. "Sürətli oyun · Tezliklə" və "Dostla botlara qarşı · Tezliklə" yarı-şəffaf, mətn düymədən daşır ("Tez 2x2 onlayn matç" Dostlar kartının üstünə düşür), "OYNA" alt yazısı da daşır. "Təlim" ayrı ölçüdədir. Kartlar yarı-şəffaf yaşıl olduğundan arxa fonla qarışır.
- **Masa HUD (02):** sol üst panel 5 sətir mətndir ("UYĞUN DAŞ YOXDUR / Keçid: 3 san / Açıq uclar: 1/1 / Xəyali xal: Sizin komanda 11 (1/3)"). Aşağıda uzun təlimat cümləsi. "KOMANDAN 0 : 0 RƏQİBLƏR" (yazı səhvi: "KOMANDAN"), altında "Set 0:0 / 1-ə qədər / 101 xal / Məhəllə çayxanası" texniki sətir. Sağ üstdə 3 mətn düyməsi ("Masa / Menyu / Səs"). Oyunçu kartları "Sol / 7 Kompüter" kimi texniki etiketlərdir. Növbənin kimdə olduğu vizual göstərilmir. "Pas et" boz ikinci dərəcəli düymədir, halbuki o anda yeganə hərəkətdir. Əl paneli fonu masanı örtür.
- **Matç sonu (03, 04):** iki ardıcıl pəncərə. Birincidə arxada köhnə HUD ("MATÇ BİTDİ / Yekun netice", "SİZİN KOMANDA QAZANDI" zolağı, hesab, əl paneli) görünür və qarışıqlıq yaradır. İkinci "Matç nəticəsi" pəncərəsinin ortası boşdur, "REKLAM — 10 COIN CƏMİ · ƏLÇATAN DEYİL" söndürülmüş düyməsi istifadəçiyə göstərilir (göstərilməməlidir), "Normal mükafatı al" + "Bağla" iki ayrı addımdır. Mükafat qələbə pəncərəsinə birləşdirilməlidir.
- **Onlayn otaq (05):** "Boş yer / Qoşulmaq üçün toxun" kartı düymələrlə üst-üstə düşür, digər yerlər görünmür. Sağda **Staging/DEV paneli** ("Cloudflare staging, Otaq: 0e3364..., HTTPS sağlamlıq RTT", "Raundu bitir", "Bota daş əlavə et") və solda **DEV** nişanı oyunçuya görünür. "KOMANDA 0: 0+2 · KOMANDA 1: 1+3" proqramçı dilidir. "HAZIRAM" söndürülüb, amma niyə söndürüldüyü yazılmayıb.
- **Bütün ekranlarda:** sol kənarda "DEV" nişanı (buraxılış APK-sında olmamalıdır).

## 3. Vizual üslub təklifi: "Gecə çayxanası"

- **Əhval:** isti, gecə işığı, taxta və xalça, armudu stəkan. Premium, amma sakit.
- **Fon:** tünd qoz `#140C07` üzərində yuxarıdan isti radial işıq (`#3A2414` → şəffaf) və 4–6% opaklıqda xalça naxışı. Ana menyuda çayxana videosunun/render-inin bulanıq kadrı.
- **Rənglər (rolla):**
  - Səth: `#1E2E26` (bir dənə əsas kart rəngi), qalxmış səth `#27392F`, sərhəd `#FFFFFF` 8%.
  - Əsas aksent (yalnız əsas düymə, coin, qələbə): qızılı `#F2C14E`, üstündə mətn `#2B1D00`.
  - İkinci aksent (komanda B, məlumat): firuzə `#4FB3A3`.
  - Çay qırmızısı (bildiriş nöqtəsi, təhlükə, "Canlı"): `#C8452D`.
  - Mətn: `#F7EBDD` (əsas), `#B9A994` (ikinci), `#7D6F60` (söndürülmüş).
- **Tipoqrafiya (720 kətan):** Display 56 / H1 36 / H2 26 / Body 20 / Caption 16. Yalnız iki çəki: Heading Bold və Body Regular. Başlıqlar cümlə hərfi ilə ("Oyun növləri"), böyük hərf yalnız kiçik etiketlərdə (kicker).
- **Boşluq:** 8-lik şəbəkə: 8 / 16 / 24 / 32 / 48. Ekran kənarı 24.
- **Künclər:** kart 20, düymə 16, chip/pill 999. **Kölgə:** kartların altında 0/8/24 qara 40%; əsas düymədə qızılı parıltı (glow) 25%.
- **İkonlar:** bir set, 2px xətt, 32 px; rejim kartlarında dolu (filled) 56 px ikon və ya kiçik illüstrasiya.
- **Hərəkət:** ekran keçidi 180 ms sürüşmə+solma; düymə basılanda 0.96 miqyas; coin/XP sayğacı count-up; qələbədə qızılı parıltı və konfeti.

## 4. Ekran-ekran dəyişikliklər

**Ana menyu (yuxarıdan aşağı):**
1. Üst zolaq: avatar (dairə, səviyyə halqası) + ad + XP zolağı; sağda coin pill (`2 000`, + düyməsi) və tənzimləmə ikonu.
2. Hero kart (ekranın ~30%-i): çayxana masası şəkli fonunda böyük "OYNA" düyməsi, altında bir sətir "Sürətli oyun · 2x2".
3. Rejim şəbəkəsi 2x2: Kompüterlə, Dostla botlara qarşı, Dost otağı, Təlim. Hər kartda dolu ikon, ad, bir sətir izah. "Tezliklə" lazım olsa, kartın küncündə kiçik chip.
4. Gündəlik bonus zolağı (bir sətir, sağda "Al" düyməsi).
5. Alt naviqasiya (5): Ana səhifə, Dostlar, Turnirlər, Mağaza, Profil. Nailiyyətlər və Qaydalar Profil/Daha çox altına keçir.

**Oyun növləri:** ayrıca ekran kimi ləğv et; rejimlər ana menyunun 2x2 şəbəkəsinə köçür. Qalarsa: siyahı kartları (ikon solda, ad+izah sağda, ox), hündürlük 120.

**Ortaq başlıq (bütün alt ekranlar):** sol üstdə geri ox ikonu (56x56), mərkəzdə H1 başlıq, sağda isteğe bağlı coin pill. "GERİ" yazılı qutu yox.

**Masa HUD-u (landşaft 1280x720):**
- Yuxarı mərkəz: hesab pill "Biz 45 : 30 Onlar", altında hədəf 101 və set nöqtələri ●●○ (mətn sətri əvəzinə).
- Dörd oyunçu: avatar dairəsi + ad + qalan daş sayı; növbəsi olanın avatarının ətrafında geri sayan halqa (`Time left: 9 s` mətni əvəzinə). Komanda rəngi halqada (qızılı / firuzə). İndi seat panelləri gizlidir (`DominoCafeHUD.cpp:155`).
- Sağ üst: yalnız bir menyu ikonu (☰). Səs, görünüş, kamera menyunun içində.
- "LOOK AROUND" paneli: mətn başlığı silinsin, 3 kiçik dairəvi ikon qalsın və ya jestə keçsin.
- Əl rafı: panel fonu yox, daşlar birbaşa masanın kənarında; oynana bilən daşlar qalxıq + parıltı, oynanmayanlar 50% tünd.
- "Pas" düyməsi yalnız lazım olanda, böyük, mərkəzdə.
- Bütün HUD mətni Azərbaycan dilinə.

**Əl sonu:** mərkəzdə kart: "Komandanız qazandı +35" (Display), altında hər oyunçunun əlində qalan xallar, hesabın count-up animasiyası, 3 saniyəlik avtomatik keçid zolağı.

**Matç sonu:** tam ekran; qələbədə qızılı işıq + konfeti, məğlubiyyətdə sakit tünd. Böyük "Qələbə!"/"Məğlubiyyət", set hesabı, sonra mükafat kartı: +Coin, +XP (zolaq dolur, səviyyə qalxırsa ayrıca an). Düymələr: "Yenidən oyna" (əsas), "Ana menyu" (ikinci). Reklamla ikiqat mükafat varsa ayrıca kiçik düymə.

**Onlayn otaq (yer seçmə):**
- Lobbi açıq olanda arxadakı HUD tam gizlənsin (bug).
- Üst: otaq adı + kod (kopyalama ikonu ilə), "2/4 oturub" chip.
- Mərkəz: yuxarıdan görünən masa, 4 dairəvi yer; boş yer "+" ilə, dolu yer avatar + ad + ✓ (hazır). Komandalar rəngli: "Komanda A" qızılı (yer 1 və 3), "Komanda B" firuzə (yer 2 və 4). Nömrələr 1-dən başlasın.
- Alt (sabit): "Hazıram" əsas düymə; yanında "Dəvət et" ikon düyməsi; "Yerdən qalx" kiçik mətn düyməsi.

**Mağaza:** üstdə 2 tab (Mağaza / Əşyalarım), "Göndərilən/Gələn" hədiyyələr Əşyalarım içinə. Kateqoriyalar bir sıra üfüqi sürüşən chip. Mallar 2 sütunlu şəbəkə, kartda önizləmə şəkli, qiymət pill-i.

**Dostlar:** təkrarlanan başlıq silinsin; 3 seçim siyahı kartı (ikon + ad + izah); düymə yazıları bir sətirdə.

## 5. Prioritet

| P | İş | Həcm | Fayllar |
|---|----|------|---------|
| P0 | Dizayn tokenləri və komponentlər: rəng/şrift/boşluq şkalası, `ScreenHeader`, `Card`, `PrimaryButton`, `SecondaryButton`, `IconButton`, `Chip`, `Pill` | M | `DominoPresentationStyle.h` (+ yeni `DominoUiComponents.h/.cpp`) |
| P0 | Render buglarını düzəlt: OYNA daşması, lobbi-HUD üst-üstə, mağaza başlığı, Dostlar wrap | S | `DominoMainMenuWidget.cpp`, `DominoCafeHUD.cpp`, `DominonlineInventoryWidget.cpp`, `DominoSeatLobbyWidget.cpp` |
| P0 | HUD və lobbi mətnlərini Azərbaycan dilinə, "Yer 0/Komanda 0" → 1-dən | S | `DominoCafeHUD.cpp`, `DominoTextCatalog*.inl`, `DominoSeatLobbyWidget.cpp` |
| P1 | Ana menyu yenidən qurulması + alt naviqasiya + fon | L | `DominoMainMenuWidget.cpp/.h` |
| P1 | HUD: hesab pill, avatarlar + taymer halqası, tək menyu ikonu | L | `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget.*` |
| P1 | Əl sonu və matç sonu yenidən | M | `DominoHandEndWidget.cpp`, `DominoMatchEndWidget.cpp` |
| P1 | Onlayn otaq masası | M | `DominoSeatLobbyWidget.cpp`, `DominoCafeHUD.cpp` |
| P2 | Mağaza, Dostlar, Turnir, Profil, Tənzimləmələr yeni komponentlərə | L | müvafiq widget-lər |
| P2 | Animasiyalar, konfeti, ikon seti, xalça fakturası | M | yeni assetlər + `DominoPresentationStyle.h` |
| P2 | HUD, əl sonu, matç sonu üçün screenshot fixture | S | `tools/validate_stitch_ui.ps1`, test fayl |
