# Wave 7 — C-M0 və C-M1

## Görülən işlər

- **C-M0.** Ana menyuda OYNA və Sürətli oyun düymələrinin alt yazıları qısaldıldı. OYNA, Sürətli oyun, Dostla botlara qarşı və Təlim düymələrinin mətn ölçüsü və sətirə bölünməsi dar görünüşə uyğunlaşdırıldı.
- **C-M1.** OYNA panelində **Yeni oyun növləri** seçimi əlavə edildi. **1v1 Bazar**, **Klassik Blok** və **Beşlər** kartlarında iki sətirlik xülasə, tam qaydalar və **Başla** düyməsi var.
- Hər rejimdə bir oyunçu və bir kompüter 28 daşlıq dəstdən 7 daşla başlayır. Oyunçu uyğun daşı seçir və hər iki uca gedə bilirsə, ucu ayrıca seçir. Bazar rejimlərində **Bazardan çək** əmri ilk uyğun daşa və ya bazarın sonuna qədər çəkir. Uyğun daş tapılmadıqda **Pas** düyməsi açılır.
- Kompüter 0,9 saniyə sonra gediş edir. Beşlərdə ən çox xal gətirən ucu, xallar bərabər olduqda ən ağır daşı seçir. Bazar və Blok rejimlərində ən ağır uyğun daşı seçir.
- HUD bazardakı daşların sayını, kompüterin əlindəki daşların sayını, növbəni və matç hesabını göstərir. Beşlərdə gediş xalı `+10` kimi göstərilir. **Sınaq rejimi** nişanı olan bu matçlarda coin, XP və reytinq hesablanmır.
- `variant_start` və `variant_end` hadisələrində `mode` dəyəri `draw`, `block` və ya `all_fives` olur. `variant_end` matç başa çatanda və ya oyunçu matçdan çıxanda bir dəfə qeyd olunur.

## Dizayn qərarı

`ADominoGameMode`-un dörd oturacaqlı matç axınından ayrı işləyən yerli HUD və deterministik `FDominoVariantRules` seçildi. Qaydalar təkrar istifadə olunan `FDominoBoard` üzərində gedişləri yoxlayır, təsadüfi paylamanın toxumu isə eyni olduqda eyni daş sırasını yaradır. Yeni HUD mövcud 3D masa və daş vizualizatoruna yalnız oynanmış daşları ötürür. Kompüterin daşlarının üzü gizli qalır. Menyuya qayıdanda taymer və masa üzərindəki variant daşları təmizlənir. Dörd nəfərlik Azərbaycan dominosunun qayda mühərriki və mükafat axını öz giriş yolları ilə işləməyə davam edir.

## Fayllar

- `DominoCafeMenu.cpp`, `DominoMainMenuWidget.h/.cpp`, `DominoVariantMenu.cpp` — mətn yerləşimi, kartlar, qaydalar və menyu keçidləri.
- `DominoVariantRules.h/.cpp` — paylama, açılış, gediş, çəkmə, pas, balıq, əl və matç xalları, kompüterin gediş seçimi.
- `DominoVariantWidget.h/.cpp`, `DominoPlayerController.h/.cpp`, `DominoOnlinePresentation.cpp`, `Domino3DPrototype.h/.cpp` — yerli matç, HUD, kompüter taymeri, menyuya dönüş və 3D masa.
- `DominoTelemetry.h/.cpp` — variant hadisələri.
- `DominoPremiumMenuTest.cpp`, `DominoVariantRulesTest.cpp`, `DominoVariantPresentationTest.cpp` — avtomatlaşdırma testləri.

## Testlər və yoxlama vəziyyəti

- `Dominonline.Menu.Wave6.ModeAvailability` 720×1280 və 1280×720 ölçülərində menyu səthinin düzülüşünü hesablayır. Dörd düymənin altı mətninin istənən ölçüsü valideyn və düymə daxilində ayrılmış sahə ilə müqayisə olunur. Hər iki əlçatanlıq vəziyyətinin mətni yoxlanır.
- `Dominonline.Variants.Menu.CardsAndRules` kartların açılmasını, **Qaydalar** səhifələrini, **Başla** bağlantılarını və geri naviqasiyanı yoxlayır.
- `Dominonline.Variants.Rules` paylamanı, toxumun təkrarlanmasını, açılış qaydasını, qanuni gedişləri, ilk uyğun daşa qədər çəkməni, bazarın tükənməsini, Blokda çəkmə qadağasını, pası, bağlı əli, bərabərliyi, hesabı, matç hədlərini və kompüterin seçimini əhatə edir. Hər rejim üçün 12 toxumla tam matç testi daşların ümumi sayını və qalibin xal həddinə çatmasını yoxlayır.
- `Dominonline.Variants.Presentation` bazar sayını və Beşlərdə `+10` göstəricisini, kompüter taymerinin intervalını və ləğvini, telemetriyanın təkrarlanmamasını və müstəqil tarixçənin 3D masada göstərilib silinməsini yoxlayır.
- `git diff --check` və yeni faylların UTF-8 və boşluq yoxlaması uğurla keçdi.
- Unreal və UBT yığımı, paketləmə və Unreal avtomatlaşdırma testlərinin icrası bu təhvilin xaricindədir. Portret və landşaft görünüşünün iş vaxtında yoxlanması, eləcə də mövcud dörd nəfərlik test dəstinin icrası yığımı aparan tərəfdə qalır.

## Açıq qayda sualları

1. Hər yeni əli yenə ən böyük cütlə açmaq uyğundurmu? Cüt olmayanda bərabər cəmlər arasında böyük yarısı olan daş seçilir. Məsələn, 3–6 daşı 4–5-dən üstün tutulur.
2. Beşlərdə balıq zamanı az xalı olan oyunçu rəqibin tam qalıq xalını ən yaxın 5-in mislinə yuvarlaqlaşdıraraq alır. Bu hesabı saxlayaq, yoxsa yuvarlaqlaşdırma yalnız oyunçu əlini bitirəndə tətbiq edilsin?
3. Beşlərdə matç həddi gedişin xalı ilə əl bitmədən keçilə bilər. Son daş eyni zamanda əl bitirirsə, həm gediş xalı, həm də əl xalı hesablanır. Bu ardıcıllıq uyğundurmu?
4. Bazar uyğun daş tapılmadan boşalanda oyunçu **Pas** düyməsini basır. Bu vəziyyətdə pas avtomatik verilsinmi?
