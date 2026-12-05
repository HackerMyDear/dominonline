# Novruz mövsümü (plan bəndi 12): nəticə

Tarix: 2026-12-01. Heç nə commit, push, deploy və ya `db push` olunmayıb.

## Qısaca nə edildi

- **Mövsüm sistemi verilənlə işləyir.** Mövsümün adı, başlama və bitmə tarixi, pillələri və hədiyyələri cədvəldə saxlanır. Gələcək mövsüm ("Bakı gecələri") üçün kod yazmaq lazım deyil, sadəcə yeni sətirlər əlavə olunur. Test bunu da yoxlayır.
- **Novruz 2027 yolu:**
  - 30 pillə var, hər pillə 120 XP-dir.
  - Pulsuz yolda 11 hədiyyə, bayram keçidi yolunda 11 hədiyyə var.
  - Hamısı yalnız görünüşdür, oyunda üstünlük vermir.
- **XP oynamaqdan gəlir:**
  - Onlayn matçı bitirmək 20 XP, qələbə üstəgəl 15 XP.
  - Kompüterlə matçı bitirmək 10 XP, qələbə üstəgəl 5 XP.
  - Hər gündəlik tapşırıq 25 XP.
  - Matçlardan gündə ən çox 300 XP qazanmaq olar. Bu, "farm" etməyin qarşısını alır.
  - **Çərşənbə bonusu:** hər çərşənbə axşamı (Bakı vaxtı ilə) XP də, gündəlik limit də iki qat olur. Bu, Novruzun dörd çərşənbəsi ilə bağlı fikirdir.
- **Bayram keçidi:**
  - Coin ilə alınan kosmetik əşyadır (2500 coin). Mağazanın adi alış yolundan istifadə edir, ona görə coin yalnız `apply_coins` ilə çıxılır.
  - Keçidi sonra alan oyunçu da əvvəl keçdiyi pillələrin keçid hədiyyələrini götürə bilir.
  - Mövsümdən kənar vaxtda keçidi almaq olmur. Server alışı geri qaytarır və coin də geri qayıdır.
- **Birgə məqsəd: "Kafeni birlikdə bərpa edək".**
  - Bütün oyunçuların bitirdiyi hər matç ümumi sayğaca 1 əlavə edir. Limitdən sonra oynanan matçlar sayılmır.
  - Üç mərhələ var:
    - 5 000: "Qapıya səməni qoyuldu", hədiyyəsi "Birlik səmənisi" nişanı.
    - 15 000: "Samovar yenidən qaynadı", hədiyyəsi "Birlik samovarı" masa bəzəyi.
    - 40 000: "Çayxana bayram işıqlarına büründü", hədiyyəsi "Birlik naxışı" daş arxası.
  - Mərhələ dolanda mövsümdə ən azı bir dəfə oynamış hər kəs hədiyyəni götürə bilir.
- **Qonaq və banlı oyunçular** nə XP qazanır, nə hədiyyə götürür.
- **Tarixlər:**
  - XP 2027-02-23 (Su çərşənbəsi) ilə 2027-03-31 arasında qazanılır.
  - Hədiyyələri 2027-04-14-ə qədər götürmək olar.
- **Oyunda:**
  - Yeni "Mövsüm" ekranı var. Orada pillə zolağı, bugünkü XP, kafe sayğacı, səhifələnən hədiyyə siyahısı (sürüşdürmə yoxdur), "Götür (n)" və "Bayram keçidi" düymələri var.
  - Mağazada mövsüm hədiyyəsi üçün "oynayaraq qazanılır" yazılır, keçid vaxtından kənar satılmır.
  - Alınmış süfrələr (Kəlağayı, Tirmə) menyudakı köhnə "süfrə" düyməsinin dövrəsinə öz-özünə əlavə olunur.

## Hədiyyə pillələri

| Pillə | Pulsuz | Bayram keçidi |
|---|---|---|
| 1 | Novruz 2027 nişanı | Bayram xonçası (masa bəzəyi) |
| 3 / 4 | Səməni yaşılı (ad rəngi) | Yel çərşənbəsi daşları |
| 5 / 7 | Bayram armudusu (çay) | Naxışlı bayram stəkanı |
| 8 / 10 | Şəkərbura boşqabı | Tonqal adı (parlayan) |
| 11 / 13 | Su çərşənbəsi daşları | Bayram paxlavası |
| 14 / 16 | Səməni (masa bəzəyi) | Xonça şamları |
| 17 / 19 | Qoğal boşqabı | Torpaq çərşənbəsi daşları |
| 20 / 22 | Od çərşənbəsi daşları | Kosa nişanı |
| 24 / 25 | Kəlağayı süfrə | Tirmə süfrə |
| 27 / 28 | "Baharın müjdəçisi" titulu | "Xonça ustası" titulu |
| 30 | Kiçik tonqal (masa bəzəyi) | Qızıl Novruz daşları (parıltılı) |

