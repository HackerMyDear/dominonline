# MASTER 9.9 — Operator təlimatı

Tarix: 2026-10-21. Alətlər hazırdır; bu mərhələdə canlı hesab girişi, cihaz quraşdırması və ya yeni deploy icra edilməyib.

## Hazırlıq — KEÇİB (PASS)

- TypeScript yoxlaması keçdi. Tam backend dəsti: 131/131; bunlardan 15-i yeni MASTER 9.9 sınağıdır. Lokal real qayda mühərriki ilə matç tamamlanır; bu, canlı staging nəticəsi deyil.
- Windows PowerShell 5.1.26100.9711 və PowerShell 7.6.5: hərəsində 39 lokal sintaksis/köməkçi sınağı keçdi. Birləşdirilmiş və ayrıca launcher surətləri hər dəfə 8 gizli prompt və bir məxfi stdin ötürməsi ilə sınaqdan keçirildi.
- Mövcud 9.2 üçün PS5.1 UTF-8 stdin, 69 sübut sxemi yoxlaması və 9 launcher ssenarisi keçdi.
- Staging bundle yoxlaması: 105874 bayt, sıfır test importu. Worker kodu və konfiqurasiyası dəyişdirilmədi; deploy yoxdur.
- Android APK üçün yalnız lokal preflight hər iki PowerShell versiyasında keçdi: SHA-256, ARM64/SDK36 paket məlumatları, imza, 25 staging source izolyasiya yoxlaması. Cihaza ADB əmri göndərilmədi.

## Birləşdirilmiş canlı sınaq — HƏLƏ YOXLANMAYIB (UNTESTED)

PowerShell açın və layihə qovluğuna keçin:

```powershell
Set-Location 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\run_master99_live_verification.ps1
```

Dörd hesabın email və şifrəsini yerli gizli prompt-lara daxil edin. Sıra: əvvəldən təyin olunmuş staging hesabları 1–4. Məlumatları çata, skriptə, `.env` faylına və ya əmr arqumentlərinə yazmayın. Azərbaycan hərfləri və digər UTF-8 simvolları dəstəklənir. Wrapper məlumatları bir dəfə alır; ardıcıl iki sınaq üçün yalnız yaddaşda saxlayır və ayrı müvəqqəti giriş sessiyaları yaradır.

Sınaq yalnız `https://dominonline-multiplayer-staging.poslandika.workers.dev` və Supabase `hlqwjmijgnodkrzsabpm` ilə işləyir. Digər staging müştərilərini bağlayın. Əvvəl və sonra Cloudflare istifadəsinə baxın: 70% xəbərdarlıq, 85% dayanma həddi; monitorinq manuallar olaraq operatorun məsuliyyətindədir.

Əvvəl mövcud 13-check dəsti işləyir. Keçməsə, yeni matç başladılmır. Keçərsə, ikinci otaqda 4 real hesab oturacaq seçir, hazır olur, target=3 matçı başlayır və gedişlər avtomatik oynanır. Hər aşkarlanmış raund sonunda HTTP snapshot-ları və bütün 4 WebSocket yayımı müqayisə edilir. İctimai `lastRound.players` yalnız `{seat, points, pips}` daşımalıdır. Hər hesab yalnız öz şəxsi əlini almalıdır; əllər hesabatda saxlanmır. `initial13.hands` rəqəm sayğacıdır, kart siyahısı deyil.

Başlamış matçdan çıxış endpoint-i yoxdur; alət aktiv rezervasiyanı azad etmək üçün minimum target-li matçı sona çatdırır. Raund sınağının vaxt limiti 20 dəqiqədir; birləşdirilmiş proses 30 dəqiqə ilə məhdudlaşdırılır. Normal halda bitməsini gözləyin. Kəsilmə/xəta zamanı `cleanupState=UNRESOLVED` görünərsə, avtomatik yenidən başladıb otaqları artırmayın; hesabatdakı staging otağını araşdırın. Terminal zorla bağlanarsa və ya Ctrl+C ilə kəsilərsə, yekun cleanup ölçülə bilməz və ilkin `run_not_completed` hesabatı qala bilər; bunu da yoxlanmalı yarımçıq icra sayın. Naməlum/itmiş create cavabında otaq ID-si məlum olmaya bilər. Alət heç bir admin purge və admission-secret dəyişməsi etmir.

