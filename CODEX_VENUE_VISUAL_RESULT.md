# Məkanların mobil görünüşü

20 noyabr 2026. Unreal-da çəkilmiş oyun kadrlarında hər üç məkanın çöl mənzərəsi və əsas masadakı daşlar görünür.

| Məkan | Görünüş | LOD0 üçbucaq, səma daxil | Material | Məkan teksturaları | Chunk | Redaktor faylları |
|---|---|---:|---:|---|---:|---:|
| Atelye | Qarlı karnizlər, fənərli küçə, qış səması və isti ağac parketi | 59 831 | 4 | 1 × 1024 × 1024, parket rəngi | 101 | 7,34 MiB |
| Göl Sahili | Geniş pəncərələrdən görünən firuzəyi su, şamlar və dumanlı dağ silsiləsi | 53 975 | 3 | 0 | 102 | 1,98 MiB |
| Nar Həyəti | Alatoran səma, işıqlı dam xətti, tağlar və fəvvarə | 53 976 | 4 | 0 | 103 | 2,08 MiB |

Səma hər məkanın öz modelinə daxildir. Səth rəngləri, istiqamətli gün işığı və yaxın həndəsənin yaratdığı kölgə modelin təpə rənglərinə yazılıb. Bu üsul otaqdakı rəng müxtəlifliyini az materialla saxlayır. Atelyedə parket ayrıca tekstura və düzgün miqyaslı UV ilə işləyir.

Otaq mövcud fon işıqlandırma kanalından istifadə edir. Əsas masada daşların və yaşıl parçanın oxunaqlılığı üçün hər əlavə məkanda yalnız bir kiçik radiuslu, kölgəsiz isti işıq var. İşıq məkan aktyoruna aiddir və klassik kafeyə qayıdanda sönür. Əsas masa, stullar, oyun kamerası və qaydalar üçün mövcud aktivlər istifadə olunur.

## Yoxlama

- DominonlineEditor Win64 Development yığımı uğurlu oldu.
- Venues və MainMenu avtomatlaşdırma filtrində 8/8 test keçdi. [Test hesabatı](Saved/Automation/VenuesVisual/Report/index.json)
- Dominonline.Venues.Rendered.Review testində 1/1 keçdi. Test əvvəlcə oyun kamerasından, sonra hər əlavə məkan üçün ayrıca yoxlama kamerasından kadr çəkir. [Render hesabatı](Saved/Automation/VenuesRendered/Report/index.json)
- Aktivlər ayrıca Unreal prosesində diskdən yenidən yükləndi. Üçbucaqlar, material bağlantıları, tekstura ölçüləri və PAL etiketlərinin chunk nömrələri yoxlanıldı. [Aktiv ölçmələri](ArtSource/Venues/verify_report.txt)

## Ekran görüntüləri

| Məkan | Oyun kamerası | Çöl mənzərəsi |
|---|---|---|
| Klassik kafe | [Masa](Saved/Venues/Rendered_20261120_104909/00_Classic.png) | — |
| Atelye | [Masa](Saved/Venues/Rendered_20261120_104909/01_Atelye.png) | [Qış küçəsi](Saved/Venues/Rendered_20261120_104909/01_Atelye_Exterior.png) |
| Göl Sahili | [Masa](Saved/Venues/Rendered_20261120_104909/02_GolSahili.png) | [Göl və dağlar](Saved/Venues/Rendered_20261120_104909/02_GolSahili_Exterior.png) |
| Nar Həyəti | [Masa](Saved/Venues/Rendered_20261120_104909/03_NarHeyeti.png) | [Həyət və damlar](Saved/Venues/Rendered_20261120_104909/03_NarHeyeti_Exterior.png) |

Masa kadrları 19 noyabrın əvvəlki çəkilişi ilə müqayisə edildi. Həmin çəkilişdə yalnız masa bucağı olduğuna görə çöl görünüşü son çəkilişdəki üç əlavə kadrda ayrıca qiymətləndirildi. [Əvvəlki kadrlar](Saved/Venues/Rendered_20261119_175232/)

Redaktor fayllarının həcmi Content/Venues daxilində ölçülüb. Yüklənəcək pakların ölçüsü, telefonun real kadr sürəti və ekrandakı son görünüş Claude-un hazırlayacağı Android test yığımında yoxlanmalıdır.
