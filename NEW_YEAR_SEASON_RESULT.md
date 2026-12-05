# Yeni il mövsümü 2027: nəticə

Hələ heç nə commit, push, `db push` və ya deploy edilməyib. Unreal build edilməyib.

Bu mövsüm Novruz üçün qurulan mövsüm sistemindən istifadə edir. Ona görə yalnız yeni məlumat yazıldı (əşyalar, tarixlər, səviyyələr), yeni server funksiyası yazılmadı. Novruz sistemi haqqında: `NOVRUZ_SEASON_RESULT.md`.

## Qısaca

- **Tarixlər (Bakı vaxtı):**
  - xal toplamaq: **15 dekabr 2026 – 10 yanvar 2027** (11 yanvar 00:00-da bitir);
  - mükafatları götürmək: **25 yanvar 2027**-yə qədər.
- **Novruzla toqquşmur.** Novruz 23 fevralda başlayır. Testdə ayrıca yoxlanılır ki, Yeni ilin mükafat vaxtı Novruz başlamazdan əvvəl bitir.
- **Yalnız görünüş əşyaları.** Oyun qaydalarına, xala, reytinqə təsir edən heç nə yoxdur. Sikkə yalnız keçid alınanda, köhnə alış yolu ilə (`apply_coins`) xərclənir.
- **25 səviyyə, hər biri 100 xal.** Gündə təxminən 4 oyunla mövsüm sonuna çatmaq olur.
- **Xal qaydaları Novruzdakı kimidir:**
  - onlayn oyun bitdi: 20, qələbə: +15;
  - kompüterlə oyun: 10, qələbə: +5;
  - gündəlik tapşırıq: 25;
  - oyunlardan gündə ən çox 300 xal.
- **Bazar günü ailə günüdür:** xal da, gündəlik limit də iki dəfə artır.
- **Bayram keçidi:** 2000 sikkə. Yalnız mövsüm vaxtı satılır, sonra alınmaq istənsə sikkə geri qayıdır.
- **Qonaqlar və bloklanmış hesablar** xal toplamır və mükafat götürə bilmir.

## Mükafatlar

**Pulsuz yol (10 mükafat)**

| Səviyyə | Mükafat |
|---|---|
| 1 | "Yeni il 2027" nişanı |
| 3 | "Qar ağı" ad rəngi |
| 5 | Naringi çayı |
| 7 | Naringi boşqabı |
| 9 | Qar dənəsi daşları (daş arxası) |
| 12 | Masa çələngi |
| 15 | Yeni il şəkərburası |
| 18 | Qarlı süfrə |
| 21 | "Qış nağılçısı" titulu |
| 25 | Kiçik yolka (masa bəzəyi) |

**Bayram keçidi yolu (10 mükafat)**

| Səviyyə | Mükafat |
|---|---|
| 1 | Şaxta Baba stəkanı |
| 4 | Çələng daşları |
| 7 | Yanıb-sönən "Çələng adı" |
| 10 | Qar Qız stəkanı |
| 13 | Bayram tortu |
| 16 | Hədiyyə qutuları |
| 19 | Fişəng daşları |
| 22 | Qırmızı-qızılı bayram süfrəsi |
| 24 | Qızıl gecəyarısı daşları |
| 25 | "Çayxananın Şaxta Babası" titulu |

Keçidi sonradan alan oyunçu artıq keçdiyi səviyyələrin keçid mükafatlarını da götürür.

Pulsuz yoldakı naringi, şəkərbura, çay və yolka birlikdə **"Yeni il süfrəsi"** dəstini yaradır. Şaxta Baba və Qar Qız stəkanları keçid yolundadır.

## Birlik hədəfi: "Çayxananı birlikdə bəzəyək"

Bütün oyunçuların xal qazandıran hər oyunu bir xal sayılır. Mövsümdə oynayan hər kəs mükafatı alır.

| Mərhələ | Hədəf | Çayxanada nə olur | Hamıya mükafat |
|---|---|---|---|
| 1 | 2 500 | Pəncərələrə qar naxışı düşür | "Qar naxışı" nişanı |
| 2 | 8 000 | Yolka işıqlanır | "Yolka işığı" ad rəngi |
| 3 | 20 000 | Hər masaya çələng asılır | "Birlik çələngi" daşları |
| 4 | 50 000 | Qar qlobusu hamıya | Qar qlobusu (masa bəzəyi) |

Sahibin təklifi 100 000 idi. Hazırda oyunçu sayı azdır, ona görə hədəflər çatıla bilən səviyyədə qoyuldu. Hədəfi bir sətirlə dəyişmək olar (proqram yeniləməsi lazım deyil):

