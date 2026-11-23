## 1. Ümumi diaqnoz

**Ən böyük problem ekranların vizual iyerarxiyasıdır.** Əsas əməl, vəziyyət məlumatı və ikinci dərəcəli seçimlər eyni ölçüdə və eyni vurğu ilə təqdim olunur. Portretdə sabit ölçülər bəzi mətnləri öz kartından çıxarır.

- **Ana menyu.** Dörd seçim eyni 128 vahidlik sıraya sıxılıb. `OYNA` və `Sürətli oyun` izahları alt sıraya daşır, profil kartı isə əsas oyun düyməsindən daha çox yer tutur.
- **Oyun növləri.** 240 vahidlik kartlar renderdə bir-birinə toxunur. Təkrarlanan domino təsviri və iri ikon zolağı üç rejimi ayırmağı çətinləşdirir.
- **Onlayn otaq.** HUD başlığı şəffaf panelin arxasından görünür. Qoşulma sayı üç göstəriciyə bölünüb, komanda düzülüşü təkrarlanır və dörd iri yer kartı əsas düyməni aşağı itələyir.
- **Masa HUD-u.** Hesab, set hədəfi, növbə və vaxt solğun şüşə panellərə bölünüb. Portretdə `Pas` sahəsi növbə panelinin sağ hissəsi ilə eyni zonaya yerləşdirilib.
- **Əl sonu və matç sonu.** Əl sonu xülasəsi iri xal bloku ilə üç sıx alt düymə arasında qalır. Matç sonu hesabının animasiyası gec başlayır, kubok isə qələbə ekranında davamlı yellənir.
- **Dostlar, Mağaza, Turnirlər və Bildirişlər.** Dostlarda iki giriş mətni eyni məqsədi izah edir. Mağaza və turnirlərdə iri filtrlər məhsulu və tədbiri aşağı salır. Bir bildiriş üç tam enli düymə yaradır və turnir başlığı ekranda qalır.

Masa HUD-u və nəticə pəncərələri üzrə rəylər kod baxışına əsaslanır. Onların ayrıca renderi baxış materiallarında yox idi.

## 2. Vizual üslub təklifi

**İsti çayxana ab-havasını qoz ağacı, yaşıl mahud və fil sümüyü rəngli domino daşları ilə qur.** Stitch şriftlərini saxla və portret ölçülərini ortaq şkalaya sal.

- **Palitra.** Fon `#1C110A`, qoz səthi `#291D15`, mahud `#0D3B26`, kart `#234438`, haşiyə `#536758`, əsas mətn `#F5DED1`, ikinci mətn `#D0C5AF`. Əsas əməl və qazanc üçün qızılı `#F2CA50`, üzərində tünd mətn `#3C2F00`. Hazır vəziyyət üçün `#96D4AF`, təhlükə üçün `#FFB4AB`.
- **Tipoqrafiya.** 720 vahidlik portret maketində Epilogue Bold ilə ekran başlığı `40`, bölmə başlığı `32`, nəticə hesabı `64`. Plus Jakarta Sans ilə əsas mətn və düymə `26–28`, köməkçi mətn `22–24`, qısa status `20`. Hesab və taymer rəqəmləri eyni enli olsun.
- **Ölçülər.** Boşluq şkalası `8 / 12 / 16 / 24 / 32 / 48`. Kənar boşluq `24`, kartlararası məsafə `12–16`. Radiuslar kiçik nişan, düymə və panel üçün `8 / 12 / 20`. Toxunma sahəsi minimum `96 × 96` dizayn vahidi.
- **Dərinlik və ikonlar.** ModaI panellərdə tünd, qeyri-şəffaf səth və yumşaq kölgə. Yüngül qızılı işıq yalnız əsas düymədə və qələbə vurğusunda. `32–40` vahidlik eyni xətt qalınlığında ikonlar. İkonlu funksiyalara əlçatan ad ver.
- **Hərəkət.** Düymə reaksiyası `100–120 ms`, ekran və panel keçidi `160–220 ms`, xal artımı `250 ms`. Nəticəni açılan kimi göstər, kuboku bir dəfə canlandır. Azaldılmış hərəkət rejimində qısa şəffaflıq keçidi kifayətdir.

