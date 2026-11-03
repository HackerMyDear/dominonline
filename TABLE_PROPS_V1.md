# Masa əşyaları v1 (içki, çərəz, qəlyan) — 2026-11-03

## Qərarlar (istifadəçi defoltları təsdiqlədi)

- Hər oyunçunun masada şəxsi zonası var: **içki** sağ əlin yanında, **çərəz** sol əlin yanında, **qəlyan** isə kreslonun sağında, yerdə. Hər slotda bir əşya olur. Bu qayda backend-də `player_equipped_cosmetics(user_id, category)` ilə artıq təmin olunur.
- Heç nə taxılmayıbsa, içki yerində pulsuz armudu çay (`SM_Ref_ArmuduTea`) görünür. Çərəz və qəlyan yerləri boş qalır.
- Real brend adı və loqo yoxdur. Kola əvəzinə **Qara Kola**, Fanta əvəzinə **Portağal**, Red Bull əvəzinə **Şimşək**.
- Botlarda masa canlı görünsün deyə təsadüfi əşyalar var. Seçim matç sessiyası ərzində sabitdir.
- Masa örtüyü və daş dəsti (`table_prop`) otağı açan oyunçunun seçimi olacaq. Bu, v1.1 işidir.
- Oyun içində hədiyyə iki cür olacaq: müvəqqəti (yalnız həmin matçda) və daimi. Bu, faza C-dir.

## Kataloq (`supabase/migrations/20261103140000_table_props_catalog.sql`)

| Açar | Ad | Slot | Səv. | Coin | Mesh |
|---|---|---|---:|---:|---|
| (heç nə) | Armudu çay | içki | — | pulsuz | SM_Ref_ArmuduTea |
| drink_classic_tea | Çay dəsti | içki | 1 | 250 | SM_TP_Drink_TeaSet |
| drink_lemon_tea | Limonlu çay | içki | 2 | 150 | SM_TP_Drink_LemonTea |
| drink_ayran | Ayran | içki | 2 | 200 | SM_TP_Drink_Ayran |
| drink_turkish_coffee | Türk qəhvəsi | içki | 3 | 300 | SM_TP_Drink_TurkishCoffee |
| drink_cola | Qara Kola | içki | 5 | 500 | SM_TP_Drink_Cola |
| drink_orange_soda | Portağal | içki | 5 | 500 | SM_TP_Drink_OrangeSoda |
| drink_energy | Şimşək | içki | 8 | 900 | SM_TP_Drink_Energy |
| snack_sugar_bowl | Qənd qabı | çərəz | 1 | 100 | SM_TP_Snack_SugarBowl |
| snack_semichka | Tum qabı | çərəz | 6 | 600 | SM_TP_Snack_Semichka |
| snack_nuts | Fındıq-qoz | çərəz | 7 | 700 | SM_TP_Snack_Nuts |
| snack_lokum | Lokum | çərəz | 9 | 900 | SM_TP_Snack_Lokum |
| prop_hookah_classic | Klassik qəlyan | qəlyan | 10 | 2500 | SM_TP_Hookah_Classic |
| prop_hookah_copper | Mis qəlyan | qəlyan | 14 | 4000 | SM_TP_Hookah_Copper |
| prop_hookah_gold | Qızılı qəlyan | qəlyan | 18 | 7500 | SM_TP_Hookah_Gold |
| prop_hookah_royal | Şah qəlyanı | qəlyan | 20 | 12000 | SM_TP_Hookah_Royal (premium, 9.8k üçbucaq, LOD1 40%) |

Səviyyə əyrisi 20-yə qədər uzadılıb: 6=520 … 10=1100 … 20=3250 XP. 1–5-ci səviyyələrin həddləri dəyişmir. Migration keşdəki səviyyələri yenidən hesablayır.

## Assetlər

- **Generator:** `ArtSource/Blender/Scripts/create_table_props.py`. Hər prop bir mesh-dir, bir material slotu var, 260–1500 üçbucaqdır və kölgə salmır.
- **Önizləmə:** `preview_table_props.py`, nəticə `Saved/TableProps/table_props_preview.png`-dədir.
- **Import:** `import_table_props.py` yalnız tam Editor-da işləyir. Assetlər `/Game/Art/V2/TableProps/`-a düşür, nəticə `Saved/TableProps/ImportResult.json`-dadır.
- **Material:** bütün proplar üçün bir material var, `M_TP_VertexColor`. Rəng vertex RGB-dən gəlir. Vertex A səthi təyin edir: 0 cilalı metal, 1 mat səthdir. Tekstur yoxdur, ES3.1 üçün ucuzdur.

## Kod

- **`DominoTableProps.h/.cpp`:** açardan slota və mesh-ə xəritə, yerləşmə (V2: Local -X, Left -Y, Across +X, Right +Y), inventardan loadout, bot loadout-u və `ADominoTablePropPresenter` (4 oturacaq × 3 slot).
- **`DominoPlayerController`:** `UpdateTablePropPresentation` presenter-i hər presentation tick-də yeniləyir. Oyunda mühitin daxili `HeroTea`/`LocalTea` stəkanlarını gizlədir, əsas menyuda onları saxlayır.
- **Test:** `Dominonline.TableProps.Rules`.

## Fazalar

