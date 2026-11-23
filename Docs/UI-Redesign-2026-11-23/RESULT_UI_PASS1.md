# UI yenilənməsi — 1-ci keçid nəticəsi (2026-11-23)

Plan: [UI_REDESIGN_PLAN.md](UI_REDESIGN_PLAN.md). Commit edilməyib.

## Edilənlər
- **Tokenlər** (`DominoPresentationStyle.h`): Gold, Surface, SurfaceRaised, Felt, Hairline, TeamAColor/TeamBColor, Danger, TextMain/Dim/Off, `TypeSize`, boşluq və radius sabitləri. Köhnə helper-lər (GlassPanel, HudPanel, Button, RaisedGlassButton, RewardCard…) yeni palitra ilə çəkilir — bütün köhnə ekranlar avtomatik yenilənir.
- **Komponentlər** (`DominoUiKit.h/.cpp`): MakeCard, StyleButton/MakeButton, MakeIconButton, MakeChip, MakeScreenHeader, MakeSegmentedTabs, MakeModalScrim, `UDominoPlayerBadge` (avatar, komanda halqası, taymer qövsü, hazır/boş işarəsi). Yeni glyph-lər: Menu, Back, Plus, Check, Copy, Close, Chevron.
- **Masa HUD-u** (`DominoCafeHUD.cpp`): "Biz X : Y Onlar" hesab pill-i, qısa set sətri, 3 dairəvi ikon (görünüş, səs, menyu), oyunçu badge-ləri taymer halqası ilə, yüngül əl rafı, Pas qızılı əsas düymə, portret toqquşması düzəldi, uzun mətnlər sətrə keçir.
- **Onlayn otaq** (`DominoSeatLobbyWidget.cpp`): HUD arxada gizlənir, başlıq + say chip-i, masa ətrafında badge-lər, Komanda A/B rəngli, yerlər 1-dən, sabit alt düymələr, söndürülmüş "Hazıram"-ın səbəbi.
- **Əl sonu**: tünd fon, tam enli "Növbəti əl", Ətraflı/Təkrar ikinci sırada, portretdə 96.
- **Matç sonu**: 0.88 tünd scrim, qələbədə qızılı çərçivə + konfeti, kubok bir dəfə animasiya, irəliləyiş chip-i, portretdə 96.
- **Mükafat pəncərəsi**: kompakt kart, əlçatmaz reklam düyməsi göstərilmir, "Bağla" ghost.
- **Ana menyu**: tam ekran fon (geniş telefonda qaranlıq düzbucaqlı yoxdur), rejim kartları ikon + başlıq + izah, "· Tezliklə" kart içində sığır.
- **Testlər**: HUD/menyu test gözləntiləri yeniləndi; `TableHud`, `TableHudPass` render fixture-ləri. 34/34 UI testi keçdi (UiRedesign5).

## Qalanlar
- Mərhələ 3: Mağaza, Ayarlar, Turnir, Hesab, Bildirişlər, Dostlar ekranları yeni komponentlərlə.
- Mərhələ 4: animasiyalar (panel keçidləri, coin count-up), ikon dəsti genişlənməsi.
- Telefonda (APK) yoxlama.

## 2-ci keçid (eyni gün)
- Menyu panelləri (Ayarlar, Dostlar, Oyun növləri və s.): "GERİ" qutusu yerinə başlığın solunda dairəvi geri oxu, sakit fil sümüyü başlıq, ayarlar sətirləri sola düzlənmiş siyahı kimi, oyun növləri kartlarından boş ikon zolağı götürüldü.
- Mağaza: başlıq "Mağaza", geri oxu solda, "YENİLƏ" sakit ghost düymə, balans sətri sakit rəngdə.
- Turnirlər və Hesab: eyni başlıq/geri oxu sistemi.
- Testlər: 87 keçdi; 11 "Live/Manual" testi yalnız xüsusi hesab fixture-ləri tələb etdiyi üçün düşür (dizaynla əlaqəsi yoxdur).
- Qalan: telefonda (Shipping APK) yoxlama; mağaza kartlarının şəbəkə düzülüşü və əlavə animasiyalar sonrakı mərhələyə qaldı.
