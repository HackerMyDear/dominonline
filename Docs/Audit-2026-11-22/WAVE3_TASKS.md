# Audit — 3-cü dalğa: Android qrafika (2.1) + Firebase telemetriya (2.5)

Tarix: 22.11.2026. İcraçı: **Gemini 4 Neon**. Yoxlayan: Supervisor.
Ümumi qaydalar: commit/push/paketləmə (APK/AAB) **etmə**; build `-NoUBA`, maks 2 paralel, ilişsə PCH-ı `cat` ilə keşə al. Nəticəni `RESULT_GEMINI_CLIENT.md`-ə `## Wave 3 — <ID>` başlığı ilə əlavə et.

## Qərarlar (Opus, istifadəçi səlahiyyət verib)
- **2.1:** `Config/Android/AndroidEngine.ini`, `Config/DefaultDeviceProfiles.ini` və `DominoCafeEnvironmentV2.*` faylları indi redaktə oluna bilər. Bu fayllarda istifadəçinin commit edilməmiş işi var — **onu silmə və geri qaytarma**, yalnız üstünə əlavə et. Hər faylda nə əlavə etdiyini RESULT-da dəqiq göstər.
- **2.5:** Sentry yox, **Firebase** (istifadəçinin seçimi — hesab var). Crashlytics (NDK daxil) + Google Analytics. Android birinci. iOS sonra.
- `DominoVenues.*`, `DominoCharacterPresentation*`, `Dominonline.cpp`, `DominoAutoMove*` — yenə toxunma.

## G4 (2.1) — Android qrafika
Öz analizini (`RESULT_GEMINI_CLIENT.md` → G4) icra et:
1. `Config/Android/AndroidEngine.ini` → `[/Script/Engine.RendererSettings]`: `r.GenerateMeshDistanceFields=False`, `r.Substrate=False`. Əvvəlcə layihədə Substrate-only material node (`Substrate*BSDF` və s.) istifadə olunmadığını yoxla (`Content/` .uasset axtarışı, ya da editor commandlet). Varsa — `r.Substrate`-ı dəyişmə, RESULT-da yaz.
2. `domino.MobileLocalLightTier` CVar (0=Low: 2 işıq, 1=Mid: 4, 2=High: hazırkı dəst) — `DominoCafeEnvironmentV2.cpp`. Default (CVar verilməyibsə) = 2, yəni hazırkı görünüş dəyişmir.
3. `Config/DefaultDeviceProfiles.ini`: `Android_Low` → 0, `Android_Mid` → 1, `Android_High` və mövcud xüsusi profillər → 2. Mövcud profil sətirlərini saxla.
4. Test: CVar dəyəri üzrə aktiv işıq sayını yoxlayan automation testi. Windows görünüşü dəyişməməlidir.

## G12 (2.5) — Firebase Crashlytics + Analytics (Android)
Hazır olanlar:
- Firebase layihəsi: `dominonline-az`. Android app qeyd olunub: package `com.poslandika.dominonline`, App ID `1:708228696595:android:07faf5b519220f4fb98de6`.
- `Config/Firebase/google-services.json` endirilib və `.gitignore`-dadır. Repoya düşməməlidir; fayl yoxdursa build Firebase-siz davam etməlidir (warning, xəta yox).

İş:
1. Mövcud UPL üslubunda (`Source/Dominonline/*_Android.xml`, AdMob necə qoşulubsa) yeni `DominoFirebase_Android.xml`: Gradle-ə `com.google.gms.google-services` və `com.google.firebase.crashlytics` plugin-ləri, Firebase BoM, `firebase-crashlytics-ndk`, `firebase-analytics`. `google-services.json`-u `Config/Firebase/`-dən gradle app qovluğuna kopyala. Versiyaları AdMob/Play services asılılıqları ilə uyğunlaşdır (dublikat class/version konfliktini yoxla).
2. NDK simvolları: `firebase.crashlytics.nativeSymbolUploadEnabled true` + `unstrippedNativeLibsDir` UE-nin unstripped `.so` yoluna. Upload yalnız Shipping/Release paketləmədə.
3. C++ körpü (`DominoTelemetry.h/.cpp`, yalnız Android-də aktiv, digər platformalarda no-op):
   - `SetUserId(Supabase UUID)` login-dən sonra — e-poçt/ad **yox**.
   - `Log(breadcrumb)`: venue yüklənməsi, online qoşulma, matç başlanğıcı/sonu, transport və nəticə xətaları.
   - `RecordNonFatal(code, message)` server xətaları üçün.
   - Analytics event-ləri: `match_start`, `match_end` (mode, won), `tutorial_*` yox (hələ yoxdur), `coin_claim`, `online_join_failed`.
   - Dev üçün `dom.TelemetryTestCrash` console əmri (yalnız `!UE_BUILD_SHIPPING`).
4. Gizlilik: Analytics `ad_personalization` / `ad_user_data` consent default-ları AdMob UMP consent-i ilə uyğunlaşdır; consent yoxdursa Analytics collection off.
5. Test: Windows-da no-op körpünün unit testi; Android üçün **kompilyasiya** (`Build.bat DominonlineGame Android Development -NoUBA`) — paketləmə yox. Gradle yoxlaması paketləmə tələb edirsə, RESULT-da "telefonda yoxlanmalı" kimi qeyd et.

## İstifadəçi addımları (heç kim icra etməsin — RESULT-da siyahıla)
- Firebase Console → layihədə Google Analytics bağlıdırmı yoxla (yoxdursa aktiv et).
- İlk paketləmə + telefonda test crash → Crashlytics panelində görünməsi.
- Play Console → Data safety: "Crash logs", "Diagnostics", "App interactions".
- `Web/privacy` səhifəsinə Firebase bəndi (Codex/Opus sonra edə bilər).
