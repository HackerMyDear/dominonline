# Səhər hesabatı — UI 2-ci keçid "Şüşə çayxana" (2026-11-24)

**Qısa:** yeni audit yox idi (2026-11-23 15:15-dən sonra heç bir `Audit-*`, `RESULT_*`, `REVIEW_*` yazılmayıb), ona görə bütün gecə Track B — bütün oyunun şüşə (glassmorphism) dizaynına keçirilməsi — edildi. Ana menyu, mağaza, ayarlar, profil/giriş, dostlar, turnirlər, mükafat, təlim, reaksiyalar, bağlantı statusu və masa üstü oyun növü HUD-u artıq eyni şüşə sistemindən çəkilir. Kod kompilyasiya olunur, UI testləri keçir. **Commit edilməyib.**

## 1. Nə edildi

### Dizayn sistemi v2 (Opus)
- **Palitra** (`DominoPresentationStyle.h`): tüstülü mürəkkəb-yaşıl şüşə (`GlassFill` 0.76, `GlassFillStrong` 0.88, `GlassRaised` 0.80), isti krem kənarlar (`#FFF3DC`), qızılı `#F4C25A` yalnız əsas hərəkət/coin üçün, **nanə** `#52C7B4` seçim və fokus üçün, ayrıca `Success` (hazır/geyinilib). Mətn: `TextMain #FAF3E8`, `TextDim #CFC3B2`, `OnGold #241700`.
- **Kontrast avtomatik yoxlanır**: ən parlaq kafe pəncərəsi (`#F0B860`) üzərində TextMain ≥ 7:1, TextDim ≥ 4.5:1 (`Dominonline.UI.Glass.Contrast`).
- **Şüşə lövhə** (`DominoGlass.h/.cpp`, `UDominoGlassBorder`): 3 qat yumşaq kölgə, şəffaf doldurma, 3 pilləli yumşaq parıltı (sheen), isti kənar, yuxarıda 1 px işıq xətti. Hamısı yuvarlaq qutularla — ES3.1-də qradiyent ağ/düz çıxdığı üçün qradiyent yoxdur.
- **Blur**: telefonda söndürülüb (`dom.UiGlassBlur 0`), PC-də 1 modal üçün açıq. Telefonda şüşə görünüşünü doldurma + parıltı + kənar verir.
- **Hərəkət** (`DominoUiMotion.h/.cpp`): panel açılışı (solma + qalxma + yüngül böyümə, 220 ms), bağlanma (140 ms), siyahılarda növbəli gəliş (25 ms addım, maks. 6), bütün düymələrdə basma miqyası 0.96, coin sayğacı, "OYNA" kartında 7.5 s-də bir işıq keçidi, menyu arxasında çox yavaş isti işıq ləkələri. `dom.UiReduceMotion 1` hamısını söndürür.
- **UiKit v2** (`DominoUiKit.h/.cpp`): `MakeGlass`, `MakeListRow`, `MakeTileCard`, `StyleTile`, `MakeSectionLabel`; kartlar, ikon düymələri, seqment sekmələri şüşəyə keçdi. Köhnə helper-lər (`Button`, `Panel`, `GlassPanel`, `RaisedGlassButton`, `Input`…) də şüşə çəkir — köhnə kodlu ekranlar avtomatik dəyişdi.
- **Tapılıb düzəldilən köhnə xəta**: chip/pill-lər (`RadiusChip = 999`) heç vaxt çəkilmirdi — lobbidəki "2/4 oturub", Komanda A/B chip-ləri fonsuz görünürdü. Yeni `PillBrush()` (yarım-hündürlük künc) ilə düzəldi.

### Ekranlar
| Ekran | Kim | Nə dəyişdi |
|---|---|---|
| Ana menyu, menyu panelləri, ayarlar, oyun növləri, kompüter səviyyələri | Opus | şüşə plitələr + ikon diskləri, qızılı "OYNA" + işıq keçidi, isti fon işığı, modal `InfoPanel` güclü şüşə, dərin scrim, açılışda kartların növbəli gəlişi, bölmə başlıqları nanə rəngində, dil seçimi nanə |
| Mağaza | Codex (+Opus düzəlişləri) | 3 sekmə (Mağaza / Əşyalarım / Hədiyyələr; Gələn/Göndərilən içəridə), coin chip-i, kateqoriyalar bir sıra chip, kartlar şüşə şəbəkə (landşaft 3 sütun, portret 1 sütun), geyinilmiş kart nanə kənar + "Geyinilib" |
| Hesab / profil / giriş | Codex | 17 hex rəng tokenə, şüşə modallar, inputlar şüşə, blur telefonda 0 (forma gizlənmir) |
| Dostlar, dəvət banneri | Codex | şüşə siyahı sətirləri, banner nanə kənarla gəlir |
| Turnirlər, bracket | Codex | şüşə kartlar, status chip-ləri, öz matçın nanə kənar |
| Mükafat pəncərəsi, preview | Codex | qızılı kənarlı şüşə, coin sayğacı |
| Təlim, tez reaksiyalar, bağlantı statusu, masa oyun növü HUD-u | Gemini | şüşə panellər, tokenlər, açılış animasiyası |
| Masa HUD-u, lobbi, əl/matç sonu (1-ci keçiddən) | — | yalnız tokenlər vasitəsilə şüşəyə keçdi |

