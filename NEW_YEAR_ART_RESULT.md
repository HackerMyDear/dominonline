# Yeni il 2027: çayxana bəzəkləri və şəkərbura (nəticə)

Tarix: 2026-12-02. Commit, push, deploy, db push və paketləmə **edilməyib**.

## Qısaca
- Çayxana artıq bayram görünüşündədir: işıqlı yolka və altında hədiyyələr var. Divarlarda yanıb-sönən girland asılıb. Pəncərələrdən qar yağır, şüşələrdə şaxta naxışı var. Menyu masasında qar kürəsi dayanır.
- Mövsümün şəkərburası masada öz modeli ilə görünür: boşqabda üç şəkərbura.
- Bütün testlər keçdi. Regressiya 65/65.

## Nə import edildi
Bütün fayllar `/Game/Art/V2/Seasonal/NewYear` qovluğundadır. Bu qovluq Android paketinə özü düşür, ini faylını dəyişmək lazım olmadı.

| Model | Ölçü | Üçbucaq | Haradan |
|---|---|---|---|
| Qar kürəsi `SM_NY_SnowGlobe` | 12 sm hündür | ~5000 | Rodin v2 |
| Şəkərbura `SM_NY_Shekerbura` | 3 şəkərbura (~7,5 sm) + 15,6 sm boşqab | ~4300 | Rodin |
| Yolka `SM_NY_Yolka` | 1,8 m | ~1000 | Blender-də özüm qurdum |
| Hədiyyələr `SM_NY_Gifts` | 3 qutu | 168 | özüm qurdum |
| Lampa, məftil, pəncərə kartı | kiçik | 2–40 | özüm qurdum |

- **Qar kürəsi.** Şüşə ayrıca material yuvasına çıxarıldı (`M_NY_Glass`). Bu material şəffafdır, kənarlarında yüngül parıltı var. Ona görə ev və yolka içəridən görünür. İçəridəki qaranlıq dib ağ qarla örtüldü. Kürənin arxa tərəfi Rodin modelində yarımçıqdır, amma kamera tərəfdən görünmür.
- **Teksturalar.** Qar kürəsi 1024, şəkərbura 512 ölçüsündədir. Normal xəritələr Unreal formatına çevrildi.
- **Materiallar mobil üçün sadədir:**
  - Rodin modelləri: 3 tekstura, metal yoxdur.
  - Lampalar: işıqsız (unlit) emissive. Hər lampa öz ritmi ilə yanıb-sönür.
  - Pəncərə: gecə səması və iki qat yağan qar, işıqsız.
  - Şaxta: şəffaf maska.
- **Skriptlər:**
  - `ArtSource/Blender/Scripts/create_new_year_props.py` (Blender)
  - `ArtSource/Blender/Scripts/import_new_year_props.py` (Unreal)
- **Lisenziyalar:** `ArtSource/NewYear/LICENSES.md`.

## Bəzək harada görünür (açar → yer)
Bəzəkləri `DominoSeasonCafeDecor.h/.cpp` faylları idarə edir. Mövsüm statusu dəyişəndə özü yenilənir: `OnSeasonChanged` hadisəsinə qulaq asır və `ActiveCafeDecor` açarlarını oxuyur. Mövsüm yoxdursa, heç nə yüklənmir.

- `snowfall`: hər iki yan pəncərədə gecə səması və yağan qar.
- `frost_windows`: pəncərə çərçivələrindən içəri doğru şaxta naxışı.
- `yolka`: arxa divarda, mərkəzi xalçanın solunda dayanır. Üstündə 44 isti işıq var, altında hədiyyələr. Menyu kadrının solunda görünür.
- `garland`: arxa və yan divarların yuxarısında rəngli lampalı sallaq girlandlar (80 lampa).
- `snow_globe`: menyuda böyük masanın küncündə, çay stəkanının yanında dayanır. Oyun başlayanda masadan çay şkafının üstünə keçir.
- **Masa qorunur.** Oyun vaxtı heç bir bəzək masanın üstünə və lövhəyə düşmür. Bunu test yoxlayır.
- **Ümumi yük:** ~13 min üçbucaq, 13 çəkiliş (draw call). Əlavə işıq mənbəyi yoxdur.