Bütün say və tarixləri sonradan bir `UPDATE` ilə dəyişmək olar: `season_definitions`, `season_tiers`, `season_community_stages`.

## Fayllar

**Server (yeni)**
- `supabase/migrations/20261202300000_novruz_season.sql`:
  - yeni cədvəllər, kataloq əşyaları və 4 yeni kateqoriya (`tile_back`, `table_cloth`, `table_decor`, `season_pass`);
  - XP triggerləri (`online_match_participants`, `offline_matches`, `daily_task_claims` üzərində);
  - keçidin satış qoruyucusu;
  - RPC: `get_season_status()` və `claim_season_rewards()`.
  - `record_online_match_result` yenidən yazılmayıb.
- `supabase/tests/run-local-season.cjs`: PGlite testi.

**Oyun (yeni)**
- `Source/Dominonline/DominoSeason.h/.cpp`: protokol, hesablamalar və `UDominoSeasonSubsystem`.
- `Source/Dominonline/DominoSeasonWidget.h/.cpp`: "Mövsüm" ekranı.
- `Source/Dominonline/DominoSeasonTest.cpp`: 7 avtomatlaşdırma testi (`Dominonline.Season.*`).

**Oyun (dəyişdi)**
- `DominoSeasonalEvents.h/.cpp`: alınmış mövsüm süfrələri süfrə dövrəsinə qoşulur.
- `DominonlineInventoryTypes.h/.cpp`: əşyanın mövsüm açarı, keçid olub-olmaması və satış vaxtı oxunur.
- `DominonlineInventorySubsystem.h/.cpp`: keçidin satış vaxtı yoxlanır, süfrələr ötürülür.
- `DominonlineInventoryWidget.cpp`: mövsüm etiketləri; keçid üçün "Seç" düyməsi göstərilmir.
- `DominoTextCatalogAdsUi.inl`: 29 yeni sətir (ingiliscə açar, azərbaycanca tərcümə, UTF-8).

## Necə yoxlamaq

```powershell
node supabase/tests/run-local-season.cjs Saved/GoogleSignin/pglite-deps
```
```powershell
node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
```

**Nəticə (2026-12-01):**
- Mövsüm testi: 10/10 PASS.
- Economy audit: 418 passed, 0 failed.
- bring-friend, daily-rewards və friend-rivalry testləri də yaşıldır (triggerlər onlara toxunmur).

Unreal testləri yazılıb, amma build olunmayıb (qayda belədir). Əsas sessiya belə işə salmalıdır:
`Automation RunTests Dominonline.Season` və `Dominonline.Seasonal`, `Dominonline.Inventory`.

## Əsas sessiyanın etməli olduğu işlər

1. **Hesab sorğularını qoşmaq.** Bu fayllar mənim deyildi, ona görə toxunmadım.
   - `DominonlineAccountServices.h` faylında `EDominonlineAccountRequest`-ə `SeasonStatus, SeasonClaim` əlavə et.
   - `DominonlineAccountServices.cpp` → `Endpoint()`:
     ```cpp
     case EDominonlineAccountRequest::SeasonStatus: return TEXT("/rest/v1/rpc/get_season_status");
     case EDominonlineAccountRequest::SeasonClaim: return TEXT("/rest/v1/rpc/claim_season_rewards");
     ```
   - `UDominonlineAccountSubsystem::SendDailyRequest` icazə siyahısına bu iki növü əlavə et.
   - `DominoSeason.h` faylında `DOMINO_SEASON_ACCOUNT_KINDS` dəyərini `1` et. Bundan sonra subsystem göndərişi özü qurur. O vaxta qədər ekranda "Mövsüm tezliklə açılır" yazılır, xəta olmur.
