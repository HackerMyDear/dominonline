# Codex UI tapşırıqları (UI yenilənməsi, 2026-11-23)

Əsas sənəd: `Docs/UI-Redesign-2026-11-23/UI_REDESIGN_PLAN.md` (bölmə 3–6). Telefon şəkilləri: `Docs/UI-Redesign-2026-11-23/phone/*.jpg` (landşaft, telefonda əsas rejim). Render-lər: `Saved/StitchUI/Screens/*-720.png`.

## Ümumi qaydalar (hər run üçün)

- **ETMƏ:** commit, push, deploy, APK, UE build. Build və testləri Opus edir.
- **Toxunma** (başqa iş paralel gedir): `DominoMainMenuWidget.*`, `DominoCafeMenu.cpp`, `DominoPlayerController.*`, `Domino3DPrototype.*`, `DominoVariant*`, `DominoTelemetry.*`, `DominoOnlinePresentation.cpp`, `DominoPremiumMenuTest.cpp`, `DominoTextCatalog.inl`. Yalnız run-da sənə verilən fayllara yaz.
- Yeni oyunçu mətnləri İngiliscə açarla yazılır və Azərbaycanca tərcüməsi **yeni** `Source/Dominonline/DominoTextCatalogUi.inl` faylına əlavə olunur (format `DominoTextCatalogWave4.inl` kimi). Bu faylı `DominoText.cpp`-də `#include "DominoTextCatalogWave4.inl"`-dən sonra include et (bu bir sətir icazəlidir).
- Oyun məntiqini, şəbəkə protokolunu və mövcud public API-ni (funksiya adları, widget adları ki testlər `GetWidgetFromName` ilə tapır) **pozma**. Widget adını dəyişmək lazımdırsa, mövcud testi də uyğunlaşdır və RESULT-da yaz.
- Mövcud testləri pozma. Hər dəyişən davranış üçün test əlavə et/yenilə.
- Kodu oxunaqlı yaz, mövcud stil ilə (UMG widget-lər C++-da `WidgetTree->ConstructWidget` ilə).
- Nəticəni `Docs/UI-Redesign-2026-11-23/RESULT_CODEX_UI.md`-ə öz run başlığı ilə yaz: dəyişən fayllar, nə edildi, nə edilmədi və niyə, Opus-un yoxlamalı olduğu şeylər.

---

## RUN 1 — Dizayn sistemi + screenshot fixture-ləri

**Fayllar:** `DominoPresentationStyle.h`, yeni `DominoUiKit.h` / `DominoUiKit.cpp`, `DominoTileFaceWidget.h/.cpp` (yalnız yeni glyph-lər), yeni `DominoTextCatalogUi.inl`, `DominoText.cpp` (bir include sətri), `DominoPaletteVisualTest.cpp`, yeni `DominoUiKitTest.cpp`, `tools/validate_stitch_ui.ps1`.

1. **Tokenlər** (`DominoPresentationStyle.h`): plan bölmə 3-dəki rəng cədvəlini əlavə et (`BgDeep`, `Surface`, `SurfaceRaised`, `Walnut`, `Felt`, `Line`, `Gold`, `GoldDeep`, `OnGold`, `TeamA`, `TeamB`, `Danger`, `DangerText`, `TextMain`, `TextDim`, `TextOff`), tipoqrafiya şkalası (`namespace Type { Display, H1, H2, Button, Body, Caption }` landşaft və portret dəyərləri ilə, `int32 Size(ERole, bool bPortrait)`), boşluq (`Space8..Space48`), radius (`RadiusChip=999, RadiusButton=12, RadiusCard=16, RadiusModal=20`).
2. **Köhnə helper-lər** (`GlassPanel`, `FrostedPanel`, `HudPanel`, `Panel`, `RewardCard`, `Button`, `RaisedGlassButton`, `DestructiveButton`) imzasını saxla, amma yeni tokenlərlə çək: qeyri-şəffaf/94% tünd səth, `Line` (ağ 10%) çərçivə, qızılı çərçivə yalnız primary-də. Soyuq boz-yaşıl `#304C42`, `#C5D7C0`, `#486E60` getsin. Beləliklə bütün köhnə ekranlar dərhal yeni palitraya keçir.
3. **Komponentlər** (`DominoUiKit.h/.cpp`, `namespace DominoUi`): WidgetTree-yə widget quran funksiyalar:
   - `MakeCard(Tree, Variant{Normal, Selected, Hero})` → kölgə qatı (0/4 px, qara 40%) + səth + üst 1 px işıq xətti (`#FFE79E` 15%) olan `UBorder` (overlay ilə).
   - `MakePrimaryButton`, `MakeSecondaryButton`, `MakeGhostButton`, `MakeDangerButton` (caption, ölçü rolu) — primary qızılı qradiyent təsiri (iki ton: üst `Gold`, alt `GoldDeep`, ya da yumşaq glow border).
   - `MakeIconButton(Tree, Glyph, Diameter, AccessibleName)` — dairəvi.
   - `MakeChip(Tree, Text, Tone{Neutral, Gold, TeamA, TeamB, Danger, Felt})` və `MakePill`.
   - `MakeScreenHeader(Tree, Title, bShowBack, OptionalRightWidget)` — sol geri ox ikonu, mərkəzdə H1.
   - `MakeSegmentedTabs(Tree, Labels)`.
   - `UDominoPlayerBadge` (UUserWidget və ya UWidget): avatar dairəsi (portret teksturu `/Game/UI/V2/Portraits/T_V2_Seat%d` və ya glyph), ad, alt sətir (məs. "7 daş"), komanda rəngli halqa, `SetTurnProgress(float 0..1, bool bUrgent)` ilə geri sayan halqa (Slate `OnPaint` ilə qövs çək), `SetReady(bool)` ✓ nişanı, `SetEmpty()` "+" vəziyyəti.
   - `MakeModalScrim(Tree)` — tam ekran `BgDeep` 70%.
   - Hamısı mobil toxunma ölçülərinə uyğun (landşaft min 56, portret min 96).
