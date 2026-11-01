# Mocap və öz səslərimiz: plan (2026-11-01)

Status: **gözləmədə**. Videonu və səsləri istifadəçi özü çəkib yazacaq. Fayllar gəlməyincə bu sahədə iş başlamır.

## 1. Rəqiblərin daş oynama animasiyası: telefon videosu ilə mocap

### Niyə dəyişirik
Bu problemləri `A_V2_PlayDomino` ilə `create_table_clearance_animations.py` faylında və `ADominoCharacterPresentation::TriggerConfirmedTilePlay` funksiyasında gördüm:
- Animasiya prosedurdur və cəmi 0.9 s çəkir. Sağ əl hər dəfə eyni sabit nöqtəyə gedib qayıdır.
- Əl daşın qoyulacağı yerə getmir. Daş 0.42 s-də ovucdan ayrılır və masada öz yerinə tək sürüşür.
- Barmaqlar daşı tutmur. Daş açıq ovucun altına bərkidilib.
- Daşı götürmə anı yoxdur. Daş birinci kadrda artıq əldədir.
- Animasiya Mature skeleti üçün qurulub və hər üç personaj onu eyni şəkildə oynayır.

### Necə çəkilir (istifadəçi)
- Telefon ştativdə və ya bir yerə söykənmiş olsun, 45° bucaq altında. Bədənin yuxarı hissəsi və hər iki qol kadrda tam görünsün. İşıq yaxşı olsun, fon sadə.
- Masa arxasında oturun. Qarşınızda real domino daşları olsun.
- Hər klipin əvvəlində və sonunda 1–2 s sakit oturun. Hər hərəkəti 2–3 dəfə çəkin.
- Videonu AI mocap xidmətinə yükləyib FBX çıxarın, məsələn Rokoko Video və ya DeepMotion. Faylları `ArtSource/Animation/Mocap/` qovluğuna qoyun.

### Lazım olan hərəkətlər (hər biri 5–10 s)
| # | Klip | Nə edilir |
|---|---|---|
| M1 | `Play_Left` | Qarşıdakı daşlardan birini götürüb masanın **sol** ucuna qoymaq, sonra əli geri çəkmək |
| M2 | `Play_Center` | Eyni hərəkət, masanın **ortasına** qoymaq |
| M3 | `Play_Right` | Eyni hərəkət, masanın **sağ** ucuna qoymaq |
| M4 | `Think` | Düşünmək: daşlara baxmaq, çənəni ovuşdurmaq |
| M5 | `Pass` | Keçmək: əli masaya yüngülcə vurmaq və ya başı yelləmək |
| M6 | `Win` | Əl qazanılanda sevinmək (qısa) |
| M7 | `Lose` | Əl uduzulanda narazılıq (qısa) |
| M8 | `Shuffle` (istəyə bağlı) | Daşları masada qarışdırmaq |

### Fayllar gələndən sonra (Claude + Codex)
1. Unreal IK Retargeter ilə animasiyaları CC_Base skeletinə köçürmək (Young / Mature / Elder).
2. Barmaq tutma pozasını ayrıca əlavə etmək. Video mocap barmaqları zəif tutur.
3. Runtime hand IK: əl daşın həqiqətən qoyulacağı uca getməlidir.
4. Daşı baş və şəhadət barmağı arasına bərkitmək. Daş buraxılma anı animasiyadakı notify ilə uyğunlaşdırılır, sabit 0.42 s olmur.
5. Hər qoyuluş üçün M1/M2/M3-dən daşın getdiyi uca görə birini seçmək. Personaja görə sürəti dəyişmək: gənc daha tez, yaşlı daha yavaş.
6. Testlər: render kadr ardıcıllığı və mobil ES3.1 performansı.

## 2. Öz səslərimiz

Səsləri istifadəçi özü yazır və `ArtSource/Audio/Custom/` qovluğuna qoyur. Fayl adı səsin nə olduğunu bildirməlidir, məsələn `das_qoyma_1.wav`. Hər hərəkət üçün 2–3 variant yazmaq yaxşıdır.

Mövcud yerlərin hər biri `/Game/Audio/V2/SW_V2_*` asset-idir:

| Oyunda | İndiki asset |
|---|---|
| Daş masaya düşür | `DominoPlaced_A/B/C` |
| Daşı seçmək | `TileSelect` |
| Düymə klik | `UIClick` |
| Səhv hərəkət | `InvalidAction` |
| Keç | `Pass` |
| Əl qazanıldı / uduzuldu | `HandWin` / `HandLoss` |
| Daşları qarışdırmaq / yerləşdirmək | `ShuffleScrape` / `ShuffleSettle` |
| Növbə sənindir | `YourTurn` |
| Son 5 saniyə | `TimerTick` |
| Çayxana fonu | `CafeAmbience` (indi Freesound #789044, CC BY 4.0) |

Səslər gələndən sonra Claude bunları edir:
- səsləri kəsir və səviyyəsini bərabərləşdirir;
- mono-ya çevirir, başda və sonda klik qalmamasını təmin edir;
- import edir;
- hər faylın hansı yerə getdiyini cədvəllə göstərir;
- testləri işə salır.

Yeni səs növləri üçün (məsələn, çay süzmək) harada çalınacağı koda əlavə edilir.
