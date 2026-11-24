# Codex tapşırıqları — UI 2-ci keçid "Şüşə çayxana" (2026-11-24)

Plan: `Docs/UI-Redesign-2026-11-24/UI_PASS2_PLAN.md`. Rəylər: `RESULT_GEMINI_REVIEW.md`, `RESULT_CODEX_REVIEW.md` (sənin öz rəyin) — qərarlar aşağıdadır.
Commit etmə. Build/UBT işlətmə (sandbox-da işləmir) — Opus build edib test edəcək. Nəticəni `Docs/UI-Redesign-2026-11-24/RESULT_CODEX.md`-yə yaz.

## Hazır API (Opus yazıb, DƏYİŞMƏ)
- `Source/Dominonline/DominoPresentationStyle.h` — tokenlər v2: `GlassFill`, `GlassFillStrong`, `GlassRaised`, `GlassHover`, `GlassPressed`, `Mint`, `Success`, `SuccessFill`, `Gold`, `GoldDeep`, `GoldGlow`, `OnGold`, `TextMain`, `TextDim`, `TextOff`, `Danger`, `DangerText`, `Hairline`, `HairlineStrong`, `ScrimInk`, `TypeSize(ETypeRole, bPortrait)`, `Space*`, `Radius*`. Köhnə helper-lər (`GlassPanel`, `Panel`, `Button`, `RaisedGlassButton`, `Input`…) artıq şüşə çəkir.
- `Source/Dominonline/DominoUiKit.h` — `DominoUi::MakeGlass(Tree, EDominoGlassKind::{Panel,Strong,Raised,Hero,Pill})` (UBorder alt sinfi, içinə content qoy), `MakeCard`, `MakeButton(Kind: Primary/Secondary/Ghost/Danger)`, `StyleButton`, `MakeIconButton`, `MakeChip`/`SetChipTone`, `MakeScreenHeader`, `MakeSegmentedTabs`/`SetSegmentedSelection`, `MakeListRow`, `MakeTileCard`, `StyleTile(Button, bSelected)`, `MakeSectionLabel`, `MakeModalScrim`, `Type(Text, Role, bPortrait, Color, bHeading)`.
- `Source/Dominonline/DominoGlass.h` — `UDominoGlassBorder` (`SetGlassKind`, `SetAccentRim`, `SetCornerRadius`, `SetFillOverride`). **Ona `SetBrush` çağırma** (painter-i yeniləmir).
- `Source/Dominonline/DominoUiMotion.h` — `DominoUiMotion::EnterPanel(W, Delay)`, `ExitPanel(W, OnDone)`, `Stagger(Widgets)`, `AttachPress(Button)`, `CountUp(Text, From, To, Format)`.
- Bu faylları redaktə etmə: DominoPresentationStyle.h, DominoUiKit.*, DominoGlass.*, DominoUiMotion.*, DominoStitchBackdrop.*, DominoCafeMenu.cpp, DominoMainMenuWidget.*, DominoClubMenu.cpp, DominoVariantMenu.cpp, DominoTutorialWidget.cpp, DominoQuickReactionWidget.cpp, DominoReconnectStatusWidget.cpp, DominoVariantWidget.cpp, HUD faylları və testlər (`*Test*.cpp`). Lazım olan API yoxdursa, öz faylında lokal helper yaz və RESULT-da qeyd et.

## Sənin faylların (yalnız bunlar)
`DominonlineInventoryWidget.cpp/.h`, `DominonlineAccountWidget.cpp/.h`, `DominonlineSocialWidget.cpp/.h`, `DominonlineTournamentWidget.cpp/.h`, `DominonlineRewardWidget.cpp/.h`, `DominonlineRewardPreviewPanel.cpp/.h`.

## Ümumi qaydalar (hər ekran)
1. **Davranışı pozma**: heç bir məntiq, şəbəkə sorğusu, delegate, düymə hərəkəti, `ForTest` metodu dəyişməsin. Yalnız görünüş və layout.
2. **Widget adlarını (`FName`) və növlərini saxla** — testlər `GetWidgetFromName` ilə `UButton`, `UScrollBox`, `UEditableTextBox`, `UTextBlock` axtarır. Əvvəlcə `Source/Dominonline/*Test*.cpp`-də öz ekranının adlarını tap (`grep -n "GetWidgetFromName"`), onları dəyişmə. Ad saxlanan `UBorder` panelini `UDominoGlassBorder`-ə çevirmək olar (UBorder alt sinfidir, `Cast<UBorder>` işləyir).
3. **Yerli hex rəngləri sil**: `Color(TEXT("…"))`, `FLinearColor(r,g,b,a)` → tokenlər. İstisna: nadirlik (rarity) rəngləri və Google düyməsi — bunları faylın başında bir `namespace` içində adlı sabitlərə çıxar.
4. Əsas panel/modal: `MakeGlass(Strong)`; kartlar: `MakeCard` və ya `MakeGlass(Panel)`; seçilmiş element: mint kənar (`StyleTile(B, true)` və ya `SetAccentRim(Mint)`), **mavi və ya qızılı seçim çərçivəsi yox**. Qızılı yalnız əsas hərəkət ("Al", "Daxil ol", "Qoşul", "Götür") və coin üçün.
5. Başlıq: `MakeScreenHeader` (geri oxu solda, H1 cümlə hərfi ilə: "Mağaza", "MAĞAZA" yox). Böyük hərf yalnız `MakeSectionLabel` kicker-lərində.
6. Hərəkət: ekran/modal açılanda kök panelə `DominoUiMotion::EnterPanel`; siyahı/şəbəkə ilk dəfə dolanda `Stagger` (**hər Refresh-də yox** — yalnız ekran açılışında və ya sekme dəyişəndə). Bütün `UButton`-lara `AttachPress` (MakeButton/MakeListRow/MakeTileCard bunu özü edir).
7. Scroll içində kartların kölgəsi kəsilməsin: scroll content-ə ən azı 6–8 vahid daxili padding ver.
8. Portret (720 eni) və landşaft (1280×720) hər ikisi işləməlidir; mətn düymədən daşmamalıdır (AutoWrap, WrapTextAt).

