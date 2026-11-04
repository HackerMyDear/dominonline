# Codex Sprint 4 — hesabat

## Task 1 — hesab paneli

`DominonlineAccountWidget.cpp` utility panelinin portrait miqyasını menyuya uyğunlaşdırır; başlıq 30, GERİ şrifti 19 və minimum qutu 120×96 design px-dir. `tools/validate_master102_ux.ps1 -HeaderEvidence` real PNG ölçülərini müqayisə edir.

- RED: 540×960 fərqlər 11/19/21 px, 1280×720 fərqlər 3/32/21 px — [log](Saved/Visual3D_Sprint3/Task1-HeaderRed-5065eaf790064f1aa68e1f86758ed7e3.log).
- GREEN: hər iki ölçüdə başlıq və GERİ en/hündürlük fərqi 0/0/0 px — [log](Saved/Visual3D_Sprint3/Task1-HeaderGreen.log). Görünən account action çərçivələri 540×960-da 58 px, 1280×720-də 78 px ölçüldü.
- [540×960 əvvəl](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Menu_540x960_Account.png) · [sonra](Saved/Master10_2/Rendered-20261102T123502Z-8bdb504d63ee47f582fd3de4d1cb0536/Screens/Menu_540x960_Account.png); [1280×720 əvvəl](Saved/Master10_2/Rendered-20261102T120059Z-96994e084b5c4ac58b0e86033f0f5cb9/Screens/Menu_1280x720_Account.png) · [sonra](Saved/Master10_2/Rendered-20261102T123502Z-8bdb504d63ee47f582fd3de4d1cb0536/Screens/Menu_1280x720_Account.png).

## Task 2 — hesabın silinməsi təsdiqi

GERİ, Escape və Android back təsdiqdən hesab səhifəsinə qayıdır. Capture testi lokal yaddaşdakı account fixture istifadə edir; silmə düyməsini basmır. Xəbərdarlıq, görünən/aktiv təsdiq düyməsi və minimum 44 px touch ölçüsü yoxlanır.

- GERİ üçün RED — [log](Saved/Master10_2/Rendered-20261102T125230Z-8e60aebf3aef41f6bcf983513316d438/unreal.log). Əvvəl silmə düyməsinin görünən hündürlüyü 38 px idi — [RED](Saved/Visual3D_Sprint3/Task2-TouchRed.log).
- Son Editor build `-MaxParallelActions=2` PASS, Visual3D 11/11 PASS — [log](Saved/Visual3D_Sprint3/Green-20261102T130753Z-9c5233d6f00d4f03a666f4afa3532627/unreal.log).
- Son capture 1/1 PASS, 52/52 PNG; geri düymələri və 44 px assertion-ları daxil — [nəticə](Saved/Master10_2/Rendered-20261102T131110Z-9d8a049de1984a649ffd48cebef139e1/summary.json).
- Təsdiq şəkilləri: [540×960](Saved/Master10_2/Rendered-20261102T131110Z-9d8a049de1984a649ffd48cebef139e1/Screens/Menu_540x960_AccountDeleteConfirm.png) · [1280×720](Saved/Master10_2/Rendered-20261102T131110Z-9d8a049de1984a649ffd48cebef139e1/Screens/Menu_1280x720_AccountDeleteConfirm.png).

## Task 3 — Android Shipping AAB: TAMAMLANMAYIB

`tools/package_android_beta.ps1` standart olaraq preview göstərir, `-Execute` Shipping/ASTC/arm64/`-distribution` build-ni yeni `Saved/Beta` qovluğuna başladır, bundle ini override istifadə edir və parol istəmir/yazmır. Preview RED → GREEN yoxlanıb. İlk icra SDK yolu tapılmadığı üçün dayandı; skript mövcud lokal r27c SDK yolunu seçəcək şəkildə düzəldildi.

İkinci icrada Shipping kompilyasiyası **uğursuz**, exit 6 oldu; AAB yaranmadı. Xətalar sahədən kənar test fayllarındadır: `Domino3DPrototypeTest.cpp`, `DominoGameFlowTest.cpp`, `DominoLobbyTest.cpp`, `DominoPrototypeRuntimeTest.cpp`, `DominoViewModeTest.cpp` və `DominoVsComputerTest.cpp` Shipping-də mövcud olmayan test override-larına və private üzvlərə müraciət edir — [build logu](Saved/Beta/20261102T131849Z-96db7e14b05d44f8a8d601342cd6934b/build.log), [summary](Saved/Beta/20261102T131849Z-96db7e14b05d44f8a8d601342cd6934b/summary.json). Bu fayllar dəyişdirilməyib.

Əlavə bloklayıcı: quraşdırılmış UE 5.8 `UEDeployAndroid.cs` distribution packaging-də keystore/parol tələb edir və parolu Gradle fayllarına yazır. Buna görə mövcud standart pipeline ilə həm imzasız `-distribution` AAB, həm də parolun heç bir fayla yazılmaması təmin edilmir. AAB olmadığından bundletool manifesti, ölçü, Shipping binary-də DominoDevQA-nın yoxluğu və login account readiness yoxlanmayıb. Production endpoint və account config faylları dəyişdirilməyib.

Son UX təkrarında 38/39 nəticəsi ([son log](Saved/Master10_2/Regression-20261102T132135Z-efe11ff478004b94b3fc26a763e066f9/unreal.log)), son Regression isə 56/56 PASS oldu. Sprint 3 yoxlamasında da ayrıca 38/39 nəticəsi və paralel production konfiqurasiyası ilə bağlı `AndroidStagingAccountConfiguration` xətası [Sprint 3 hesabatında](VISUAL3D_SPRINT3_REPORT.md) göstərilib.

Fiziki telefon, keystore və Supabase dashboard yoxlamaları: **HƏLƏ YOXLANMAYIB**.

