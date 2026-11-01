# Phase 8A — Domino 101 qaydaları və hesab

**Status:** RULE AUDIT IMPLEMENTED · COMPILED · TARGETED TESTS PASS

## Yoxlanılan hissələr

Mövcud oyun qaydaları yenidən qurulmayıb: paylama, başlanğıc double, legal placement və iki board ucu, PASS, boş əl ilə qələbə, blocked hand, komanda hesabı, score carry, tie/carry, timeout, 101 hədəfi, match finalization və extension vote. `DominoGameFlow`, `DominoHand`, `DominoSet` automation-ları bu contract-ları örtür.

## Tapıntı və düzəliş

Tarixi TypeScript/C++ fərqi yoxlanıb. Active tie-carry zamanı timeout selector əvvəllər ilk legal gedişi götürə, authoritative immediate-lock gate onu rədd edə və həmin timeout üçün alternativ gedişi axtarmaya bilərdi. Contract-a görə lock etməyən legal seçim varsa, lock gedişi qadağandır. `FDominoTieCarryState` qəbul edən selector əlavə olunub, GameMode timeout-da onu çağırır, differential harness parity regression-i yoxlayır.

`DominoAutoMoveRules` və `DominoGameMode` authoritative gate-i saxlayır; offline/bot seçimləri qayda səlahiyyətinə çevrilmir.

## Sübut

- `Dominonline.DominoAutoMove`: 1/1 PASS — carry olan timeout seçimində lock gedişi filter edilir.
- `Dominonline.DominoGameFlow`: 1/1 PASS.
- `Dominonline.DominoHand`: 3/3 PASS.
- `Dominonline.DominoSet`: 3/3 PASS.
- Backend/native differential parity regression daxilində 1,512 placement ssenarisi və timeout/pass/opening/scoring müqayisəsi: PASS.

Unreal headless geniş suite ayrıca `HandEnd.Visual.Panel` access violation ilə dayandığı üçün həmin test bu keçən targeted nəticələrə əlavə edilməyib.
