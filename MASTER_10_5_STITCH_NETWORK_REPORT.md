# MASTER 10.5 — Stitch UI və Android şəbəkəsi

> **SUPERSEDED FOR DEVICE USE:** Later physical Android testing revealed a black 3D world with the manual exposure lock in this APK. Network/package PASS results below do not establish rendering correctness. Use [the exposure hotfix report](MASTER_10_5_EXPOSURE_HOTFIX_REPORT.md) for the corrected build and mobile-rendering evidence.

Tarix: 23 oktyabr 2026. Hədəf: Unreal Engine 5.8.3, Android arm64, ASTC, Development APK.

**Yekun: APK yığımı və paket auditi KEÇİB (PASS). 18 native test və 19 paket yoxlaması keçib. Fiziki Android-də canlı şəbəkə və oyun HƏLƏ YOXLANMAYIB (UNTESTED). Yığımı bloklayan açıq maneə qalmayıb.**

Statuslar: **KEÇİB (PASS)** — göstərilən sübut çərçivəsində yoxlanılıb; **BLOKLANIB (BLOCKED)** — tələb olunan addım maneəyə görə tamamlanmayıb; **HƏLƏ YOXLANMAYIB (UNTESTED)** — icra sübutu yoxdur. Mənbə, host və Win64 testləri Android cihazında canlı bağlantının sübutu sayılmır.

## Nəticə və nasazlıq barədə dəqiqləşdirmə

- **KEÇİB (PASS)** — Android Development üçün explicit Worker `https://dominonline-multiplayer-staging.poslandika.workers.dev` aktivdir. `DominoOnlineTransport.cpp` onu kompilyasiya zamanı seçir; `Config/Android/AndroidGame.ini` eyni Staging ünvanını saxlayır.
- **KEÇİB (PASS)** — Android staging Supabase provayderi `https://hlqwjmijgnodkrzsabpm.supabase.co` olaraq kompilyasiya pininə bağlıdır. Staging sessiyaları ayrıca AndroidKeyStore aliasları və SharedPreferences sahələrindən istifadə edir.
- **KEÇİB (PASS)** — köhnə `Docs/CLOUDFLARE_ONLINE_PRESENTATION.md` sənədinin MASTER 8 qeydlərinə cari konfiqurasiyanı izah edən qeyd əlavə edilib. Ünvanın əvvəldən olmaması faktı təsdiqlənməyib: mövcud Android Development kodunda staging pin artıq var idi.
- **KEÇİB (PASS)** — ilkin room sorğusu uğursuz olduqda transport Cloudflare rejimində qalırdı, adi create/join yolu isə UDP rejimi tələb edirdi. Yeni əl ilə təkrar cəhd bu vəziyyəti təmizləyib cari hesabın tokeni ilə yenidən başlayır.
- **KEÇİB (PASS)** — yenidən açılmış WebSocket-in autentifikasiyalı snapshot cavabını gözləyərkən vaxtından əvvəl əvəzlənməsi aradan qaldırılıb.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — əvvəlki Android-də “Onlayn şəbəkə bağlantısı tamamlana bilmədi” mesajının dəqiq ilkin səbəbi. Cihazdan həmin hadisənin diaqnostikası yoxdur; SSL handshake nasazlığı təsdiqlənmiş səbəb kimi təqdim edilmir.

## Transport və TLS

- **KEÇİB (PASS)** — HTTP sorğuları 15 saniyə timeout, room/ticket tamamlama watchdog-u 20 saniyə, socket açılışı 20 saniyə və snapshot gözləməsi 15 saniyə ilə məhdudlaşdırılır. Köhnəlmiş callback-lər generation yoxlaması ilə etibarsızlaşdırılır və sorğular ləğv edilir.
- **KEÇİB (PASS)** — uyğun müvəqqəti xətalarda `YENİDƏN CƏHD ET` düyməsi görünür, aktiv sorğu zamanı gizlənir. Çıxış etmiş və ya dəyişmiş hesabın əvvəlki sorğusu təkrarlanmır. Auth/security/nonmember xətaları təkrar cəhdlə keçilmir.
- **KEÇİB (PASS)** — həm admission, həm ticket cavablarında HTTP 408 və 5xx müvəqqəti xətalar kimi təsnif edilir. HTTP 429 üçün `Retry-After` saniyə və HTTP-date formatları gözlənilir; avtomatik yeni sorğu dövrəsi yaradılmır. Worker-in sadə `{error: code}` cavabı da tanınır. Açıq auth, security, access və membership qadağaları terminal qalır.
- **KEÇİB (PASS)** — ləğv olunan socket hələ qoşulmaqda olsa da callback-lər silinir, generation artırılır və Close növbəyə qoyulur. Bu, LWS-nin saxladığı socket-in sonradan callbacksiz açıq qalmasının qarşısını alır; OS səviyyəsində handshake-in dərhal dayandığını sübut etmir.
- **KEÇİB (PASS)** — Android UPL manifestə `INTERNET`, `ACCESS_NETWORK_STATE`, `usesCleartextTraffic=false` və `networkSecurityConfig` bağlayır. Cloudflare/Supabase domenləri üçün HTTPS/WSS sistem CA etibarı saxlanılır; özbaşına sertifikat qəbul etmə və açıq HTTP istisnası əlavə edilməyib.
- **KEÇİB (PASS)** — Unreal native curl/LWS ayrıca nəzərə alınıb: `n.VerifyPeer=True`, `bUsePlatformProvidedCertificates=True`, `bDisableCertValidation=False` AndroidEngine.ini-də açıq göstərilib.
- **KEÇİB (PASS)** — hostdan sertifikat yoxlaması açıq olmaqla Worker `/health` HTTP 200, Supabase `/auth/v1/health` HTTP 401 və Worker autentifikasiya qapısı HTTP 401 qaytardı. 401 cavabları bu identifikasiyasız sorğular üçün gözləniləndir. Sübut: `Saved/Master10_5/host-network-preflight.json`.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — fiziki Android cihazında native HTTPS/WSS handshake, login, token yenilənməsi, Wi-Fi/mobil şəbəkə keçidi və autentifikasiyalı oyun.