2. **Menyuda düymə.** Ana menyu və ya kafe menyusunda "Mövsüm" düyməsi lazımdır. O, `GetGameInstance()->GetSubsystem<UDominoSeasonSubsystem>()->ShowSeason()` çağırmalıdır. Pillə hazır olanda düymədə nöqtə göstərmək üçün `DominoSeason::ClaimableCount(Status)` istifadə et.
3. **Mövsüm içkiləri və şirniyyatlarını masada göstərmək.**
   - `DominoTableProps::FromInventory` naməlum açarları atır.
   - Bir sətir əlavə et: `DominoSeason::BaseTablePropKey(Item, BaseKey)` true qaytarırsa, `Out.Get(Slot) = BaseKey` yaz.
   - Bu halda bayram armudusu çay dəstinin modeli ilə, şəkərbura şəkər qabının modeli ilə və s. görünür. İstəsən `TintFor` ilə rəng də ver.
4. **Kafenin bəzənməsi.** `DominoSeason::CafeDecorLevel(Status)` 0-dan 3-ə qədər qaytarır. Ana menyu kafesi hər mərhələdə bir bəzək göstərə bilər: səməni, samovar, işıqlar.
5. **Build və testlər.** Build et və `Dominonline.Season.*` testlərini işə sal.
6. **Server.** `db push` yalnız sahibin icazəsi ilə edilir.

## Lazım olan rəsm və səs

Hələ heç biri yoxdur. Kod rəssamı gözləmir: hər şey indiki modellər və rənglərlə işləyir.

- **Daş arxaları (6 ədəd):** Su, Od, Yel, Torpaq, Qızıl (parıltılı), Birlik. Hər biri üçün naxışlı tekstura və ya material lazımdır. Hazırda yalnız `metadata.tint` rəngi var. Daş arxasının render hissəsi hələ yoxdur, `DominoSeason::TileBackPattern` hazırdır.
- **Masa bəzəkləri (masanın ortasında):** səməni (qırmızı lentli), bayram xonçası, xonça şamları, kiçik tonqal, mis samovar. Bunlar üçün yeni mesh və masada yeni yer (`table_decor`) lazımdır.
- **Süfrələr:** Kəlağayı (buta naxışlı) və Tirmə teksturası. Hazırda rəng çalarları ilə işləyir.
- **İçki və şirniyyatlar:** bayram armudusu, naxışlı stəkan, şəkərbura, qoğal, paxlava. Hazırda çay dəsti, limonlu çay, şəkər qabı və lokum modelləri ilə göstərilir.
- **Nişan ikonları:** Novruz 2027, Kosa, Birlik səmənisi.
- **Musiqi:** `theme.music = "novruz_cafe"`. Mövsüm üçün kafe musiqisi lazımdır (məsələn, yumşaq tar və ya kamança). Sahib öz səslərini yazır, bax `MOCAP_AND_CUSTOM_AUDIO_PLAN.md`.

## Əlavə fikirlər (hələ edilməyib)

- **Tonqal üstündən tullanmaq:** çərşənbə axşamı matçı qazananda masada qısa tonqal effekti çıxsın.
- **Kosa-kosa:** bayram həftəsində kompüter rəqibinin adı "Kosa", ikincisinin adı "Keçəl" olsun (yalnız ad və avatar).
- **Qulaq falı:** Novruz gecəsi menyuda bir dəfə təsadüfi xoş söz çıxsın ("Bu il daşın düz gələcək").
- **Yumurta döyüşdürmək:** dostla oynanan matçdan sonra kiçik zarafat animasiyası.
- **Səməni böyüyür:** oyunçunun səmənisi hər pillədə bir az böyüsün (eyni bəzək, 3 ölçü).
- **Papaq atmaq:** dostun qapısına papaq atmaq kimi pulsuz "bayram təbriki" göndərmək. Bu, mövcud masa hədiyyəsi sistemi ilə edilə bilər.
- **Bakı gecələri (iyul):** eyni sistemlə Bulvar, Qız qalası işıqları, "Bakı gecəsi" süfrəsi. Sadəcə yeni sətirlər əlavə olunur.

## Bilinən məhdudiyyətlər

- Birgə sayğac tək bir sətirdir. Hər matçda bu sətir yenilənir. Hazırkı oyunçu sayında problem deyil. Oyunçu çox artsa, saymağı hissələrə bölmək olar.
- Gündəlik limit Bakı vaxtı ilə gecə yarısı sıfırlanır.
- Mövsüm hədiyyələri `level_reward` mənbəyi ilə verilir (istinad `season:<açar>:<yol>:<pillə>`). Ona görə köhnə yoxlama qaydalarını dəyişmək lazım olmadı.
