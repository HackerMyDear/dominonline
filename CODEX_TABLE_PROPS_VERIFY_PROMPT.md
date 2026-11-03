# Codex — Masa əşyaları: açıq qalan yoxlamalar

Dominonline, UE 5.8, C++, `D:\Games\Unreal Projects\Dominonline`. Əvvəlcə `TABLE_PROPS_V1.md` və `TABLE_PROPS_B_REPORT.md`-ni oxu. Faza B commit olunub (`d9e3e16`). İndiki iş əsasən **yoxlamadır**. Kod yalnız sınağın işləməsi üçün lazım olsa dəyişdirilir.

## Tapşırıqlar (bu ardıcıllıqla)

1. **Unreal build və testlər.** Əvvəlcə `DominonlineEditor Win64 Development` build edilməlidir (`-MaxParallelActions=2`). PCH xətası `C3859`/`C1076`/`1455` çıxsa, eyni əmri təkrarla. Sonra bu testlər işlədilməlidir: `Dominonline.TableProps`, `Dominonline.Transport`, `Dominonline.DominoReplication`, `Dominonline.CafeV2`, `Dominonline.DominoGameFlow` (`-NullRHI`).
2. **Worker sınaqlarının vaxt limiti.** `Backend/CloudflareMultiplayerPoC`-də gateway sınağında Miniflare 90 saniyədə hazır olmur. İki klientlik WebSocket loopback isə 40 saniyədə nəticə vermir. Logları `Saved/TablePropsB/worker-final.log` və `worker-loopback-timeout.log`-dadır.
   - Səbəbi tap: port, hazırlıq siqnalı, build addımı və ya asılan proses. Düzəlt.
   - Sınaqları sona qədər işlət, qarışıq klient versiyaları da daxil. Köhnə klient loadout olmayan əvvəlki formatı almalıdır.
   - Arxada qalan `workerd`/`node` proseslərini bağla.
3. **UDP loopback.** `tools/validate_master5_loopback.ps1` və `tools/validate_master7_loopback.ps1`-i işlət. Hər iki klient bir-birinin loadout-unu görməlidir. Reconnect-dən sonra loadout bərpa olunmalıdır.
4. **Render yoxlaması.** Yeni fayl yarat: `Source/Dominonline/DominoTablePropsRenderedTest.cpp`, test adı `Dominonline.TableProps.Rendered.Review`.
   - Fayl `GAME002B.Rendered.Review` nümunəsi üzrə qurulur.
   - Dörd oturacağa məcburi loadout ver. Local: `prop_hookah_royal`. Left: `prop_hookah_gold`. Across: `prop_hookah_copper`. Right: `prop_hookah_classic`. Hər oturacağa fərqli içki və çərəz ver.
   - Ən azı iki kadr çək: oyunçu kamerası və yuxarıdan masa görünüşü. Kadrları `Saved/TableProps/Rendered_<tarix>/`-a yaz.
   - Skrinşotlara özün bax və hesabatda yaz:
     - qəlyanlar yerdə, kreslonun yanındadır, masanın içinə, divara və kameranın önünə girmir;
     - içki və çərəz masanın üstündədir, daşlara dəymir;
     - Şah qəlyanının rəngləri düzdür (tünd yaqut, qızılı), ağarma yoxdur.
   - Problem görsən, yalnız `DominoTableProps::Placement`-in sabitlərini dəyiş. `DominoTablePropsTest`-in sərhəd yoxlamalarını da yenilə.
   - Run: `-game -d3d11`.
5. **Worker deploy hazırlığı. Production-a deploy etmə.** `wrangler deploy --dry-run` işlət, bundle ölçüsünü və xəbərdarlıqları yaz. Production deploy üçün dəqiq əmri və geri qaytarma addımını hesabata yaz. Deploy-u Claude istifadəçinin icazəsi ilə edəcək.
6. **Android (könüllü).** `adb devices`-də cihaz varsa:
   - Android paketini mövcud skript və ya konfiqurasiya ilə yığ və quraşdır;
   - botlarla bir matç aç;
   - `adb` ilə skrinşot götür və FPS və ya stat logunu yaz.
   Cihaz yoxdursa, bunu "HƏLƏ YOXLANMAYIB" bölməsinə yaz.

## Davam (Claude yoxlamasından sonra, 2026-11-03 19:00)

1–4-cü addımlar PASS-dır. Hesabatda 5-ci və 6-cı addımlar, dəyişdirilən fayllar və "HƏLƏ YOXLANMAYIB" bölməsi yoxdur. Bunları tamamla. Əlavə olaraq:

- **Qəlyan toqquşması.** `Saved/TableProps/Rendered_20261103_142420/02_Overhead.png`-də Left (Qızılı) və Across (Mis) qəlyanları eyni küncdə yan-yana, bir-birinə dəyəcək məsafədədir.
  - `Placement`-də Across-un qəlyan tərəfini və ya məsafəsini elə dəyiş ki, dörd qəlyan arasında ən azı 45 sm boşluq olsun. Heç biri oyunçu kamerasının önünə (Local–Left aşağı-sol küncü) düşməməlidir.
  - `DominoTablePropsTest`-ə dörd oturacağın qəlyanları arasında minimum məsafə yoxlaması əlavə et.
  - Render testini yenidən işlət, yeni kadrlara bax.

## Qaydalar

- Production-a heç nə etmə: Supabase push, `wrangler deploy` və production hesablarına giriş qadağandır. Real hesab parolu istifadə etmə, yalnız loopback və fixture.
- git reset/clean/stash və commit yoxdur.
- Toxunma: `supabase/`, `ArtSource/`, `Content/`, HUD/menyu widget-ləri, `DominoGameMode.h`. `DominoGameMode.h`-də yeni üzv sinfin **sonuna** əlavə olunur, ortaya əlavə yaddaş düzülüşünü pozdu.
- Hesabatı `TABLE_PROPS_VERIFY_REPORT.md`-yə yaz:
  - hər addım üçün PASS/FAIL, log yolu və əmr;
  - dəyişdirilən fayllar;
  - "HƏLƏ YOXLANMAYIB" bölməsi.