## Stitch ekranlarında qonaq rejimi

- **KEÇİB (PASS)** — Mağaza/İnventar, Turnirlər və Dostlar girişləri qonaq üçün aydın məlumat pəncərəsi göstərir: “Qonaq rejimində bu funksiya aktiv deyil” / “Not available in Guest mode”.
- **KEÇİB (PASS)** — birbaşa inventar/turnir girişləri, mutasiya, retry, polling, bildiriş və keçid yolları da qorunur. İzolyasiya edilmiş testlər qonaq əməliyyatları üçün RPC sayının sıfır olduğunu yoxlayır.
- **KEÇİB (PASS)** — mövcud sessiyanın profili/tokeni yoxlanarkən istifadəçi qonaq sayılmır. Formadakı yazı, seçimlər və sətirlər qorunur, hesab əməliyyatları müvəqqəti bağlanır və sessiya yoxlanması mətni göstərilir.

## Yığılmış APK və paket yoxlaması

- **KEÇİB (PASS)** — yekun BuildCookRun uğurludur, ExitCode 0; build/cook/stage/pak/package/archive 228.63 saniyədə tamamlanıb. Development, arm64-v8a, ASTC, daxili oyun datası olan vahid APK.
- **KEÇİB (PASS)** — artefakt: `Saved/Master10_5/AndroidDevelopment_20261023T042004Z/Dominonline-arm64.apk`.
- **KEÇİB (PASS)** — ölçü: **210,561,506 bayt** (təxminən 200.81 MiB). Paket: `com.YourCompany.Dominonline`, versiya `1.0` / code `1`, min SDK `26`, target SDK `36`, `debuggable=true`.
- **KEÇİB (PASS)** — APK SHA-256:

```text
2408236AF70D492F242E7A17925481E6F697E265299A79528D357759A667E0DE
```

Eyni qovluqda `Dominonline-arm64.apk.sha256` saxlanılıb. Əvvəlki `AndroidDevelopment_20261023T040444Z` ilkin namizəddir; yekun artefakt yuxarıdakı `042004Z` qovluğundadır.