- **A (bu iş, Claude):** kataloq, 14 asset, slot sistemi, öz loadout-un, botlar.
- **B (Codex):** onlayn rəqiblərin loadout-u. Hazırda uzaqdakı insan oyunçularda armudu çay görünür.
- **C:** oyun içində hədiyyə: avatara toxun, sonra "Çay göndər". Lazım olanlar:
  - müvəqqəti, sayla satılan əşya (`is_stackable` + `quantity`);
  - matç id-si ilə bağlanan RPC;
  - masada çatdırılma animasiyası;
  - hədiyyə mesajı üçün söyüş filtri.
- **D:** masa örtüyü və daş dəsti, `table_prop` kateqoriyası (otağı açan seçir).

## Yoxlama (2026-11-03)

- `DominonlineEditor Win64 Development` build: PASS (`-MaxParallelActions=2`; paralel build PCH yaddaş limitinə çatırdı).
- Automation 20/20 PASS: `TableProps.Rules`, `CafeV2.*` (18), `DominoGameFlow`. `Inventory.Unit` 5/5 PASS. `Inventory.Live/Manual` NullRHI-də viewport tələb etdiyinə görə FAIL olur. Bu mövcud vəziyyətdir və bu dəyişikliklə bağlı deyil.
- Render: `GAME002B.Rendered.Review` PASS, `Saved/GAME002B/Rendered_20261103_110017`. Bot proplarının hamısı keçədədir, zəncirə və rəfə dəymir.
- Tapılıb düzəldilən iki problem:
  - vertex rəngləri sRGB export olunduğu üçün tünd rənglər ağarırdı, indi `colors_type='LINEAR'`;
  - yan oturacaqların propları taxta kənarda qalırdı, indi inset 15/22 sm-dir.
- Editor import-dan sonra çıxışda çökür (exit -1073741819). Paketlər ondan əvvəl saxlanır, `ImportResult.json`-da status PASS-dır.

## Backend (2026-11-03, istifadəçinin icazəsi ilə)

- Migration əvvəlcə rollback içində sınandı: 14 prop, maksimum səviyyə 20. Sonra `db push --linked --skip-vault` ilə production-a (`cgrwidizrbruqaturueb`) tətbiq olundu.
- Rollback testləri: admin_progression 48, inventory 52, gifting 49, rewards 61, hamısı PASS.
- Köhnə sabit dəyərlər yeniləndi: maksimum səviyyə 5 → 20, kataloq 6 → 16 əşya.
- Yoxlama: production-da 14 table prop var, maksimum səviyyə 20-dir. Hazırda 5-dən yuxarı səviyyədə profil yoxdur, çünki heç kimin 520 XP-si yoxdur.

## Hələ yoxlanmayıb

- ~~Qəlyanın yeri~~ (2026-11-04): hər qəlyan sahibinin sağ əlində, yerdə olur, dörd qəlyan dörd küncü tutur. Render `Saved/TableProps/Rendered_20261103_202502`. Sol oyunçunun qəlyanı oyunçu kamerasının kadrından kənarda qalır.
- Oyunçunun öz taxdığı əşya real hesabla görünüşdə yoxlanmayıb. Unit testdə `FromInventory` yoxlanıb.
- Fiziki Android-də görünüş və performans yoxlanmayıb.

## Premium: Şah qəlyanı (2026-11-03)

- **Model:** `royal_hookah()` funksiyası, `create_table_props.py`-də.
  - Kəsikli yaqut kristal vaza, 12 qızılı filigran zolaq, 3 qızılı kəmər və 12 yaqut.
  - Mina və qızıldan gövdə: 26 daş-qaş, onlardan 8-i mavi tac daşıdır.
  - Dalğalı qızılı nimçə, üstündə maşa.
  - Gil kasa, onun üstündə havalandırmalı qızılı qapaq və yaqut düymə.
  - İki hörmə dəri şlanq, hər birində qızılı halqalar və daş-qaşlı müştük.
- **Ölçü və büdcə:** 40×54×80 sm, LOD0 təxminən 9,8 min üçbucaq, LOD1 40% (ekran ölçüsü 0,3-dən aşağı olanda).
- **Önizləmə:** `Saved/TableProps/royal_closeup.png`.
- **Kataloq:** migration `20261103160000_royal_hookah.sql`, yalnız istifadəçinin icazəsi ilə push olunur. Worker kataloquna (`Backend/.../TableProps.ts`) Codex əlavə edib.

## Faza B-nin inteqrasiyası (Claude, Codex hesabatından sonra)

- `DominoTransportTest.cpp`-də `DominoSeatCosmetics.h` include-u çatışmırdı. Unity build bunu gizlədirdi.
- **GameMode reqressiyası:** `DisconnectedTableProps` sinfin ortasına əlavə olunmuşdu. Bundan sonra `CafeV2.AuthoritativeHandBarrier` və `BothEndsAuthoritativePlacement` testləri pozuldu, ikincisi editor-u çökdürürdü. Eksperiment göstərdi ki, səbəb yaddaş düzülüşüdür.
  - Üzv sinfin sonuna köçürüldü. Mövcud ofsetlər dəyişmir və hər iki test keçir.
  - Kök səbəb, ən çox ehtimalla, uğursuz PCH build-lərindən qalan qarışıq obyektlərdir. Bu, 100% sübut olunmayıb.
- **`DominoReplication` testi:** `ServerSetTableProps` RPC-si net driver-i olmayan test dünyasında dispatch olunmur.
  - Yoxlama məntiqi `ADominoPlayerState::TrySetClientTableProps`-a çıxarıldı. RPC onu çağırır, test də onu birbaşa yoxlayır.
- **Nəticə:** TableProps, Transport, DominoReplication, CafeV2 və GameFlow testləri 25/25 PASS.