```sql
update public.season_community_stages set target = 100000 where season_key = 'new_year_2027' and stage = 4;
```

## Mövsüm bölmələri

- 15 dekabr: **İlk qar**
- 22 dekabr: **Yolka bəzənir**
- 31 dekabr: **Həmrəylik və bayram gecəsi** (31 dekabr həm də Dünya Azərbaycanlılarının Həmrəylik Günüdür)
- 1 yanvar: **Yeni ilin ilk günləri**

## Oyun daxilində

- **Mövsüm ekranı** Novruzdakı ekrandır, yeni mövsümü özü göstərir.
- **31 dekabr geri sayımı:** son 24 saatda mövsüm ekranında hər saniyə yenilənən "Yeni ilə 02:00:00 qaldı" sətri görünür. Gecə yarısından sonra bir saat "Yeni iliniz mübarək!" yazılır. Saat serverin vaxtı ilə hesablanır, telefonun saatı səhv olsa da düz göstərir.
- **Bonus günü:** ekranda "Bazar günü bonusu: x2 XP" yazılır. Novruzda əvvəlki kimi "Çərşənbə bonusu" yazılır.
- **Birlik hissəsinin başlığı** mövsümə görə dəyişir: Yeni ildə "Çayxananı birlikdə bəzəyək", Novruzda əvvəlki kimi "Kafeni birlikdə bərpa edək".
- **Mağaza** keçidi yalnız mövsüm vaxtı göstərir.
- **Süfrələr** köhnə süfrə düyməsinin dövrünə qoşulur.
- **Masada:** çay və şirniyyatlar mövcud modellərlə, öz rəngləri ilə görünür.
- **Köhnə "Qış süfrəsi":** 25 dekabr – 7 yanvar arasında hamıya pulsuz verilən süfrə əvvəlki kimi qalır.

## Əsas sessiyanın etməli olduqları

Bunlar menyu, çayxana, oyun sonu və hesab fayllarına toxunur, mən bu fayllara toxunmadım. Hər biri kiçik, sadəcə əlavə olunan dəyişiklikdir. Mövsüm **15 dekabrda** başlayır, ona görə 1-ci və 2-ci addım Play yoxlamasından əvvəl lazımdır.

1. **Hesab bağlantısı (vacib, Novruz üçün də eynidir).**
   - Hesab fayllarına iki sorğu növü əlavə etmək lazımdır:
     - `SeasonStatus` → `/rest/v1/rpc/get_season_status`
     - `SeasonClaim` → `/rest/v1/rpc/claim_season_rewards`
   - Hər ikisinə `SendDailyRequest`-də icazə vermək lazımdır.
   - Sonra `DominoSeason.h`-da `DOMINO_SEASON_ACCOUNT_KINDS` 1 edilməlidir.
   - Bu edilməsə ekran sadəcə "mövsüm tezliklə açılır" deyir.
2. **Menyuda "Mövsüm" düyməsi.** `GetSubsystem<UDominoSeasonSubsystem>()->ShowSeason()` çağırır.
3. **Menyuda geri sayım lenti.** Hər saniyə bunu göstərmək kifayətdir:
   ```cpp
   DominoSeason::CountdownBanner(Season->GetStatus(), DominoSeason::ServerNow(Season->GetStatus()))
   ```
   Boş gələndə lenti gizlətmək lazımdır.
4. **Qələbədə fişəng.** Oyun sonu ekranında, qələbə olanda:
   ```cpp
   DominoSeason::WinFlourish(Season->GetStatus()) == TEXT("fireworks")
   ```
   olarsa mövcud konfetti və ya hissəcik effekti oynadılır. Mövsüm bitəndə boş qaytarır, effekt özü dayanır.
5. **Çayxana bəzəkləri.** `DominoSeason::ActiveCafeDecor(Status)` bu açarları qaytarır:
   - `snowfall`: bütün mövsüm boyu pəncərədən qar yağır;
   - `frost_windows`: 1-ci mərhələdə pəncərələrə qar naxışı düşür;
   - `yolka`: 2-ci mərhələdə künc yolkası;
   - `garland`: 3-cü mərhələdə masanın ətrafında çələng;
   - `snow_globe`: 4-cü mərhələdə qar qlobusu.

   Çayxana səhnəsində bu açarlara görə müvafiq aktor görünən edilməlidir. Model hələ yoxdursa, açarı sadəcə nəzərə almamaq olar.