## Ekranlar üzrə
### A. Mağaza — `DominonlineInventoryWidget.cpp` (ən vacib)
- Üst sekmələr **3**: "Mağaza", "Əşyalarım", "Hədiyyələr" (`MakeSegmentedTabs`). "Gələn/Göndərilən" yalnız "Hədiyyələr" içində iki chip/alt-sekmə. Mövcud düymə adları (məs. tab düymələri) testlərdə varsa saxla — lazım olsa köhnə düyməni gizli saxlama, adı yeni seqment düyməsinə ver.
- Balans sətri: sağda qızılı coin chip-i (`MakeChip(..., EChipTone::Gold)`), səviyyə/XP solda `TextDim`.
- Kateqoriyalar (Ad, Masa, İçki, Çərəz, Xüsusi): bir sıra chip-düymə (üfüqi `UScrollBox`), seçilən mint.
- Əşyalar: şüşə kartlar şəbəkəsi — portret 2 sütun, landşaft 3 sütun (`UUniformGridPanel` və ya `UWrapBox`). Kartda: önizləmə/ikon, ad (H2), nadirlik chip-i, qiymət sətri, "Al" (Primary) + "Hədiyyə" (kompakt ikon düymə, `EDominoPresentationGlyph::Plus` və ya Bag, tooltip "Hədiyyə"). Seçilmiş/geyinilmiş kart mint kənar + "Geyinilib" `Success` chip.
- "YENİLƏ" → başlığın sağında ikon düymə (Ghost) və ya kiçik ghost düymə.
### B. Hesab/Profil/Giriş — `DominonlineAccountWidget.cpp`
- Bütün 21 hex rəngi tokenlərə. Öz `AuthBackgroundBlur`-u: **kontenti gizlətmə** (blur `AuthScroll`-un valideynidir). Blur-u saxla, amma `DominoPresentationStyle::IsGlassBlurEnabled()` false olanda blur gücünü 0 et (`SetBlurStrength(0)`) və arxasına `GlassFillStrong` fallback brush qoy; content görünən qalsın.
- Formalar `MakeGlass(Strong)` modal, inputlar `Input()` (artıq şüşə), əsas düymə Primary, "Google ilə" düyməsi öz brend rəngi ilə (sabit adla).
- Profil: avatar + ad + səviyyə başlıq kartı, statistik sətirlər `MakeListRow` (chevron-suz) və ya chip-lər.
### C. Dostlar — `DominonlineSocialWidget.cpp`
- Siyahı sətirləri `MakeListRow` üslubunda (avatar/ikon, ad, status `TextDim`, sağda düymələr), dəvət banneri `MakeGlass(Raised)` + mint kənar, `EnterPanel` ilə gəlir.
### D. Turnirlər — `DominonlineTournamentWidget.cpp`
- Siyahı kartları şüşə, status chip-ləri (`Gold` aktiv, `Neutral` gözləmədə, `Success` qeydiyyatlı), bracket xanaları `MakeGlass(Raised)`, admin formaları inputlar `Input()`. Refresh zamanı input mətni itməsin (mövcud davranış).
### E. Mükafat — `DominonlineRewardWidget.cpp`, `DominonlineRewardPreviewPanel.cpp`
- Kart `MakeGlass(Strong)` + qızılı `SetAccentRim(GoldGlow, 1.5)`; coin məbləği `CountUp`; açılışda `EnterPanel`.

## RESULT_CODEX.md
Hər fayl üçün: nə dəyişdi, saxlanan widget adları, silinən hex sayı, risklər, Opus-un build-də baxmalı olduğu yerlər. Kompilyasiya edə bilmədiyin üçün include-ları diqqətlə yoxla (`#include "DominoUiKit.h"`, `"DominoGlass.h"`, `"DominoUiMotion.h"`, komponent başlıqları).