## 3. Ekran-ekran dəyişikliklər

- **Ana menyu.** Loqo və Ayarlar → yığcam avatar, ad, səviyyə və Coin sətri → tam enli qızılı `OYNA` → `Sürətli oyun` ayrıca ikinci əməl → digər mövcud girişlər iki sütunda. `OYNA` altındakı rejim siyahısını götür. Profil kartındakı salamlaşma və hesab etiketini çıxar, balansı adla eyni blokda göstər.
- **Oyun növləri.** Başlıq və `Geri` → `Kompüterlə oyna`, `Yerli şəbəkə`, `Onlayn oyun`. Hər kartı solda fərqli ikon, ortada ad və bir sətir izah, sağda oxla `128–144` vahidlik sətrə çevir. Təkrarlanan daş təsvirini və daxili ikon zolağını çıxar.
- **Masa HUD-u.** Yuxarıda `Biz 64 : 38 Rəqib` və kiçik set hesabı → `Sənin növbən · 12 s` → açıq masa → qısa əməl sətri və aşağıda iri daşlar. `Pas` lazım olanda həmin əməl sətrində görünsün. Kamera və səsi Ayarlarda birləşdir. Qoşulma mesajını yalnız vəziyyət dəyişəndə göstər.
- **Əl sonu.** Əlin nəticəsi → `+24 xal` və bir sətir səbəb → yenilənmiş komanda hesabı və növbəti başlayan → açılıb-yığılan `Təfərrüatlar` və `Təkrar` → aşağıda sabit `Növbəti əl` və ya `Növbəti set`. Təfərrüatlarda komandaları alt-alta, qalan daşları sətirə keçə bilən düzülüşdə göstər.
- **Matç sonu.** `Qələbə` və ya `Məğlubiyyət` → iri set hesabı → son setin xalı → varsa Coin, XP və açılan səviyyə → `Yenidən oyna` və ya `Növbəti səviyyə`, altında `Ana menyu`. Təkrar oyun mümkün olmayan vəziyyətdə `Ana menyu` əsas əməl olsun.
- **Onlayn otaq.** Ayrıca `Otaq` başlığı və çıxış → bir sətirdə qoşulma və hazır sayı → masanın ətrafında dörd yığcam yer → `Dəvəti kopyala` → aşağıda sabit `Hazıram` və ya ev sahibi üçün başlatma mümkün olduqda `Matçı başlat`. Qarşı-qarşıya oturan tərəfdaşları eyni nişanla göstər. `Boş yer`, `Hazır`, `Gözləyir` etiketləri kartda kifayətdir. Yeri boşaltma əməlini şəxsi yer kartının yanında saxla.
- **Digər ekranlar.** **Dostlar** ekranında başlıqdan sonra otaq seçimlərini, ardınca `Dostlarım`ı göstər, iki giriş abzasını çıxar. **Ayarlar** ekranında səs və səs səviyyəsi → görünüş → bildirişlər → dil sırasından istifadə et, açıq/bağlı seçimləri sətir açarına çevir. **Mağaza** ekranında `Mağaza` başlığı → balans → `Mağaza / Əşyalarım / Hədiyyələr` → filtrlər → məhsullar. `Gələn / Göndərilən` hədiyyələrin daxilində olsun. **Turnirlər** ekranında bildiriş sayını başlığa, yeniləməni üst sətrə keçir və filtrlərdən dərhal sonra kartı göstər. **Bildirişlər** ekranına öz başlığını ver, oxunma əməlini kart daxilində saxla. **Hesab** ekranında kimlik və XP-dən sonra hesab əməliyyatlarını göstər, silməni aşağıda ayrıca yerləşdir.

## 4. Gördüyün buglar

