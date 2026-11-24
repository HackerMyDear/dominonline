# Gemini tapşırıqları — UI 2-ci keçid (2026-11-24)

Shell işlətmə, subagent yaratma. Faylları yalnız fayl oxuyucu ilə oxu, yalnız aşağıdakı **4 faylı** redaktə et. Başqa heç bir faylı dəyişmə (testləri də yox). Commit etmə.

Oxu (yalnız oxumaq üçün): `Docs/UI-Redesign-2026-11-24/UI_PASS2_PLAN.md`, `Docs/UI-Redesign-2026-11-24/CODEX_TASKS.md` (bölmə "Ümumi qaydalar" sənə də aiddir), `Source/Dominonline/DominoPresentationStyle.h`, `Source/Dominonline/DominoUiKit.h`, `Source/Dominonline/DominoGlass.h`, `Source/Dominonline/DominoUiMotion.h`.

## Sənin faylların
1. `Source/Dominonline/DominoTutorialWidget.cpp` — təlim overlay: 3 hex rəngi tokenlərə; ipucu balonu `DominoUi::MakeGlass(Tree, EDominoGlassKind::Strong)`; addım dəyişəndə balona `DominoUiMotion::EnterPanel`.
2. `Source/Dominonline/DominoQuickReactionWidget.cpp` — tez reaksiyalar: düymələr `DominoUi::StyleTile` + `DominoUiMotion::AttachPress`; panel `MakeGlass(Pill)` və ya `MakeGlass(Raised)`; açılışda `Stagger`; hex rəngləri tokenlərə.
3. `Source/Dominonline/DominoReconnectStatusWidget.cpp` — 2 hex rəngi tokenlərə, status pill-i `MakeGlass(Pill)`, görünəndə `EnterPanel`.
4. `Source/Dominonline/DominoVariantWidget.cpp` — masada oyun növü seçimi: kartlar `StyleTile` (seçilmiş: `StyleTile(B, true)`), başlıq `MakeScreenHeader` və ya `Type(..., ETypeRole::H1 ...)`, açılışda `Stagger`.

## Qaydalar
- Davranışı, delegate-ləri, widget adlarını (`FName`) və `ForTest` metodlarını dəyişmə ("pozma").
- `UDominoGlassBorder`-ə `SetBrush` çağırma.
- Include əlavə et: `#include "DominoUiKit.h"` (o, DominoGlass.h və DominoUiMotion.h-ı da daxil edir).
- Kod UE 5.8 C++-dır, sən kompilyasiya edə bilmirsən — API-ni başlıqlardan dəqiq oxu, uydurma funksiya yazma.
- Bitəndə qısa hesabatı cavab mətnində ver (hər fayl: nə dəyişdi), Azərbaycan dilində.