6. **Masada çay və şirniyyat.** `DominoTableProps::FromInventory`-yə `BaseTablePropKey` sətri əlavə olunmalıdır (Novruz hesabatındakı sətirdir).
7. **Build və testlər.**
   - Unreal build edilməli və `Dominonline.Season.*` testləri işlədilməlidir. İndi 8 test var, yeni olanı `Dominonline.Season.NewYear`-dir.
   - Sonra sahibin icazəsi ilə `db push`: əvvəl Novruz miqrasiyası (`20261202300000`), sonra Yeni il miqrasiyası (`20261202500000`).

## Yoxlanılanlar

- Yeni il serveri (`run-local-season-newyear.cjs`): **6/6 keçdi**. Yoxlanılanlar:
  - tarixlər, Novruzla toqquşmamaq və mağaza siyahısı;
  - xal qazanmaq, qonaqların xal ala bilməməsi və Bazar günü bonusu;
  - 25 səviyyənin hamısı;
  - keçidin alınması və keçid mükafatlarının sonradan götürülməsi;
  - süfrə və daş arxası taxmaq;
  - 4 birlik mərhələsi və qar qlobusu;
  - mövsüm bitəndən sonra keçidin satılmaması və sikkənin geri qayıtması;
  - Yeni ildən sonra menyunun Novruzu elan etməsi.
- Novruz serveri (`run-local-season.cjs`): **10/10 keçdi**. Testə bir sətir əlavə etdim ki, real tarixdən asılı olmasın, yəni 15 dekabrdan sonra da keçsin.
- İqtisadiyyat auditi (`run-local-economy-audit.cjs`): **418 keçdi, 0 xəta**.
- C++ hissəsi yazıldı, amma build edilmədi. Yeni avtomatik test `Dominonline.Season.NewYear` bunları yoxlayır:
  - geri sayım və onun mətni;
  - fişəng;
  - çayxana bəzəkləri;
  - Bazar günü bonusunun mətni;
  - server saatı;
  - mövsüm ekranındakı sətirlər.

## Dəyişən fayllar

- Yeni: `supabase/migrations/20261202500000_new_year_season.sql`
- Yeni: `supabase/tests/run-local-season-newyear.cjs`
- Dəyişdi:
  - `supabase/tests/run-local-season.cjs`: bir sətir, digər mövsümlər söndürülür;
  - `DominoSeason.h` və `.cpp`: yeni mövzu sahələri və köməkçi funksiyalar;
  - `DominoSeasonWidget.h` və `.cpp`: geri sayım sətri, mövsümə görə birlik başlığı, bonus günü mətni;
  - `DominoSeasonTest.cpp`: yeni test;
  - `DominoTextCatalogAdsUi.inl`: 4 yeni tərcümə.

## Lazım olan rəsm və səs işləri

Heç biri gözlənilmir. İndi hamısı mövcud modellər və rənglərlə işləyir.

- **Daş arxası naxışları (5):** qar dənəsi, çələng işıqları, fişəng, qızıl gecəyarısı, birlik çələngi.
- **Masa bəzəkləri (4):** kiçik yolka, masa çələngi, hədiyyə qutuları, qar qlobusu (içində kiçik çayxana).
- **Çayxana səhnəsi:**
  - pəncərədə qar yağma effekti;
  - pəncərə qar naxışı;
  - künc yolkası;
  - masa ətrafında çələng.
- **Stəkanlar:** Şaxta Baba (qırmızı-ağ) və Qar Qız (mavi-gümüşü) armudu stəkanının naxışı. İndi rənglə verilir.
- **Süfrə toxumaları (2):** qarlı süfrə, qırmızı-qızılı bayram süfrəsi. İndi rənglə verilir.
- **Nişan ikonları (2):** "Yeni il 2027" və "Qar naxışı".
- **Fişəng və konfetti effekti.** Qələbədə 1–2 saniyəlik.
- **Musiqi:** `new_year_cafe`, qış çayxana musiqisi.

## Yüklənəcək hazır modellər və toxumalar

Bu siyahı `Docs/NEW_YEAR_ART_RESEARCH_GEMINI.md` sənədinə əsaslanır. Mən heç nə yükləmədim. Əsas sessiya yükləyib lisenziyanı özü yoxlamalıdır.

**Əsas qayda:** yaşıl masa üzü (felt) təmiz qalır.
- Masa üzünün üstündə qar, hissəcik və ya parıltı olmur.
- `snowfall` yalnız pəncərədən çöldə görünür.
- Bəzəklər masanın kənarına və otağa qoyulur.
- Fişəng qələbə ekranında oynayır, daşların üstündə yox.

**Ən az zəhmətlə ən çox bayram hissi verən sıra:**

