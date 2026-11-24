Tapşırıqdakı 4 fayl yeniləndi (shell və subagent işlədilmədi, başqa fayllara toxunulmadı):

1. **[DominoTutorialWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoTutorialWidget.cpp)**
   - `#include "DominoUiKit.h"` əlavə edildi.
   - 3 yerli rəng (`Dimmer`, `TableArea`, əl daşı çərçivəsi) tokenlərə keçirildi (`DominoUi::MakeModalScrim`, `Felt`, `Hairline`, `Gold`).
   - Əsas ipucu kartı (`TutorialCard`) `DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong, TEXT("TutorialCard"))`, masa sahəsi (`TutorialTableArea`) `MakeGlass(Panel)` + `SetFillOverride(Felt)` ilə əvəz edildi (`SetBrush` çağırılmır).
   - Düymələrə `DominoUi::StyleButton` (`Secondary`/`Primary`) və `DominoUiMotion::AttachPress` əlavə edildi; primary düymə mətni `OnGold` edildi; mətn rolları `DominoUi::Type` ilə tətbiq olundu.
   - `RefreshStepUI()` sonunda `TutorialCard` üçün `DominoUiMotion::EnterPanel` çağırılır. Bütün widget adları saxlanıldı.

2. **[DominoQuickReactionWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoQuickReactionWidget.cpp)**
   - `#include "DominoUiKit.h"` əlavə edildi.
   - `MakeButton` daxilində düymələr `DominoUi::StyleTile(Button, false)` + `DominoUiMotion::AttachPress(Button)` və `TextMain` tokeninə keçirildi; `Entry` dairəvi şüşə + `Mint` vurğu üslubuna, `GiftTargets` hover rəngi `GlassSheen` tokeninə keçirildi.
   - `SocialReactionPanel` və `SocialGiftPanel` `DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Raised, ...)` ilə əvəz edildi.
   - `Act()` daxilində reaksiya və hədiyyə panelləri açılarkən `DominoUiMotion::EnterPanel` və düymələrə `DominoUiMotion::Stagger` tətbiq olundu.

3. **[DominoReconnectStatusWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoReconnectStatusWidget.cpp)**
   - `#include "DominoUiKit.h"` əlavə edildi.
   - 2 yerli `FLinearColor` silindi: status pill-i `DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Pill)` (`SetFillOverride(GlassFillStrong)`), mətn rəngi isə `Gold` tokeninə keçirildi.
   - `SetStatus()` daxilində banner gizlidən görünənə keçəndə kök widget-ə `DominoUiMotion::EnterPanel` tətbiq olunur (`HitTestInvisible` saxlanılır).

4. **[DominoVariantWidget.cpp](file:///D:/Games/Unreal%20Projects/Dominonline/Source/Dominonline/DominoVariantWidget.cpp)**
   - Qeyd: bu fayl saf Slate əsaslı masaüstü variant matç HUD-udur (`.h` faylında `TSharedPtr<SButton/STextBlock/SScrollBox>` və `FDominoVariantWidgetTestAccess` var, `.h` dəyişilmədi).
   - `#include "DominoUiKit.h"` əlavə edildi; `Header` və `Footer` `GlassFillStrong`/`RadiusCard`/`Hairline` şüşə panellərinə, `"Sınaq rejimi"` pill nişanına, mətnlər `TypeSize(ETypeRole::...)` və `TextMain`/`TextDim`/`Gold` tokenlərinə keçirildi.
   - Hərəkət düymələrinə şüşə (`NextButton` üçün `Gold`/`OnGold` primary), əl daşlarına isə `StyleTile(B, bSelected)` ekvivalenti Slate üslubu (seçilmiş daşda `Mint` kənar) tətbiq edildi.
   - `BeginMatch()` zamanı `DominoUiMotion::EnterPanel(this)` əlavə edildi.