4. **Glyph-lər** (`EDominoPresentationGlyph`): `Menu` (☰), `Back` (‹), `Plus`, `Check`, `Copy`, `Close`, `Chevron` (›) əlavə et, mövcud stroke stilində.
5. **Test** `DominoUiKitTest.cpp` (`Dominonline.UiKit.*`): hər komponent qurulur, minimum ölçülər, PlayerBadge halqa vəziyyətləri, mətnlər daşmır.
6. **Screenshot fixture-ləri** (`DominoPaletteVisualTest.cpp`, mövcud `Capture` köməkçisi ilə, `Saved/StitchUI/Screens/`): əlavə et
   - `TableHud` — cafe HUD oyun ortasında (4 oyunçu, növbə yerli oyunçuda, 7 daş, hesab 42:18). Cafe layout yalnız map adında `V2` olanda qurulur — test üçün ən az müdaxilə ilə cafe layout-u məcbur etməyin yolunu tap (məs. test-only setter) və RESULT-da yaz.
   - `TableHudPass` — pas lazım olan vəziyyət.
   - `HandEnd`, `MatchEndWin`, `MatchEndLoss` (mükafatla), `OnlineLobby` (artıq var, saxla).
   - Lazım olsa `validate_stitch_ui.ps1` filtrinə yeni testləri əlavə et.

---

## RUN 2 — Masa HUD-u və onlayn otaq

**Fayllar:** `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget.h/.cpp`, `DominoSeatLobbyWidget.cpp`, `DominoTextCatalogUi.inl`, uyğun testlər (`DominoCafeProductTest.cpp`, `DominoAndroidHotfixVisualTest.cpp`, `DominoPrototypeHUDTest.cpp`, `DominoLobbyTest.cpp` — yalnız gözləntilər dəyişdikdə).

Plan bölmə 5.3 və 5.6-ya görə, landşaft əsasdır, portret də işləməlidir:

