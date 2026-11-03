# Masa əşyaları · Faza B

2026-11-03

## İcra

- **Unreal UDP və dedicated server.** Klient oturacaq təsdiqləndikdən və cari hesabın inventar snapshot-ı gəldikdən sonra `DominoTableProps::FromInventory` ilə seçilmiş üç açarı öz `ADominoPlayerState` RPC-si ilə göndərir. Server oturacağı yoxlayır, təmizlənmiş loadout-u açıq replikasiya edir və aktiv matçda həmin oturacağa reconnect üçün saxlayır.
- **Cloudflare.** Worker dəstəyi ticket cavabında bildirir. Dəstək bildirən klientlərin public oturacaq snapshot-larında loadout görünür. Worker kosmetikanı autentifikasiya olunmuş üzvün matç məlumatında saxlayır və eyni gameplay revision-da ötürür. Kosmetika gameplay receipt limitini, növbəni və gözləyən gedişi dəyişmir. Köhnə klientlər əvvəlki snapshot və event formatını alır.
- **Təqdimat.** Hər iki nəqliyyat dörd oturacağın loadout-unu `FDominoPresentationState`-ə ötürür. Bot oturacağı mövcud sabit bot seçimini göstərir. İnsan qayıdanda onun serverdə saxlanmış seçimi bərpa olunur.
- **V1 riski.** UE serveri `DominoTableProps::SlotForKey`, Worker isə həmin kataloqun slot siyahısı ilə yoxlayır. Naməlum, yanlış slotdakı və 64 simvoldan uzun açarlar boşalır. Sahiblik yoxlanmır. Buna görə dəyişdirilmiş klient yalnız görünüş üçün kataloqdakı əşyanı ona sahib olmadan göstərə bilər.

## Test logları

- **PASS** · `npm run check`. Log `Saved/TablePropsB/worker-check.log`.
- **PASS 16/16** · `node --import tsx --test test/engine.test.ts`. Kataloq açarlarının slot üzrə təmizlənməsi, üzvlük, oturacaq dəyişməsi, saxlanmış loadout və gameplay revision-ın sabit qalması. Log `Saved/TablePropsB/worker-engine.log`.
- **PASS** · Unreal və Worker kataloqlarının 15 açarı uyğun gəldi. Master 5 və Master 7 PowerShell skriptləri sintaksis yoxlamasından keçdi.
- **Vaxt limiti** · Yekun Worker gateway sınağında Miniflare hazırlıq mərhələsi 90 saniyədə bitmədi. Ayrı iki klientlik WebSocket loopback cəhdi 40 saniyə ərzində nəticə vermədi. Loglar `Saved/TablePropsB/worker-final.log` və `Saved/TablePropsB/worker-loopback-timeout.log`.
- **Build bloklandı** · Unreal Editor build cəhdlərində `-MaxParallelActions=2` istifadə olundu. XGE və UBA cəhdləri irəliləmədiyi üçün dayandırıldı. `-NoXGE -NoUBA` ilə cəhd başqa build-in kilidində gözlədi. Həmin build-in logunda PCH virtual yaddaş xətaları (`C3859`, Windows `1455`) göründü. Yalnız bu işin növbədəki cəhdi dayandırıldı. Loglar `Saved/TablePropsB/build-red.log`, `Saved/TablePropsB/build-editor.log` və `Saved/TablePropsB/build-lock.log`.

## HƏLƏ YOXLANMAYIB

- Yekun Worker WebSocket loopback və gateway sınaqları, o cümlədən qarışıq klient versiyaları.
- `DominonlineEditor Win64 Development` build, `Dominonline.Transport.TableProps` və `Dominonline.DominoReplication` testlərinin icrası, Master 5 UDP loopback və Master 7 UDP reconnect sınaqları.
- Production Cloudflare, ayrıca packaged dedicated server və fiziki Android cihazı.
- Real hesabın inventarından başlayaraq kosmetikanın rəqibin ekranında render olunmasına qədər olan vizual sınaq. Loopback fixture-ləri məlum loadout-ları birbaşa nəqliyyata ötürür.
