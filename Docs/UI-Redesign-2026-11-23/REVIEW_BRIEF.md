# UI baxışı tapşırığı (2026-11-23)

Dominonline — UE 5.8 ilə yazılmış Azərbaycan dominosu (çayxana mühiti, 2x2 komanda oyunu, Android əsas platforma, portret 720 vahid eni). Bütün UI C++ ilə yaradılan UMG/Slate widget-lərdir (Blueprint yoxdur).

**İstifadəçinin şikayəti:** "Hər şey çox sadə, dağınıq, qarışıq görsənir və sönükdür." Ana menyu, masa HUD-u (oyun zamanı), nəticə pəncərələri (əl sonu, matç sonu) və onlayn otaq (yer seçmə lobbisi) ən çox narahat edən ekranlardır.

**Sənin işin:** UI-ı müstəqil nəzərdən keçir və yaxşılaşdırma tövsiyəsi ver. KOD DƏYİŞMƏ, heç bir fayl redaktə etmə. Yalnız oxu.

## Baxmalı olduğun mənbələr

Ekran render-ləri (720x1280, real widget-lərin D3D11 render-i):
- `Saved/StitchUI/Screens/MainMenu-720.png`, `PlayModes-720.png`, `OnlineLobby-720.png`, `Friends-720.png`, `Settings-720.png`, `Shop-720.png`, `Tournament-720.png`, `Profile-720.png`, `Notifications-720.png`

Kod (lazım olan hissələri oxu, hamısını yox):
- `Source/Dominonline/DominoPresentationStyle.h` — rəng/şrift/ölçü tokenləri
- `Source/Dominonline/DominoMainMenuWidget.cpp` — ana menyu və alt ekranlar
- `Source/Dominonline/DominoPrototypeHUDWidget.cpp` — masa HUD-u (oyun zamanı)
- `Source/Dominonline/DominoHandEndWidget.cpp`, `DominoMatchEndWidget.cpp` — nəticə pəncərələri
- `Source/Dominonline/DominoSeatLobbyWidget.cpp` — onlayn otaq / yer seçmə
- `Source/Dominonline/DominoCafeHUD.cpp`, `DominoCafeMenu.cpp` — çayxana HUD/menyu
- `Docs/STITCH_ANDROID_UI.md` — indiki üslubun mənbəyi (Stitch eskizi)

Toxunma: "Tezliklə" düymələri və əlavə oyun növləri (ayrıca işdir).

## Cavabın formatı (Azərbaycan dilində, Markdown)

1. **Ümumi diaqnoz** — niyə sadə/dağınıq/sönük görünür (5–8 bənd, konkret səbəblə: ekran + element).
2. **Vizual üslub təklifi** — əhval, rəng palitrası (hex), tipoqrafiya (başlıq/mətn ölçü şkalası), boşluq şkalası, künc radiusu, kölgə/parıltı, ikonlar, animasiya/keçidlər.
3. **Ekran-ekran dəyişikliklər** — Ana menyu, Oyun növləri, Masa HUD-u, Əl sonu, Matç sonu, Onlayn otaq, digər ekranlar. Hər biri üçün konkret düzülüş (yuxarıdan aşağı) və nəyi silmək/birləşdirmək/böyütmək lazımdır.
4. **Gördüyün buglar** — üst-üstə düşən mətn, kəsilən yazı, uyğunsuz ölçülər (fayl:sətir göstər, bacarsan).
5. **Prioritet** — P0 (ən böyük təsir, az iş), P1, P2; hər iş üçün təxmini həcm (S/M/L) və hansı faylları dəyişəcəyi.

Qısa və konkret ol, ümumi dizayn nəzəriyyəsi yazma. 1500 sözdən çox olmasın.
