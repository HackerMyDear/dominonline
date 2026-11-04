# Visual3D Sprint 3 — A4 və U13

Başlanğıc commit: `1d3bbf6`. Portrait Seated kamera açıq zəncirin dünya AABB-sinə uyğunlaşır və üst/alt HUD sahələrini saxlayır. Mərkəzi Ortaq paneli Sol və Sağ ilə eyni sıradadır (188×54). Kamera ortağın başının panelin arxasında qalmasının qarşısını alır. Üç portrait ölçüdə panel, zəncir və ortağın əlləri son capture-da vizual yoxlanıb.

Dəyişən mənbələr: `DominoViewRig.cpp`, `DominoCafeHUD.cpp` (portrait panel mövqeyi), `DominoVisual3DSprint2Test.cpp`. Landşaft Seated budağı dəyişməyib; 1280×720 zəncirin ekran payı əvvəlki kimi 32,2%-dir. Personaj animasiyası şəkillər arasında fərqlənə bilər.

## Testlər

- Zəncir üçün RED: 1 testdə 8 uğursuz ölçü/istiqamət yoxlaması — [log](Saved/Visual3D_Sprint3/Red-20261101T192925Z-fae9777b2e1c460ab8607dbcc210ca5b/unreal.log).
- Panel üçün RED: 1 testdə 12 uğursuz hal — [log](Saved/Visual3D_Sprint3/PanelRed-20261102T082736Z-67b176fe82984ee59162d09a09276bee/unreal.log).
- Üz üçün RED: 1 testdə 7 uğursuz hal — [log](Saved/Visual3D_Sprint3/FaceRedRetry-20261102T115704Z-06eda9ddeeb74c5984e7e363e165a853/unreal.log).
- Son Editor build PASS; `DominoDevQA` fayllarında C4305/C4457 xəbərdarlıqları — [build logu](Saved/Visual3D_Sprint3/Green-20261102T115807Z-c46ea1651c5b4ae28be7157f00ecfee4/build.log).
- Son Visual3D testləri 11/11 PASS — [log](Saved/Visual3D_Sprint3/Green-20261102T115807Z-c46ea1651c5b4ae28be7157f00ecfee4/unreal.log).
- UX əvvəl 39/39 PASS; son təkrarda **38/39**, `Dominonline.Master95.Unit.AndroidStagingAccountConfiguration` uğursuz: “Production Supabase project cannot pair with staging”. Paralel dəyişən, bu tapşırığın xaricindəki test/konfiqurasiya düzəldilməyib — [son log](Saved/Master10_2/Regression-20261102T120433Z-f3d7c028f1ab4f64b62563ccf16e4ce8/unreal.log).
- Son Regression 56/56 PASS — [nəticə](Saved/Master10_8_UnifiedTheme/Regression/Automation/index.json).
- Son capture 1/1 PASS, 50/50 PNG — [nəticə](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/summary.json). Maşında 10 FPS başlanğıc həddi qarşılanmadığı üçün eyni skript Regression-də də işlədilən 3 FPS avtomatlaşdırma həddi ilə təkrarlandı.
- Unreal-ın əvvəlcədən mövcud Python toolset başlanğıc xətaları loglarda qalır.

## Əvvəl / sonra şəkilləri

- 540x960 Seated: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_540x960_Seated.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_540x960_Seated.png).
- 540x960 Table: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_540x960_Table.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_540x960_Table.png).
- 540x1070 Seated: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_540x1070_Seated.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_540x1070_Seated.png).
- 540x1070 Table: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_540x1070_Table.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_540x1070_Table.png).
- 720x1070 Seated: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_720x1070_Seated.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_720x1070_Seated.png).
- 720x1070 Table: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_720x1070_Table.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_720x1070_Table.png).
- 1280x720 Seated: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_1280x720_Seated.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_1280x720_Seated.png).
- 1280x720 Table: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_1280x720_Table.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_1280x720_Table.png).
- 854x480 Seated: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_854x480_Seated.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_854x480_Seated.png).
- 854x480 Table: [əvvəl](Saved/Master10_2/Rendered-20261101T180457Z-635a48048cc74d2199834ce72e3a4851/Screens/Gameplay_854x480_Table.png) · [sonra](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Gameplay_854x480_Table.png).

Fiziki telefon: **HƏLƏ YOXLANMAYIB**.
