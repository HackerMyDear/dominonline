# Phase 8B — Offline bot sistemi

**Status:** ENGINE IMPLEMENTED · COMPILED · DECISION TESTED · FULL ROUND NOT VERIFIED

## Dizayn və səlahiyyət

`FDominoOfflineBotRules` presentation-dan ayrılmış seeded qərar mühərrikidir. Easy legal gedişlər arasında seeded seçim edir; Medium pip yükü, çeviklik, komanda/turn kontekstini qiymətləndirir; Hard öz əlini, açıq board uçlarını və rəqiblərin public əl saylarını istifadə edən bounded heuristikadır. API rəqibin gizli hand-ini qəbul etmir; maksimum 56 domino kandidatı üzərində hesablayır. Legal gediş yoxdursa PASS qərarı verir; son qanunilik yenə GameMode/validator-dadır.

`VS Computer` ilə yaradılmış intentional bot seat-lər bot qərarına gedir; ayrılmış/disconnect olmuş insan seat-lər bot sayılmır. Botlar offline GameMode-dadır, live WebSocket/Cloudflare-a inteqrasiya edilməyib. Varsayılan profil Medium, authority-gated setter ilə profil dəyişir; hazırda çətinlik seçimi UI-si yoxdur.

## Sübut və boşluqlar

- `Dominonline.OfflineBot.DecisionRules`: 1/1 PASS (seed determinism, legality, no-move/PASS, double/team signal, hidden-information input boundary və bounded choice).
- `Dominonline.DominoVsComputer`: 1/1 PASS; offline bot action integration.
- Editor build COMPILED PASS.
- Complete offline practice round: NOT VERIFIED. Hazırkı VS Computer testi tam round-u sona çatdırmır.
- Hard çətinlik public pass-history siqnalından istifadə etmir: backend v1 event/view model seat üzrə pass-history vermir. Uydurma backend field əlavə olunmayıb.
- CPU budget real cihazda profillənməyib; bounded candidate count source property-dir, ölçülmüş millisecond nəticəsi deyil.