1. **Yeni il daş arxaları:** yalnız material və toxuma dəyişir. Hər naxış üçün 512 px toxuma: `qar`, `chelenk`, `fishenq`, `qizil_gece`, `birlik_chelenk`. Yükləmə lazım deyil.
2. **Çələng işıqları (`garland`, masa çələngi):**
   - Mühərrikdə qurulur: bir xətt (spline) və onun üzərində çoxaldılan 24 üçbucaqlıq lampalar.
   - Material özü işıq saçır (emissive). Ayrıca işıq mənbəyi lazım deyil.
   - Yükləmə lazım deyil. Lazım olsa: Kenney Holiday Kit, https://www.kenney.nl/assets/holiday-kit (CC0, yoxlanılıb).
3. **Pəncərə qar naxışı (`frost_windows`) və çöldə yüngül qar (`snowfall`):**
   - Pəncərə şüşəsi üçün material, çöldə kiçik Niagara qar effekti.
   - Toxumalar:
     - https://ambientcg.com/view?id=Snow001 (CC0, səhifədə yoxlanmalıdır);
     - https://polyhaven.com/a/snow_02 (CC0, səhifədə yoxlanmalıdır).
4. **Yolka (`yolka`, `decor_new_year_yolka`):** Kenney Holiday Kit, https://www.kenney.nl/assets/holiday-kit (CC0, yoxlanılıb). Hədiyyə qutuları (`decor_new_year_hediyye`) də bu dəstdən götürülə bilər.
5. **Şaxta Baba və Qar Qız stəkanları:** mövcud armudu stəkan modelinə yeni material və naxış qoyulur. Yükləmə lazım deyil.
6. **Qələbədə fişəng və konfetti (`fireworks`):**
   - Niagara-da sadə dördbucaqlı hissəciklər.
   - Tədqiqatdan gözəl fikir: qızılı buta yarpaqları və nar rəngli qığılcımlar.
   - Yükləmə lazım deyil.

**Sonrakı, ikinci dərəcəli işlər:**
- **Naringi:**
  - Kenney Food Kit, https://kenney.nl/assets/food-kit (CC0);
  - və ya Quaternius, https://quaternius.com/packs/ultimatefood.html (CC0).
  - Lisenziyanı səhifədə yoxlamaq lazımdır.
- **Nar:** https://polyhaven.com/a/food_pomegranate_01 (CC0). Ən aşağı detallı variantı götürüb toxumanı 512 px-ə kiçiltmək lazımdır.
- **Şəkərbura:** pulsuz hazır model yoxdur. Təxminən 600 üçbucaqlıq sadə aypara formalı model yığmaq lazımdır.
- **Qar qlobusu:** etibarlı pulsuz model tapılmadı. Sadə şar və içində kiçik çayxana, ucuz şəffaf material.
- **İstifadə etməyin:**
  - Polygonal Mind "LOWP - Christmas" adında CC0 yazılsa da, səhifədə CC BY 4.0 deyir.
  - Yoxlanılmamış Sketchfab və Poly Pizza modelləri.

**Yaxşı fikir, sonraya:** çayxananın arxa divarında televizor. Orada "23:59 → 00:00" geri sayımı və Alov qüllələri üzərində fişənglər göstərilir. Menyu lentinin əvəzinə və ya onunla birlikdə ola bilər, ekranı doldurmur.

## Əlavə ideyalar (edilməyib)

- **Gecəyarısı oyunu:** 31 dekabr 23:30–00:30 arasında bitən oyun "Gecəyarısı oyunçusu" nişanı verir.
- **Xalça üstündə hədiyyə:** dosta pulsuz "Yeni il təbriki" göndərmək. Yalnız şəkil, sikkəsiz.
- **Kompüter rəqiblərin geyimi:** mövsüm vaxtı kompüter rəqiblərin adının yanında Şaxta Baba papağı ikonu.
- **Çayxana radiosu:** 31 dekabrda menyuda sakit "saat 12-ni vurur" səsi.
- **Qış nağılı:** hər bölmə açılanda mövsüm ekranında bir cümləlik kiçik hekayə. Məsələn: "Çayxananın qocası yolkanı bəzəyir…"

## Bilinən məhdudiyyətlər

- Menyu, çayxana və oyun sonu ilə bağlı görüntülər (geri sayım lenti, fişəng, qar, yolka) yuxarıdakı 3–5-ci addımlar edilmədən görünməyəcək. Hazır olan budur: bu görüntülər üçün lazım olan məlumat və funksiyalar, bir də mövsüm ekranındakı geri sayım.
- Hesab bağlantısı (1-ci addım) edilməsə mövsüm ekranı ümumiyyətlə məlumat almayacaq.
- Server miqrasiyası `db push` edilməsə mövsüm başlamayacaq. 15 dekabrdan əvvəl edilməlidir.