Birləşdirilmiş icra iki ardıcıl otaq yaradır. Mövcud limitlər: bir owner üçün 2 create/10 dəqiqə və 6/gün, bütün staging üçün 12/gün. Limit xətasında alət limiti dəyişmir və create əməliyyatını avtomatik təkrarlamır.

Yalnız yeni raund sınağını ayrıca işlətmək lazım olarsa, birləşdirilmiş əmrin əvəzinə:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\run_master99_live_round_privacy_check.ps1
```

Əsas hesabat: `MASTER_9_9_LIVE_VERIFICATION_REPORT.md`. Hər icranın ayrıca JSON və hesabat surəti: `Saved\Master9_9\Live-<UTC>-<id>\`. Xətalar yalnız sabit phase/category/code, sayğac və təhlükəsiz HTTP/network kodları ilə saxlanır. Şifrə, email, JWT, refresh token, ticket, şəxsi əl və raw server cavabı yazılmır. Yalnız alətin yeni auth sessiyaları `scope=local` ilə logout edilir.

Bu bir kompüterdən dörd hesabla protokol sınağıdır. Dörd müstəqil şəbəkədə Unreal gameplay nəticəsi deyil. Canlı PASS yalnız real icradan sonra yarana bilər.

## HONOR quraşdırma və müşahidə — HƏLƏ YOXLANMAYIB (UNTESTED)

HONOR Magic5 Pro-da USB debugging aktiv edin, USB ilə qoşun, cihazdakı RSA icazəsini təsdiqləyin. Bu əmr məlum Development APK-nı yoxlayır, quraşdırır, tətbiqi açır və 300 saniyə ərzində yalnız təmiz diaqnostik kodları toplayır:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\install_and_verify_android.ps1 -CollectSeconds 300
```

Bir neçə cihaz varsa, əvvəl `adb devices -l` ilə öz cihazınızı seçin və əlavə `-Serial 'CIHAZ_SERIALI'` verin. Heç bir cihaz/çoxsaylı qeyri-müəyyən cihaz olduqda alət dayanır. Mövcud qeyri-Development paket aşkarlanarsa onu əvəz etmir. `install -r` istifadə edilir; uninstall, data reset, bütün logların silinməsi, screenshot və sessiya fayllarının çəkilməsi yoxdur.

Quraşdırmadan sonra şifrəni yalnız telefonun tətbiqində daxil edin. Sınaq müddətində staging login, sign out, offline qonaq oyunu, daş sürüşdürmə/önbaxış, sonra authenticated online/reconnect yoxlayın. Qonaq rejimi yalnız offline bot oyunudur; onlayn avtorizasiyanı keçmir. Sonda hər bənd üçün terminalda yalnız `P` (uğurlu müşahidə), `F` (xəta), yaxud `U` (yoxlanmayıb) yazın. Bunlar operator bəyanatıdır; log callback-i gameplay PASS sübutu sayılmır.

Standart artefakt: `Saved\Master9_8\AndroidDevelopment_20261021T100614Z\Dominonline-arm64.apk`, 210054305 bayt, versiya 1.0/code 1, package `com.YourCompany.Dominonline`.

SHA-256: `DD027C64499CAAE5E18324AB9871AD317A18F1840B9F7FCA59988B03BF59CCD3`.

Alət məhz bu audit olunmuş staging APK baytlarına bağlıdır. Başqa APK üçün audit və hash pin-in nəzərdən keçirilməsi lazımdır. Mənbə üzrə əlavə 25 yoxlama APK-nın öz auditini əvəz etmir; pin 9.8 build sübutu ilə əlaqəni saxlayır.

Yalnız lokal yoxlama, quraşdırmadan:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\install_and_verify_android.ps1 -PreflightOnly
```

Nəticə: `Saved\Master9_9\Android-<UTC>-<id>\ANDROID_VERIFICATION_REPORT.md`, `android-verification.json`, faktiki capture olarsa `sanitized-events.log`. Raw logcat sətirləri diskə yazılmır; yalnız sabit hadisə kodları və Boolean readiness bayraqları çıxarılır. `Tool workflow: PASS` quraşdırma/toplama mərhələsini bildirir; login, guest, drag və reconnect ayrıca statuslardır. Tətbiq sonda açıq qalır; test hesabından normal çıxış edin.

Production, pilot, billing, Supabase migration və XP/Coin yazılması bu alətlərin əməliyyatlarına daxil deyil. Cari Worker-də matç nəticəsi yalnız staging DO outbox-da qalır; reward persistence bloklanır. Yeni Android build və ya Cloudflare deploy edilməyib.
