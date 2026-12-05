# Ustanın stolu — nəticə (2026-12-01)

Kod yazılıb, build edilməyib (əsas sessiya build edəcək). Testlər hələ işlədilməyib. Commit/push/deploy yoxdur.

## Oyunçu nə görür
- **Klub/gündəlik səhifəsi:** "Yenidən başla" (puzzle) düyməsinin yanında qızılı **USTANIN STOLU** düyməsi var. Eyni sıradadır, ona görə səhifə uzanmır.
- **Stol siyahısı:** 12 stol, hər səhifədə 6 (üfüqi ekranda 3x2, şaquli ekranda bir sütun).
  - Hər stolun adı, rejimi və ulduzları var. Adları: Səhər çayı, Beşlik ovu, Bulvar axşamı, İçərişəhər stolu, Ustanın finalı və s.
  - Yuxarıda "Ustanın sualı" kartı və rütbə/möhür sətri.
- **Oyun:**
  - uclar, son 4 hadisə ("Kənan: [6|3] sağa", "Elvin: pas"), yoldaşın, rəqiblərin və bazarın daş sayı;
  - ustanın əli: daşa toxunursan, iki fərqli uca düşürsə "Sola / Sağa" soruşulur;
  - sonra açılır: hökm (+3 / +1 / +0), sənin gedişin, ustanın gedişi (əldə qızılı işarələnir), qısa izah və "Növbəti" düyməsi.
- **Nəticə:**
  - "Ustayla tutdun: X / Y", ★★☆;
  - yeni möhür qazanılıbsa xəbər verilir, rütbə göstərilir;
  - düymələr: **Paylaş** (`DominoShare::ShareText`), "Yenidən oyna", "Bütün stollar".
- **Ustanın sualı:** gündə 1 qərar, hamı üçün eyni. Ardıcıl günlər sayılır, nəticəni paylaşmaq olur. Təkrar oynamaq nəticəni dəyişmir.

## Necə qurulub
- **Usta oyunları** (`DominoUstaCoach.*`):
  - əllər sabit toxumla paylanır və bütün yerlərdə ən güclü kompüter (7-ci səviyyə, "Əfsanə") oynayır;
  - Klassik 2x2-də ustanın gedişi 7-ci səviyyə kompüterin gedişi ilə eyni xalı verir; test bunu yoxlayır;
  - Beşlər-də üstəlik 5-ə bölünən xal hesablanır.
- **Seçmə:** yalnız ən azı 3 (Beşlər-də 4) öyrədici qərarı olan əllər götürülür, ustanın tərəfinin qazandığı əllər üstündür. Bir stolda ən çox 8 qərar olur.
- **İzah qaydalarla seçilir:** ustanın gedişi ilə sənin gedişin (və ya ikinci ən yaxşı gediş) arasında ən böyük fərq tapılır. Səbəblər:
  - son daş;
  - Beşlər xalı;
  - rəqibin pas dediyi ucu açıq saxlamaq;
  - yoldaşın pas dediyi rəqəmi bağlamaq;
  - yoldaşa iki fərqli uc açmaq;
  - daş saymaq ("içində 4 olan 7 daşdan 5-i görünür");
  - qoşanı vaxtında oynamaq;
  - əvvəl ağır daş;
  - seçimi əldə saxlamaq.
- **Xal və mükafat:**
  - eyni və ya bərabər gediş +3, yaxın gediş +1, qalanları 0;
  - ulduz həddləri: 85% / 60% / 35%;
  - 3 ulduzlu stol möhür verir;
  - rütbələr: Şagird → Kalfa (3 möhür) → Usta (8) → Böyük usta (12).
  - Hamısı yalnız görünüşdür və telefonda saxlanır (`GameUserSettings.ini`, `[Dominonline.Usta]`). XP yoxdur, çünki XP serverdən verilir.

## Fayllar
- Yeni:
  - `DominoUstaCoach.h/.cpp` — məntiq;
  - `DominoUstaWidget.h/.cpp` — ekran;
  - `DominoUstaEntry.cpp` — menyudan açılış;
  - `DominoUstaCoachTest.cpp` — məntiq testi;
  - `DominoUstaWidgetTest.cpp` — ekran testi.
- Dəyişən:
  - `DominoMainMenuWidget.h`: bir `UFUNCTION HandleUstaClicked`;
  - `DominoClubMenu.cpp`: giriş düyməsi;
  - `DominoTextCatalogUiResults.inl`: bütün mətnlər, azərbaycanca.

## Testlər (build-dən sonra işlət)
- `Dominonline.Usta.Coach` yoxlayır:
  - hər stol hər dəfə eyni çıxır, hər stolda ≥3 qərar var;
  - usta həmişə ən yaxşı gedişi seçir və 7-ci səviyyə ilə eyni xalı verir;
  - hər seçim üçün izah var və tərcümə olunub;
  - Beşlər xalı düz hesablanır;
  - möhür, günlük ardıcıllıq və paylaşma mətni işləyir.
- `Dominonline.Usta.WidgetFitsAndFlows` 1280x720 və 720x1280-də yoxlayır:
  - siyahının 2 səhifəsi;
  - Klassik və Beşlər dərsi başdan sona: sual, sol/sağ seçimi, açılan izah, nəticə;
  - gündəlik sual.
  - Hər ekranda sürüşdürmə olmamalıdır (no-scroll).

## Build zamanı diqqət
- Kod heç kompilyasiya olunmayıb.
- Ehtimal olunan kiçik səhvlər:
  - `EAllowShrinking::No` (`Market.Pop`);
  - `TPair` massivi (`Reason`);
  - `DominoText::Format`-a `*FString` ötürmək.
- Üfüqi ekranda sağ sütun 430 piksel enindədir. İzah uzun olsa və test sığmadığını desə, izahın şriftini 16-ya endir.

## Əlavə ideyalar
- Real güclü oyunçuların onlayn əllərini (icazə ilə, serverdən) usta stolu kimi göstərmək.
- "Ustaya qarşı": eyni paylanmanı oynayıb ustanın nəticəsi ilə müqayisə etmək.
- Klubda həftənin usta sualı və klub üzrə reytinq.
- Ustanın səsli izahı (sahibin səs yazıları gələndə).
- Möhürləri profildə kosmetik nişan kimi göstərmək (server lazımdır).
- Səhv gedişdən sonra "nə olardı" baxışı: sənin gedişinlə əli sona qədər oynatmaq.