### İkinci rəy (planlaşdırmada)
- Gemini (vizual): şəffaflığı artır (blur olmadan kontrast pozulurdu), isti kənarlar, yumşaq parıltı, `OnGold`/`Success` tokenləri, yuxarıdan scrim, 3 sekmə — **qəbul edildi**. 6 plitəni alt dock-a yığmaq — **təxirə salındı** (layout testlərini çox pozardı, növbəti keçidə).
- Codex (texniki): `UBorder` alt sinfi işləyir, `ExitPanel` yarıda kəsiləndə paneli bağlamamalıdır, blur `AuthScroll`-un valideynidir — **hamısı nəzərə alındı**.

## 2. Testlər (dürüst nəticə)
- **Build**: `DominonlineEditor Win64 Development` — uğurlu (`build5.log`, `build6.log`). İlk build-lərdə 3 kompilyasiya xətası çıxdı (Codex: `Slot` adı gizlədir; Opus: namespace, `TestNear`) — düzəldildi.
- **Yeni testlər** (hamısı keçir): `Dominonline.UI.Glass.Contrast`, `.Glass.Border`, `.Glass.NoLegacyHex`, `Dominonline.UI.Motion.Tween`.
- **Bütün `Dominonline.*` (rendered)**: 283 keçdi / 31 düşdü (`tests_rendered.log`). Düşənlərdən **2-si bu keçidə aid idi və düzəldildi**: mağaza kateqoriyaları indi bir sıradır (test gözləntisi yeniləndi), dostlar başlığında mətn sətrə keçmirdi (UiKit düzəldi).
- **Düzəlişlərdən sonra UI dəstləri**: `tests_final2.log` — 73 keçdi, 7 düşdü (hamısı `Live`/`Manual`, hesab giriş məlumatı tələb edir). `UiPass2Final` (ilk yarı): 56 keçdi; Account, AndroidHotfix (menyu layout 720×1280 və 1280×720 daxil), CafeV2, Daily, FriendRooms unit hamısı keçdi.
- **Qalan düşənlər bu keçiddən əvvəl də düşürdü** (köhnə log-larla yoxlandı):
  - `Live.*` / `Manual.*` (≈14) — test hesabı lazımdır.
  - `AutonomousPerfection.Phase1.GuestModeSafety` — Wave 6-dan bəri (qonaq dost otaqları açıldı, test köhnə mətni gözləyir). `Master10_2.Localization.LiveSwitch` ("Keç" vs "Pas et") — Wave 6-dan bəri.
  - `FriendRooms.Visual.Menu` — 19 və 23 noyabr log-larında da timeout.
  - `ClassicRenderedRuntime`, `Palette.Visual.Runtime` (4 personaj / kamera bucağı), xüsusi bayraq tələb edən render fixture-ləri (`-Master100Visual`, `-FeatureLevelES31` və s.) — UI ilə əlaqəsiz.
- Qeyd: bir test qaçışı kompüterdə yaddaş (paging file) bitdiyi üçün yarıda dayandı — kod xətası deyil; qalan hissə ayrıca qaçırıldı.

## 3. Ekran görüntüləri
`screens/` qovluğunda 16 ekran × 3 ölçü (1280, 360, 720 en): MainMenu, PlayModes, Settings, Shop, ShopDisabled, InventoryEquipped, Profile, ProfileDetails, ProfilePassword, Friends, Tournament, TournamentBracket, Notifications, OnlineLobby, TableHud, TableHudPass. Bunlar avtomatik testin UMG render-ləridir — **3D kafe arxa fonu yoxdur** (tünd fon üzərində), ona görə şüşənin şəffaflığı burada tam görünmür. Ən yaxşı nümunələr: `MainMenu-1280.png`, `Shop-1280.png`, `Shop-720.png`, `OnlineLobby-1280.png`.

Standalone/PIE oyun ekran görüntüsü çəkilmədi: kompüterdə yaddaş azdır (test qaçışı bir dəfə yaddaş bitdiyi üçün dayandı), 3D xəritə ilə ikinci editor açmaq riskli idi.

## 4. Yoxlanmayanlar / növbəti keçid
- **Telefonda yoxlanmayıb** (APK qurulmadı — qayda üzrə). Şüşə görünüşü real 3D kafe üzərində yalnız telefonda/PIE-də tam görünəcək.
- Ana menyunun 6 plitəsini alt dock-a çevirmək (Gemini təklifi).
- Bəzi köhnə böyük hərfli yazılar qalır: menyu panel başlıqları ("AYARLAR"), turnir filtrləri ("YAXINLAŞAN"). Bunlar mətn kataloqundadır; dəyişmək testlərə toxunur — növbəti keçid.
- Gündəlik / Nailiyyətlər panelləri yalnız köhnə helper-lər vasitəsilə şüşəyə keçib, ayrıca yenidən qurulmayıb.
- Kiçik görünüş qüsurları: mağazada "Geyinilib" chip-i kart enində uzanır; portret mağazada coin chip-i iki sətrə keçir; turnir kartlarının mətnləri sıxdır.
- Köhnə, bu keçidə aid olmayan testlər: `GuestModeSafety` və `LiveSwitch` gözləntiləri Wave 6 mətnlərinə uyğunlaşdırılmalıdır.

## 5. Sənin qərarın lazım olanlar
- **Commit**: bütün dəyişikliklər commit edilməyib. Yoxlayıb bəyənsən, commit et (və ya mənə de).
- Telefonda baxmaq üçün Shipping APK qurulmasını istəyirsənsə, de — qayda üzrə özüm qurmadım.

Etmədiklərim (qadağalar): git commit/push, supabase db push, deploy, R2 upload, Play Console, APK/AAB, böyük asset silmə. `dom.AvatarTest` toxunulmayıb (0).