## Şəkərbura masada
Bunun üçün yeni DB migration lazım olmadı.
- `DominoTableProps.cpp`-də mövsüm əşyalarının öz modelləri üçün kiçik siyahı var. Hazırda orada yalnız `snack_new_year_shekerbura` var.
- Oyunçunun öz masasında artıq şəkərbura modeli görünür.
- Serverə əvvəlki kimi `snack_sugar_bowl` göndərilir, çünki Worker yeni açarı tanımır. Deploy etmək olmazdı, ona görə belə saxladım.

## Kodda dəyişikliklər
- **Yeni fayllar:**
  - `Source/Dominonline/DominoSeasonCafeDecor.h`
  - `Source/Dominonline/DominoSeasonCafeDecor.cpp`
  - `Source/Dominonline/DominoSeasonCafeDecorTest.cpp`
- **`DominoPlayerController.cpp`:** 3 kiçik dəyişiklik.
  - bir include əlavə olundu;
  - V2 kafe yarananda bəzək aktoru yaradılır;
  - öz masamız üçün `FromInventory(..., true)` çağırılır.
- **`DominoTableProps.h/.cpp`:**
  - `FromInventory`-yə `bOwnSeasonArt` parametri əlavə olundu;
  - `HasOwnSeasonArt` funksiyası əlavə olundu.
- Main sessiyanın fayllarına (`DominoMainMenuWidget.*`, `DominoCafeMenu.cpp`, `DominoMatchEndWidget.*`, `DominoSeason.*`) **toxunmadım**.

## Testlər
| Yoxlama | Nəticə |
|---|---|
| Build `DominonlineEditor Win64 Development` | Uğurlu |
| `run_automation_filter.ps1 -Filter Dominonline.Season -Name NewYearDecor -Rendered` | 12/12 keçdi (o cümlədən yeni `NewYearDecor.Layout`, `.Shekerbura`, `.Rendered`) |
| Eyni filtr, render olmadan | 11/11 |
| `validate_master108_theme.ps1 -Suite Regression` | **65/65** |
| `Dominonline.TableProps` | 1/1 |
| Yeni materialların kompilyasiya xətası | 0 |

## Şəkillər
Qovluq: `Saved/NewYearDecor/Rendered_20261202_084650/`
- `01_Menu.png`: menyu. Solda işıqlı yolka və hədiyyələr görünür, masada qar kürəsi.
- `02_Match.png`: oyun masası yuxarıdan. Şəkərbura boşqabı görünür, lövhə boşdur.
- `03_Corner.png`: yolka, girlandlar və divarlar yaxından.

## Qalan işlər
1. **Telefonda yoxlanmayıb.** Android/ES3.1 rejimində baxmaq lazımdır. `validate_master108_theme.ps1 -Suite ES31` işlədilmədi.
2. **Başqa oyunçular şəkərburanı görmür.** Onlar hələ şəkər qabını görür. Hamı görsün deyə üç şey lazımdır:
   - Worker-də `TableProps.ts` snack siyahısına açarı əlavə etmək;
   - `verify_table_props` yoxlamasını uyğunlaşdırmaq;
   - deploy etmək.

   Bunun üçün sahibin icazəsi lazımdır.
3. **Kenney Holiday Kit yüklənmədi.** Avtomatik qoruyucu yükləməni blokladı, çünki sayt brauzer sessiyası istəyir. Yolka, hədiyyə və girland ona görə Blender-də quruldu. Lisenziya problemi yoxdur.
4. **Lampaların rəngi solğundur.** Kafenin işıqlandırması lampaları pastel göstərir: isti, yumşaq işıq kimi. Daha parlaq rəng istənsə, `M_NY_Bulb`-da `Intensity` parametrini qaldırmaq kifayətdir.
5. **Bəzək mükafat götürmə həftəsində də qalır.** `ActiveCafeDecor` yalnız `bHasSeason` yoxlayır. Ona görə bəzək mükafat götürmə həftəsində də görünəcək (25 yanvara qədər). İstənsə, `DominoSeason.cpp`-də `bEarning` şərti əlavə etmək olar. O fayl main sessiyanındır.