- **KEÇİB (PASS)** — APK imzası `apksigner verify` ilə təsdiqləndi, ZIP CRC səhvsizdir. ZIP alignment və bütün 7 native kitabxananın ARM64 ELF64 / 16 KiB load alignment yoxlamaları keçdi.
- **KEÇİB (PASS)** — APK-dakı embedded OBB təzə stage ilə hash üzrə eynidir. Bütün 5 PAK/UCAS/UTOC konteyneri müqayisə olunub. Arxiv APK-sı `Binaries/Android/Dominonline-arm64.apk` ilə də eynidir.
- **KEÇİB (PASS)** — faktiki compiled manifestdə INTERNET/ACCESS_NETWORK_STATE icazələri, TLS-only network security resource-u və iki dəqiq staging domeni var. Native kitabxanada Worker/Supabase staging pinləri mövcuddur; paketdəki AndroidGame.ini də həmin Worker-i Staging kimi saxlayır.
- **KEÇİB (PASS)** — native `cacert.pem` sertifikat paketi faktiki APK-nın yoxlanmış PAK-ından çıxarılıb və engine-in sertifikat paketi ilə hash üzrə eynidir. AndroidEngine.ini-də peer/hostname sertifikat yoxlaması aktivdir; bu, cihazda handshake uğurunun ayrıca sübutu deyil.
- **KEÇİB (PASS)** — walnut səthlər, emerald kartlar və gold hərəkətlərdən istifadə edən Stitch native UI kompilyasiyaya daxildir. Epilogue Bold və Plus Jakarta Sans FontFace assetləri cook manifestindədir. Azərbaycan dili simvolları üçün şrift və fallback sistemi saxlanılıb. UI-nin əvvəlki Win64 render sübutları `Saved/StitchUI/Screens/` və `Docs/STITCH_ANDROID_UI.md`-dədir.
- **KEÇİB (PASS)** — Development QA widget və trigger markerləri APK-nın native kitabxanasındadır; Shipping izolyasiyası ayrıca graph/preprocessor sübutu ilə yoxlanılıb.
- **KEÇİB (PASS)** — faktiki paketdə `bShowVirtualJoystick=False`, `DefaultTouchInterface=None` saxlanılıb. Mənbədə `ActivateTouchInterface(nullptr)` mövcuddur və native touch/joystick testi keçib.
- **KEÇİB (PASS)** — manual exposure siyasəti və native testi keçib: `AEM_Manual`, min/max brightness `1`, premium exposure bias `1.85 EV`; əvvəlki `1.35 EV` üzərinə **+0.5 EV** artım. Fiziki Android-də faktiki görünüş ayrıca UNTESTED-dir.
- **KEÇİB (PASS)** — 310 mənbə/config/plugin/font faylının yığımdan əvvəl və sonra SHA-256 müqayisəsi dəyişiklik olmadığını təsdiqlədi.
- **KEÇİB (PASS)** — `tools/install_and_verify_android.ps1` yeni `042004Z` APK yoluna və yuxarıdakı SHA-256 pininə yeniləndi. `-PreflightOnly` keçdi: hash, paket metadata-sı, imza və staging mənbə izolyasiyası. Quraşdırma və launch icra edilməyib.

Paket auditinin 19 yoxlaması: `Saved/Master10_5/AndroidBuild_20261023T042004Z/apk-verification.json`. Build və Editor logları, mənbə hash manifesti və müqayisəsi eyni qovluqdadır. Installer preflight sübutu: `Saved/Master10_5/Android-20261023T042820Z-944b6da1279a49feb127f1b1441bd975/android-verification.json`.

Təkrar yoxlama, layihənin kök qovluğundan:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/validate_master105.ps1
python tools/verify_master105_apk.py --apk Saved/Master10_5/AndroidDevelopment_20261023T042004Z/Dominonline-arm64.apk --output-dir Saved/Master10_5/AndroidBuild_20261023T042004Z
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/install_and_verify_android.ps1 -PreflightOnly
```

Paket auditi cari təzə stage ilə müqayisə edir; başqa cook/stage əməliyyatı stage-i dəyişərsə, həmin müqayisə üçün uyğun stage yenidən hazırlanmalıdır.

## Yoxlama sübutları və sərhədlər

- **KEÇİB (PASS)** — Editor Development kompilyasiyası tamamlandı.
- **KEÇİB (PASS)** — yekun MASTER 10.5 seçimi: **18 test, 0 uğursuz** (12 warnings olmadan, 6 warnings ilə uğurlu). HTTP retry policy və qoşulmaqda olan socket-in ləğvi də ayrıca test edilib. Warnings qəsdən yaradılmış transport/auth nasazlıqları, qorunan qonaq keçidi və world-süz widget fixture-lərindən gəlir; Android cihazında uğurlu bağlantı mənasına gəlmir. Sübut: `Saved/Master10_5/Win64Validation/summary.json` və `Automation/index.json`. Transport testləri fake HTTP/response/socket komponentlərindən istifadə edir; canlı Android TLS və sistem səviyyəsində handshake davranışını yoxlamır.
- **KEÇİB (PASS)** — Android staging mənbə izolyasiyası: 25 yoxlama. Yeni paketdə ayrıca yoxlama da aparılır.
- **KEÇİB (PASS)** — QA panelinin native faylları `UE_BUILD_SHIPPING=1` altında boş nəticəyə preprocess olunur; plugin yalnız Development üçün seçilir. Yeni Android Shipping və Development target graph-ları yaradılıb: panel modulu Shipping graph-da yoxdur, Development graph-da var. Sübutlar: `Saved/Master10_5/shipping-isolation.json` və `Saved/Master10_5/ShippingIsolation/`. Tam Shipping APK kompilyasiyası aparılmayıb.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — tam Shipping APK yığımı və fiziki Android-də UI kəsilməsi, şrift görünüşü, joystick yoxluğu, parlaqlıq, performans və dörd oyunçulu müstəqil şəbəkə sınağı.

Hesabatda real hesaba giriş məlumatları, access/refresh tokenləri və raw sessiya cavabları saxlanılmır. APK avtomatik olaraq cihaza quraşdırılmır.