- **Ana menyu · renderdə təsdiqlənib.** `OYNA` izahı Mağaza sətrinə düşür, `Sürətli oyun` izahı kartdan çıxır. Portret eni `190/146` vahidə düşür, hündürlük `128` qalır. [DominoCafeMenu.cpp:689](<D:/Games/Unreal Projects/Dominonline/Source/Dominonline/DominoCafeMenu.cpp:689>)
- **Onlayn otaq · renderdə təsdiqlənib.** `Dörd oyunçulu otaq` və `Oturaq / Menyu / Səs` panelin arxasından oxunur. Lobby yenilənəndə `CafeScore` və `CafeView` görünür qalır. Sağdakı boş yerin mətni beş sətrə bölünür, aşağıda növbəti mətnin yalnız üstü görünür və sürüşdürmə göstəricisi gizlidir. [DominoSeatLobbyWidget.cpp:21](<D:/Games/Unreal Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp:21>) · [DominoSeatLobbyWidget.cpp:95](<D:/Games/Unreal Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp:95>)
- **Mağaza · renderdə təsdiqlənib.** `HƏDİYYƏLƏR` sözünün sonu `YENİLƏ` düyməsinin sahəsinə girir. Uzun başlıq iki avtomatik enli düymə ilə eyni üfüqi sıradadır. [DominonlineInventoryWidget.cpp:65](<D:/Games/Unreal Projects/Dominonline/Source/Dominonline/DominonlineInventoryWidget.cpp:65>) · [DominonlineInventoryWidget.cpp:86](<D:/Games/Unreal Projects/Dominonline/Source/Dominonline/DominonlineInventoryWidget.cpp:86>)
- **Nəticə pəncərələri · kodda ölçü uyğunsuzluğu.** Alt düymələr portretdə də `68` vahiddir, ortaq mobil hədəf `96`-dır. Əl sonundakı `Təfərrüatlar` və `Təkrar` mətnlərində sətirə keçid söndürülüb. [DominoHandEndWidget.cpp:106](<D:/Games/Unreal Projects/Dominonline/Source/Dominonline/DominoHandEndWidget.cpp:106>) · [DominoMatchEndWidget.cpp:155](<D:/Games/Unreal Projects/Dominonline/Source/Dominonline/DominoMatchEndWidget.cpp:155>)

`Profile-720.png` yığcam profil kartının renderidir. Tam `Hesab` ekranını `ProfileDetails-720.png` üzrə qiymətləndirdim. [DominoPaletteVisualTest.cpp:271](<D:/Games/Unreal Projects/Dominonline/Source/Dominonline/DominoPaletteVisualTest.cpp:271>)

## 5. Prioritet

- **P0 · S** — Ana menyuda `OYNA`nı ayrıca sıraya çıxar və daşan izahları yığcamlaşdır. `DominoCafeMenu.cpp`
- **P0 · S** — Lobby arxasındakı HUD başlığını və idarələri gizlət, Mağaza başlığını qısalt və yeniləməni başlıq sırasından çıxar. `DominoSeatLobbyWidget.cpp`, `DominoCafeHUD.cpp`, `DominonlineInventoryWidget.cpp`
- **P1 · M** — Lobby yer kartlarını yığcamlaşdır və əsas əməli aşağıda sabitlə. `DominoSeatLobbyWidget.cpp`, `DominoCafeHUD.cpp`
- **P1 · M** — Masa HUD-unda hesab, növbə, vaxt və `Pas` düzülüşünü yenilə. `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget.cpp`
- **P1 · M** — Nəticə xülasələrini və alt əməl sahələrini yenilə. `DominoHandEndWidget.cpp`, `DominoMatchEndWidget.cpp`
- **P2 · M** — Ortaq vizual şkalanı, Oyun növləri, Dostlar və Ayarlar düzülüşünü tətbiq et. `DominoPresentationStyle.h`, `DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp`
- **P2 · M** — Mağaza, Hesab, Turnirlər və Bildirişlərdə başlıq, filtr və məzmun sırasını yığcamlaşdır. `DominonlineInventoryWidget.cpp`, `DominonlineAccountWidget.cpp`, `DominonlineTournamentWidget.cpp`, `DominonlineTournamentOperationsWidget.cpp`