- **Hesab pill** (yuxarı mərkəz): `Biz 42 : 18 Onlar` (TeamA/TeamB rəngi), altında set nöqtələri `●●○` + `101`. Venue adı və "1-ə qədər / 101 xal" texniki sətri getsin (venue adını istəsən kiçik caption kimi saxla). "KOMANDAN" yazısı itsin.
- **Oyunçular:** 3 `UDominoPlayerBadge` (Sol, Ortaq, Sağ) indiki seat panellərin yerində; növbəsi olanda taymer halqası (`ServerTimerEndTime`-dan), son 5 s qırmızı. Yerli oyunçu üçün badge yoxdur, növbə yerli oyunçudadırsa əl rafının üstündə qızılı "Sizin növbəniz" chip-i.
- **Sol üst 5 sətirlik status paneli** (`CafeTurn`) ləğv: məlumat qısa pill mesajına (masanın üstü, 2 s), açıq uclar və 13-xal ("Xəyali xal") kiçik chip-lərə çevrilir. Mövcud mətn widget-ləri testlər üçün lazım olarsa gizli saxla.
- **Sağ üst:** "Masa/Menyu/Səs" yerinə bir `IconButton(Menu)`; görünüş və səs oyun menyusunun içində (indiki `BuildInGameSettings`).
- **"LOOK AROUND" paneli:** başlıq silinir, 3 kiçik dairəvi ikon düyməsi qalır, daha az yer tutur.
- **Əl rafı:** "ƏLİNİZDƏ / 7 DAŞ" başlığı gizlənir, fon nazik və daha şəffaf; oynanmayan daşlar tündləşdirilmiş (mövcud davranış varsa gücləndir).
- **Pas:** yalnız pas lazım olanda, qızılı primary, rafın sağında; alt uzun təlimat cümləsi yalnız ilk pasda (və ya təlim rejimində) görünür.
- **Əl nəticəsi banneri** (`CafeResult`) yeni Chip/Card stilində.
- **Portret:** `CafeActions` ↔ `CafeTurn` toqquşması (`DominoCafeHUD.cpp:673-676`) aradan qalxsın, `BoardTextBlock` portretdə itməsin (`:698`), oyun menyusu portretdə tək sütun (`:691, :750`).
- **Onlayn otaq** (`BuildSeatSelectionLobby`, `DominoSeatLobbyWidget.cpp`):
  - lobbi açıq olanda HUD-un hesab, menyu, əl rafı, oyunçu badge-ləri gizlənsin;
  - üst: `ScreenHeader` stilində "Dörd nəfərlik otaq" + otaq kodu chip-i (kopyalama ikonu) + `2/4 oturub · 1/4 hazır` chip; çıxış ikonu;
  - mərkəz: 4 `UDominoPlayerBadge` masanın 4 tərəfində (boş: "+ Otur", dolu: ad + ✓ hazır), Komanda A (yer 1 və 3) qızılı, Komanda B (yer 2 və 4) firuzə; ekranda nömrələr 1-dən; "KOMANDA 0: 0+2" mətni getsin;
  - alt sabit sahə: `Hazıram` primary (söndürülübsə altında səbəb, məs. "Dörd oyunçu lazımdır"), `Dəvət et` ikon düyməsi, `Yerdən qalx` və `Otaqdan çıx` ghost;
  - gizlədilən düymələrin `USizeBox` valideynləri də gizlənsin (`DominoSeatLobbyWidget.cpp:67-68, 104-109, 171`), scroll göstəricisi görünsün.

---

## RUN 3 — Əl sonu və vahid matç sonu

**Fayllar:** `DominoHandEndWidget.h/.cpp`, `DominoMatchEndWidget.h/.cpp`, `DominonlineRewardWidget.h/.cpp`, `DominoTextCatalogUi.inl` (RUN 2 ilə eyni vaxtda gedirsə, öz mətnlərini **`DominoTextCatalogUiResults.inl`** adlı ayrıca fayla yaz və `DominoText.cpp`-də include et), uyğun testlər (`DominoHandEndTest.cpp`, `DominoAdsWidgetTest.cpp`, reward testləri).

Plan bölmə 5.4 və 5.5:

- **Əl sonu:** kompakt modal: nəticə başlığı + bir sətir səbəb → iri `+34 xal` (count-up 600 ms) → iki komandanın `X / 101` zolağı → "Növbəti əl: …" → tam enli **Növbəti əl** primary; altında kiçik `Təfərrüatlar` (açılıb-yığılır, mətn sətirə keçə bilsin) və `Təkrar`. Düymələr portretdə 96.
- **Matç sonu — bir pəncərə:**
  - tam ekran scrim, arxadakı HUD (hesab, "MATÇ BİTDİ / Yekun netice" paneli, "SİZİN KOMANDA QAZANDI" banneri, əl rafı) gizlənir — bunun üçün HUD-da public metod lazımdırsa, `DominoPrototypeHUDWidget.h`-a yalnız bir metod əlavə et və RESULT-da qeyd et (RUN 2 ilə konflikt olmasın deyə kiçik saxla);
  - kubok (bir dəfə animasiya) → Qələbə!/Məğlubiyyət → iri set hesabı → son set xalı → mükafat sırası: Coin və XP kartları count-up, XP zolağı dolur, yeni səviyyə qızılı chip;
  - düymələr: Növbəti səviyyə / Yenidən oyna (primary), Ana menyu (secondary). Reklamla ikiqat mükafat yalnız əlçatan olanda kiçik secondary düymə; "ƏLÇATAN DEYİL" heç vaxt göstərilmir;
  - indiki ayrıca "Matç nəticəsi" mükafat pəncərəsi (`DominonlineRewardWidget`, "Normal mükafatı al" + "Bağla") bu pəncərəyə inteqrasiya olunur: mükafat avtomatik claim olunur (server mükafat axınını, idempotentliyi və reklam SSV axınını **dəyişmə**, yalnız təqdimatı birləşdir). Bu riskli görünürsə, RewardWidget-i saxla amma eyni vizual karta çevir və arxa HUD-u gizlət; seçimini RESULT-da izah et.
  - Məğlubiyyətdə sakit tünd, qələbədə qızılı parıltı + sadə konfeti (Slate `OnPaint` ilə hissəciklər, 1.5 s).
