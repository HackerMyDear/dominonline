# Settings-də məkan seçimi

Settings-də yeni düymə Klassik kafe → Atelye → Göl Sahili → Nar Həyəti → Klassik kafe ardıcıllığı ilə işləyir. Seçim yerli GameUserSettings INI faylında saxlanır və cari dünyaya tətbiq edilir. Düymə masa örtüyü seçiminin klik səsini paylaşır. Etiket Settings açıldıqda, dil dəyişdikdə və yeni məkan seçildikdə yenilənir.

## Əlavə olunan sətirlər

- `Source/Dominonline/DominoCafeMenu.cpp`, 391 — Settings-də düymə və klik bağlantısı.
- `Source/Dominonline/DominoMainMenuWidget.h`, 77, 204, 207, 329 — test üçün etiket oxuyucusu, etiket sahəsi və metod elanları.
- `Source/Dominonline/DominoMainMenuWidget.cpp`, 11, 262–266, 832–857, 1263 — məkan API-si, seçim dövrü, lokallaşdırılmış etiket və mövcud Settings yeniləmə axınına inteqrasiya.
- `Source/Dominonline/DominoTextCatalog.inl`, 1247–1251 — etiket şablonunun və dörd məkan adının Azərbaycanca qarşılığı.
- `Source/Dominonline/DominoMainMenuTest.cpp`, 6–17, 41–104 — `Dominonline.MainMenu.VenueSelector` testi. Müvəqqəti INI ilə V2 Settings ekranını açır, ilkin etiketi yoxlayır və düymənin dörd klikindən sonra saxlanmış məkan ID-lərini müqayisə edir.

## Yoxlama

Beş mənbə faylındakı ilkin baytların sırası qorunub və `git diff --check` uğurla tamamlanıb. Build və avtomatlaşdırma testləri icra edilməyib. V2 önizləmə dünyasında testin icrası və məkanın ekranda canlı dəyişməsi hələ təsdiqlənməyib.
