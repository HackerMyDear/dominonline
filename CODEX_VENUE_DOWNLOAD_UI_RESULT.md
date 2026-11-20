# Settings-də məkan yükləmə idarəetməsi

Settings-də məkanlara baxmaqla aktiv məkanı seçmək ayrılıb. Quraşdırılmış məkana keçdikdə seçim tətbiq edilir. Baxılan məkanın yüklənməsi tamamlandıqda həmin məkan avtomatik seçilir. Yeni düymə vəziyyətə uyğun olaraq yükləməni başladır, ləğv edir, uğursuz yükləməni təkrar başladır və ya quraşdırılmış məkanı silir. Settings açıldıqda kataloq sorğusu göndərilir.

## Mənbə faylları

- `Source/Dominonline/DominoCafeMenu.cpp`, 392–393 — mövcud məkan seçicisinin altındakı əməliyyat düyməsi.
- `Source/Dominonline/DominoMainMenuWidget.h`, 14, 206–209, 213–214 — məkan vəziyyəti, düymə, etiket və hadisə abunəliyi üçün elanlar.
- `Source/Dominonline/DominoMainMenuWidget.cpp`, 11, 119–124, 168–172, 844–942, 1292 — baxılan məkanın dövrü, yükləmə əməliyyatları, hadisə abunəliyi, etiketlər və kataloqun yenilənməsi.
- `Source/Dominonline/DominoTextCatalog.inl`, 1252–1258 — yeddi Azərbaycanca mətn.
- `Source/Dominonline/DominoMainMenuTest.cpp`, 9–10, 14, 108–202 — müvəqqəti qovluq, INI və servis instansı ilə işləyən `Dominonline.MainMenu.VenueDownloadButtons` testi.

## Yoxlama

`git diff --check` keçdi. Build və avtomatlaşdırma testləri icra edilməyib.

Test üçün verilən `http://127.0.0.1:1` ünvanında kataloq mövcud deyil. `CancelDownload` bu halda məkanı `Unavailable` vəziyyətinə qaytarır. Test buna uyğun olaraq ləğvdən sonra əməliyyat düyməsinin gizləndiyini və Klassik kafenin seçili qaldığını yoxlayır. Kataloqda təklif olunan məkan ləğvdən sonra `NotInstalled` vəziyyətinə qayıdır və yükləmə düyməsi yenidən göstərilir.
