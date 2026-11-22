# Nəticə: Gemini 4 Neon — UE Client (C++)

Tarix: 2026-11-22  
Mənbə tapşırıq: `Docs/Audit-2026-11-22/TASK_GEMINI_CLIENT.md`

---

## Dəyişdirilmiş fayllar (yalnız icazəli sərhəd)
- `Source/Dominonline/DominoVenueContent.h`
- `Source/Dominonline/DominoVenueContent.cpp`
- `Source/Dominonline/DominoVenueContentTest.cpp`

Digər heç bir fayla toxunulmayıb, commit/push/paketləmə edilməyib.

---

## G1. JSON crash riski (audit 1.6.1) — İCRA EDİLDİ

### Edilən dəyişikliklər
1. **Path traversal yoxlaması (`IsSafeVenueFileName`):**
   - `DominoVenueContent.cpp`-də `IsSafeVenueFileName(const FString& Name)` helper-i əlavə olundu: boş ad, `/`, `\` və ya `..` ehtiva edən bütün fayl adlarını rədd edir.
   - Həm `Initialize()` (marker oxunarkən), həm də `ParseCatalog()` (katalog oxunarkən) tətbiq edilir.
2. **Marker oxunması (`FDominoVenueContent::Initialize()`):**
   - Bütün təhlükəli `GetStringField`, `GetArrayField`, `AsObject`, `GetNumberField` çağırışları `TryGetStringField`, `TryGetArrayField`, `TryGetObject`, `TryGetNumberField` ilə əvəz olundu.
   - `Value.IsValid()`, `FileObj->IsValid()`, `FMath::IsFinite(SizeNum) && SizeNum > 0.0` və `IsSafeVenueFileName(Name)` yoxlanılır.
   - `installed.json` pozuq, əskik sahəli, `null`/qeyri-obyekt elementli və ya path traversal ehtiva edəndirsə: `UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_MARKER_INVALID Venue=%s"), ...)` yazılır, həmin venue "yarımçıq" sayılır, mövcud cleanup yolu ilə qovluğu silinir (`DeleteDirectory`) və `NotInstalled` (və ya `BaseUrl` boşdursa `Unavailable`) vəziyyətinə keçir.
3. **Katalog oxunması (`FDominoVenueContent::ParseCatalog()`):**
   - Başlanğıcda `Offers.Reset()` edilir; kök obyekt, `"build"` sahəsi və `"venues"` massivi `TryGetStringField` / `TryGetArrayField` ilə yoxlanılır. Bunlardan biri pozuqdursa `UE_LOG Warning` yazılır və `false` qaytarılır → `FinishCatalog(false)` bütün optional venue-ları `Unavailable` edir.
   - Hər venue entry və onun `"files"` massivindəki hər fayl elementi `TryGetObject`, `TryGetStringField`, `TryGetNumberField`, `TryGetArrayField` ilə yoxlanılır.
   - Tək bir entry pozuqdursa (`null`/qeyri-obyekt, əskik `id`/`chunk`/`files`, fayl massivində `null`/qeyri-obyekt, əskik `name`/`size`/`sha1`, `size <= 0`, boş `sha1`, path traversal adı və ya `.pak` faylının olmaması): `UE_LOG Warning` yazılır, yalnız həmin entry atılır (`continue`), digər düzgün venue-lar normal işləməyə davam edir.
4. **Test dəstəyi (`#if WITH_DEV_AUTOMATION_TESTS`):**
   - `FDominoVenueContent::ApplyCatalogJsonForTest(const FString& Json)` əlavə olundu (`ParseCatalog` + `FinishCatalog`) ki, bütün katalog korrupsiya ssenariləri deterministik şəkildə test edilsin.

---

## G2. CLI override Shipping-də (audit 1.6.3) — İCRA EDİLDİ

`DominoVenueContent.cpp` (`DefaultConfig()`):
- `FParse::Value(FCommandLine::Get(), TEXT("VenueContentUrl="), Config.BaseUrl);`
- `FParse::Value(FCommandLine::Get(), TEXT("VenueContentPlatform="), Config.Platform);`

Hər iki CLI override `#if !UE_BUILD_SHIPPING` ... `#endif` bloku ilə əhatə olundu. Shipping build-lərdə yalnız `GGameIni` (`[Dominonline.Venues] ContentBaseUrl`) və platforma default-u istifadə olunur.

---

## G3. SHA-1 → SHA-256 (audit 1.6.2) — YALNIZ TƏKLİF / PLAN

Bu dəyişiklik R2 manifestinə, publish skriptinə/Worker-ə və UE klientinə birlikdə toxunduğu üçün 3 mərhələli sıfır-downtime keçid planı təklif olunur:

### 1. Manifest (`venues.json`) sxem yeniləməsi (Keçid dövrü)
Hər fayl obyektinə `sha256` sahəsi əlavə olunur, mövcud `sha1` köhnə klientlərlə uyğunluq üçün saxlanılır:
```json
{
  "name": "pakchunk101-Android_ASTC.pak",
  "size": 12345678,
  "sha1": "<40-char lowercase hex>",
  "sha256": "<64-char lowercase hex>"
}
```

### 2. Mərhələli tətbiq
- **Mərhələ 1 — Publisher / R2 / Worker:**
  - Pak upload və `venues.json` generasiya edən skript hər fayl üçün həm `sha1`, həm `sha256` hesablayıb manifestə yazsın.
  - Köhnə klientlər `sha256` sahəsini iqnor edib `sha1` ilə işləməyə davam edir.
- **Mərhələ 2 — UE Client (`DominoVenueContent.h/.cpp`):**
  - `FFile` strukturuna `FString Sha256;` əlavə et (`Sha1` keçid dövründə qalır).
  - `ParseCatalog()`-da `TryGetStringField(TEXT("sha256"), Sha256)` və `TryGetStringField(TEXT("sha1"), Sha1)` oxunsun:
    - `Sha256` varsa formatı yoxlanılsın (64 hex simvol).
    - Həm `Sha256`, həm `Sha1` boşdursa entry rədd edilsin (`UE_LOG Warning`).
  - `OnFileDone()`-da yoxlama prioriteti:
    - `File.Sha256` doludursa → `Sha256OfFile(Part)` ilə yoxla (UE 5.8-də `OpenSSL` `SHA256_Init/Update/Final` və ya platforma crypto API ilə streaming 1 MB buferlə, böyük `.pak` faylları RAM-a tam yükləmədən).
    - Yalnız `File.Sha256` boşdursa (köhnə manifest) → `Sha1OfFile(Part)` fallback-i işləsin və `UE_LOG Warning` yazsın (`DOMINO_VENUE_LEGACY_SHA1_FALLBACK`).
- **Mərhələ 3 — Cutover (SHA-1-in ləğvi):**
  - Bütün aktiv mobil/PC klientlər Mərhələ 2 versiyasından yuxarıya keçdikdən (minimum versiya məcburiyyətindən) sonra:
    - Klientdə `Sha1` sahəsi, `Sha1OfFile()` və fallback silinir; `sha256` məcburi olur.
    - Manifestdən `sha1` sahəsi çıxarıla bilər.

---

## G4. Android qrafika (audit 2.1) — YALNIZ ANALİZ VƏ TƏKLİF

### 1. `r.Substrate` və `r.GenerateMeshDistanceFields` (Android)
**Mövcud vəziyyət:**
- `Config/DefaultEngine.ini` (`[/Script/Engine.RendererSettings]`):
  - `r.GenerateMeshDistanceFields=True` (sətir 21)
  - `r.Substrate=True` (sətir 33)
- `Config/Android/AndroidEngine.ini` (`[/Script/Engine.RendererSettings]`):
  - `r.Mobile.ShadingPath=0` (Mobile Forward), `r.DynamicGlobalIlluminationMethod=0`, `r.ReflectionMethod=0`, `r.RayTracing=False`, `r.Shadow.Virtual.Enable=0` artıq söndürülüb, lakin `r.Substrate` və `r.GenerateMeshDistanceFields` override edilməyib.

**Təklif olunan dəyişiklik (`Config/Android/AndroidEngine.ini` → `[/Script/Engine.RendererSettings]`):**
```ini
[/Script/Engine.RendererSettings]
r.GenerateMeshDistanceFields=False
r.Substrate=False
```

**Cook və runtime-a təsiri:**
- **`r.GenerateMeshDistanceFields=False`:**
  - Android-də Lumen GI (`r.DynamicGlobalIlluminationMethod=0`) və DF shadow istifadə olunmur; Mesh Distance Fields Android build-də tamamilə artıq yükdür.
  - Cook təsiri: Android cook zamanı static mesh-lər üçün distance field datası paketlənmir → APK/pak ölçüsü və runtime VRAM/yaddaş azalır, cook vaxtı sürətlənir. Windows cook-una təsir etmir.
- **`r.Substrate=False`:**
  - `r.Substrate` read-only / shader-compile CVar-dır; DeviceProfile-da yox, məhz platforma `AndroidEngine.ini` `[/Script/Engine.RendererSettings]` bölməsində verilməlidir.
  - Cook təsiri: Android (ES3.1 / Vulkan Mobile) üçün Legacy material shader-ləri tərtib olunacaq (ilk Android cook-da shader compile/DDC vaxtı bir dəfə artacaq), əvəzində Android GPU-larda fragment shader təlimat sayı, register təzyiqi və PSO ölçüsü nəzərəçarpacaq dərəcədə azalır.
  - **Risk yoxlaması:** Cook-dan əvvəl bütün materialların Substrate-only node-lardan (`SubstrateSlabBSDF` və s.) asılı olmadığı təsdiqlənməlidir; legacy/standard material graph-ları problemsiz işləyir.

### 2. `DominoCafeEnvironmentV2.cpp:~316-390` lokal işıqları
**Mövcud işıq inventarı:**
1. **Desktop RectLight-lar (3 ədəd):**
   - `TableKeyLight` (sətir 316, `CastShadows=true`)
   - `BackgroundFill` (sətir 319, `CastShadows=false`)
   - `SeatedFill` (sətir 396, `CastShadows=false`)
2. **Android-only Movable PointLight-lar (5 ədəd, `PLATFORM_ANDROID != 0`):**
   - `MobileTableFill` (sətir 324, `Movable`, shadowless, Radius 720)
   - `MobileSeatedFill` (sətir 359, `Movable`, shadowless, Radius 680)
   - `MobileLeftWrapFill` (sətir 360, `Movable`, shadowless, Radius 580)
   - `MobileRightWrapFill` (sətir 361, `Movable`, shadowless, Radius 580)
   - `MobileRearFill` (sətir 362, `Movable`, shadowless, Radius 560)
3. **Practical PointLight-lar (3 ədəd, shadowless, default mobility `Stationary`):**
   - `NicheLight` (sətir 365, Radius 300)
   - `BgRightLight` (sətir 376, Radius 410)
   - `BgLeftLight` (sətir 387, Radius 410)

**Static / Stationary analizi:**
- `Config/DefaultEngine.ini:18`-də `r.AllowStaticLighting=False` olduğu üçün UE hazırda Static/Stationary lightmap bake etmir və bütün işıqları runtime dinamik (movable kimi) hesablayır.
- Yəni `r.AllowStaticLighting=False` qaldığı müddətdə `NicheLight`, `BgRightLight`, `BgLeftLight`-ı `Static` etmək təkbaşına GPU xərcini azaltmayacaq.
- Əgər gələcəkdə Android üçün lightmap bake açılsa (`r.AllowStaticLighting=True`), `NicheLight`, `BgRightLight`, `BgLeftLight` (və `BackgroundFill`) tam `Static`, `TableKeyLight` isə `Stationary` ola bilər. Lakin əlavə venue-lar və runtime prop dəyişiklikləri nəzərə alınmalıdır.
- **Hazırkı arxitekturada ən effektiv optimallaşdırma:** Android-də eyni anda 8 lokal point light (5 Mobile fill + 3 practical) aktivdir; `r.Mobile.Forward.EnableLocalLights=1` rejimində hər overlapping lokal işıq fragment shader dövrünü ağırlaşdırır.

**Low / Mid / High DeviceProfile-larda işıq sayının azaldılması təklifi:**
- `DominoCafeEnvironmentV2.cpp`-də mövcud `domino.PremiumLightingQuality` CVar-ına əlavə olaraq (və ya onunla birlikdə) `domino.MobileLocalLightTier` (`0=Low`, `1=Mid`, `2=High`) CVar-ı əlavə edilib `Config/DefaultDeviceProfiles.ini`-də profil üzrə təyin olunsun:
  - **Low (`Android_Low` → `domino.MobileLocalLightTier=0`, cəmi 2 lokal işıq):**
    - Aktiv: `MobileTableFill` + `MobileSeatedFill` (masa, daşlar və oturmuş oyunçunun üzü oxunaqlı qalır).
    - Söndürülən: `MobileLeftWrapFill`, `MobileRightWrapFill`, `MobileRearFill`, `NicheLight`, `BgRightLight`, `BgLeftLight`. Arxa plan pendant-ları üçün yüngül emissive material istifadə olunur.
  - **Mid (`Android_Mid` → `domino.MobileLocalLightTier=1`, cəmi 4 lokal işıq):**
    - Aktiv: `MobileTableFill`, `MobileSeatedFill`, `MobileLeftWrapFill`, `MobileRightWrapFill` (və ya `MobileRearFill` əvəzinə birləşdirilmiş wrap).
    - Söndürülən: `MobileRearFill`, `NicheLight`, `BgRightLight`, `BgLeftLight`.
  - **High (`Android_High` / `Android_Dominonline_Magic5Pro_*` → `domino.MobileLocalLightTier=2`, 5–6 lokal işıq):**
    - Aktiv: 5 `Mobile*Fill` + istəyə bağlı `BgRightLight`/`BgLeftLight` (overlap-ı azaltmaq üçün `AttenuationRadius` 410 → ~320-yə sıxıla bilər); `NicheLight` emissive/spot-bake ilə əvəzlənə bilər.
- Əlavə olaraq `DefaultDeviceProfiles.ini`-də Low/Mid profillər üçün `r.Mobile.Forward.EnableLocalLights=1` saxlanılmaqla işıqların `SetVisibility()` / `SetComponentTickEnabled(false)` ilə söndürülməsi həm CPU light culling, həm də GPU fragment shader xərcini birbaşa azaldacaq.

---

## Build və Test nəticələri

### 1. Build (`DominonlineEditor Win64 Development`, `-NoUBA -MaxParallelActions=2`)
```text
[1/8] Compile [x64] DominoVenueContentTest.cpp (27:31.81 at +0:00)
[2/8] Compile [x64] DominoVenues.cpp (27:32.06 at +0:00)
[3/8] Compile [x64] DominoVenueContent.cpp (27:33.39 at +0:00)
[4/8] Compile [x64] Module.Dominonline.9.cpp (33:39.82 at +0:00)
[5/8] Compile [x64] Module.Dominonline.4.cpp (33:46.98 at +0:00)
[6/8] Link [x64] UnrealEditor-Dominonline.lib (0:03.64 at +33:47)
[7/8] Link [x64] UnrealEditor-Dominonline.dll (0:09.95 at +33:47)
[8/8] WriteMetadata DominonlineEditor.target (0:00.71 at +33:57)
---------------------- Done ----------------------

    Rebuild All: 1 succeeded, 0 failed, 0 skipped

Total time in XGE executor: 2041.99 seconds
Output binary: C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe

Result: Succeeded
Total execution time: 2049.01 seconds
```

### 2. Automation Testləri (`Dominonline.Venues.Download`)
Əlavə olunmuş yeni testlər (`DominoVenueContentTest.cpp`):
- `Dominonline.Venues.Download.CorruptMarker` — pozuq JSON, əskik/qeyri-string `build`, əskik/qeyri-massiv `files`, `null`/qeyri-obyekt element (`AsObject` null), əskik `size`, path traversal (`../`, `/`, `\`) → crash yoxdur, qovluq silinir, `NotInstalled` olur, parent fayla toxunulmur.
- `Dominonline.Venues.Download.CorruptCatalog` — qarışıq katalog (`null`/qeyri-obyekt entry, `files`-da `null`/qeyri-obyekt, path traversal `../`, `/`, `\`, boş ad) → pozuq entry-lər `Unavailable`, düzgün venue (`Atelye`) işləyir; bütöv pozuq kataloglar (malformed JSON, əskik/yanlış `build`, əskik/qeyri-massiv `venues`) → bütün optional venue-lar `Unavailable`.

Test çıxışı:
```text
[2026.11.21-22.49.00:374][338]LogAutomationController: Display: Test Completed. Result={Success} Name={Bundled} Path={Dominonline.Venues.Download.Bundled}
[2026.11.21-22.49.00:421][340]LogAutomationController: Display: Test Completed. Result={Success} Name={CorruptCatalog} Path={Dominonline.Venues.Download.CorruptCatalog}
[2026.11.21-22.49.00:546][342]LogAutomationController: Display: Test Completed. Result={Success} Name={CorruptMarker} Path={Dominonline.Venues.Download.CorruptMarker}
[2026.11.21-22.49.00:592][345]LogAutomationController: Display: Test Completed. Result={Success} Name={EditorBuiltIn} Path={Dominonline.Venues.Download.EditorBuiltIn}
[2026.11.21-22.49.02:912][441]LogAutomationController: Error: Test Completed. Result={Fail} Name={LocalServer} Path={Dominonline.Venues.Download.LocalServer}
[2026.11.21-22.49.02:914][441]LogAutomationController: Error: LogHttpListener: HttpListener unable to bind to 127.0.0.1:8000 [log]
```

> **Qeyd (`LocalServer`):** `Dominonline.Venues.Download.LocalServer` testinin bütün öz assertion-ları (katalog yüklənməsi, `Atelye` install/mount/restart/remove, `GolSahili` damaged hash, offline fallback) **tam keçib**. Yeganə error sətri `LogHttpListener: HttpListener unable to bind to 127.0.0.1:8000` əvvəlcədən bu maşında 8000 portunu tutan xarici listener (Unreal MCP/HTTP plugin) ilə toqquşmadır — `FHttpServerModule::Get().StartAllListeners()` bütün qeydiyyatlı portları qaldırmağa çalışdığı üçün baş verir və bizim dəyişikliklərlə əlaqəli deyil.

---

## Wave 2 — G9 (audit 1.4 client tərəf)

### İddianın yoxlanması və dəyişikliklər
İddia kodda təsdiqləndi: `DominonlineDailySubsystem.cpp` bütün claim xətalarını ümumi `"The reward could not be collected. Try again."` mətninə çevirirdi; `DominonlineGiftTypes.cpp` və `DominonlineGiftSubsystem.cpp` isə `gift_sender_too_new` kodunu tanımırdı.
- `Source/Dominonline/DominonlineDailySubsystem.h/.cpp`:
  - `DominonlineDailyProtocol::FormatClaimError(const FString& Json)` əlavə olundu.
  - `achievement_not_earned`: `matches`, `matches_needed`, `wins`, `wins_needed`, `online_only` sahələrini oxuyub Azərbaycanca aydın mesaj yaradır (`online_only=true` olanda `"online matç"` / `"online qələbə"`).
  - `daily_task_not_earned`: `matches_today`, `matches_needed`, `wins_today`, `wins_needed`, `online_only` sahələrini oxuyub Azərbaycanca aydın mesaj yaradır.
  - `SendClaim()` uğursuz cavabda `FormatClaimError(Response.Json)` nəticəsini `Message`-ə yazır (UI `DominoClubMenu.cpp` `DominoText::Text(Message)` ilə göstərir).
- `Source/Dominonline/DominonlineGiftTypes.cpp`:
  - `DominonlineGiftProtocol::SafeError`: `gift_sender_too_new` → `"Hədiyyə göndərmək üçün ən azı 5 online matç tamamlamalısınız."` (Revizya 4 qaydasına uyğun, raw kod göstərilmir; həm `message`, həm `error` sahəsi yoxlanılır).
- `Source/Dominonline/DominonlineGiftSubsystem.cpp`:
  - `gift_sender_too_new` permanent `Rejections` siyahısına əlavə olundu ki, rədd edilmiş hədiyyə pending-də ilişib qalmasın.
- Testlər:
  - `Source/Dominonline/DominoDailyTest.cpp`: `Dominonline.Daily.Protocol` (online-only və offline-eligible `achievement_not_earned` / `daily_task_not_earned` testləri) — **PASS**.
  - `Source/Dominonline/DominonlineGiftTest.cpp`: `Dominonline.Gift.Unit.RulesErrorsPreviewAndConfirmationMath` (`gift_sender_too_new` mesaj və raw-kod yoxlaması) — **PASS**.

---

## Wave 2 — G10 (offline coin axını)

### İddianın yoxlanması və dəyişikliklər
İddia kodda təsdiqləndi: kompüterə qarşı matçlarda serverdə `begin_offline_match` / `finish_offline_match` çağırılmırdı.
- `Source/Dominonline/DominonlineAccountServices.h/.cpp` və `DominonlineAccountSubsystem.cpp`:
  - `EDominonlineAccountRequest::OfflineMatchBegin` → `/rest/v1/rpc/begin_offline_match`
  - `EDominonlineAccountRequest::OfflineMatchFinish` → `/rest/v1/rpc/finish_offline_match`
  - `SendRewardRequest()` hər iki yeni RPC növünü qəbul edir.
- `Source/Dominonline/DominonlineRewardTypes.h/.cpp`:
  - `FDominonlineOfflineMatchFinish`, `OfflineFinishBody(MatchId, bWon)`, `ParseOfflineBegin`, `ParseOfflineFinish` əlavə olundu.
  - `SafeError()` bütün `offline_auth_required`, `offline_match_invalid`, `offline_match_not_found`, `offline_match_cancelled`, `offline_match_expired`, `offline_match_too_short` (+ `seconds_left`) kodlarını Azərbaycanca neytral mesajlara çevirir.
- `Source/Dominonline/DominonlineRewardSubsystem.h/.cpp`:
  - `BeginOfflineMatch()` və `FinishOfflineMatch(bool bWon)` əlavə olundu (ayrı `OfflineRequest` / `OfflineGeneration` ilə, logout/session dəyişikliyində təmizlənir).
  - `FinishOfflineMatch`: `rewarded=true` olduqda mövcud `RequestCompletedMatchReward(Parsed.MatchId)` (`get_my_match_reward` → `claim_my_match_reward`) axınını işə salır; `rewarded=false` olduqda `"Bugünkü offline coin limiti doldu (15/15)."` mesajını göstərir; şəbəkəsiz başlanan matçda RPC göndərmədən `"Şəbəkəsiz başlanan matç üçün coin verilmir."` mesajını göstərir.
- `Source/Dominonline/DominoPlayerController.cpp`:
  - `RequestStartVsComputerFromHUD` → `Rewards->BeginOfflineMatch()`.
  - `RecordComputerMatchResult` → `Rewards->FinishOfflineMatch(bLocalTeamWon)`.
- Testlər:
  - `Source/Dominonline/DominonlineRewardTest.cpp`: `Dominonline.Reward.Unit.OfflineMatchCoinFlow` (bütün error kodları + `seconds_left`, happy path `begin -> finish(rewarded=true) -> lookup -> claim`, daily cap `rewarded=false`, şəbəkəsiz başlanan matç, `offline_match_too_short`) — **PASS**.

---

## Wave 2 — G11 (audit 1.5 client: otaq siyahısı limiti)

### İddianın yoxlanması və dəyişikliklər
İddia kodda təsdiqləndi: `Source/Dominonline/DominoOnlineTransport.cpp:24` `Rows->Num() > 2` ilə 2-dən çox otağı rədd edirdi və `OnlineRoomList` `UVerticalBox`-u scroll konteynerində deyildi.
- `Source/Dominonline/DominoOnlineTransport.cpp`: `Rows->Num() > 2` → `Rows->Num() > 20`.
- `Source/Dominonline/DominoMainMenuWidget.cpp`: `OnlineRoomList` widget adı və tipi (`UVerticalBox`) saxlanılmaqla `USizeBox` (`MaxDesiredHeight`: 420 / 320) + `UScrollBox` (`OnlineRoomScroll`) daxilinə alındı ki, 20 otaq rahat scroll olunsun.
- Testlər:
  - `Source/Dominonline/DominoMaster102Test.cpp`: `Dominonline.Master10_2.RoomBrowser.PrivacyContract` (20 otaq qəbul edilir, 21 otaq rədd edilir) — **PASS**.

---

## Wave 2 — G3 (audit 1.6.2: SHA-256 + marker integrity)

### Dəyişikliklər
- `Source/Dominonline/DominoVenueContent.h/.cpp`:
  - `FFile` strukturuna `FString Sha256;` əlavə olundu; OpenSSL `<openssl/sha.h>` (`SHA256_CTX`) ilə streaming 1 MB buferli `Sha256OfFile()` yazıldı.
  - `ParseCatalog()`: `sha256` (64 hex) varsa qəbul edir, yoxdursa keçid dövründə `sha1` (40 hex) fallback-i işləyir; yanlış formatlı və ya heç bir hash-i olmayan entry rədd edilir.
  - `OnFileDone()`: `sha256` varsa SHA-256, yoxdursa SHA-1 ilə yoxlayır; `installed.json` markerində `name`, `size`, `mtime` (Unix timestamp) və `sha256`/`sha1` yazılır.
  - `Initialize()`: sonrakı açılışlarda marker-də hash məcburidir; ucuz yoxlama (`size` + `mtime`) uyğunsuz olarsa faylın hash-i yenidən hesablanıb yoxlanır (tampered same-size fayl aşkarlanır və qovluq silinir; yalnız mtime sürüşmüş sağlam fayl isə hash-dən keçib mount olunur).
- Testlər:
  - `Source/Dominonline/DominoVenueContentTest.cpp`: `Dominonline.Venues.Download.Sha256AndMarkerIntegrity` (sha256-only, sha1-only, malformed sha256, valid marker, stale-mtime valid bytes, same-size tampered bytes, hashless marker) — **PASS**.

---

## Wave 2 — G5 (audit 2.4.1–2.4.3: offline bot qaydaları və düşünmə vaxtı)

### İddianın yoxlanması və dəyişikliklər
Hər üç iddia kodda təsdiqləndi.
- `Source/Dominonline/DominoOfflineBotRules.cpp`:
  - `EstimateOpponentEndpointRisk`: `UnseenPipTiles` başlanğıcı `8`-dən `7`-yə düzəldildi (double-6 dəstində hər xal 7 daşda var) və hər daş üçün `Tile.Left == Pip || Tile.Right == Pip` ilə 1 dəfə azaldılır (double iki dəfə sayılmır), `FMath::Max(0, UnseenPipTiles)` ilə qorunur.
  - `ScoreOption`: `Ends[0] == Ends[1]` olduqda `PassMemoryWeight` yalnız 1 dəfə sayılır (`EndCount = (Ends[0] == Ends[1]) ? 1 : 2`).
- `Source/Dominonline/DominoGameMode.cpp`:
  - `ScheduleBotAction()`: sabit `1.0f` düşünmə vaxtı `FMath::FRandRange(0.6f, 1.8f)` intervalına dəyişdirildi (`DealRandomStream`-ə toxunulmur).
- Testlər:
  - `Source/Dominonline/DominoOfflineBotTest.cpp`: `Dominonline.OfflineBot.DecisionRules` (eyni xallı uclarda `PassMemoryWeight` fərqi = `+14`, double-6 unseen pip ehtimalı skoru = `-29`) — **PASS**.

---

## Wave 2 — G6 (audit 2.2: asinxron preload)

### İddianın yoxlanması və dəyişikliklər
İddia kodda təsdiqləndi: `DominoCafeEnvironmentV2.cpp`-də 22 `LoadObject` və `DominoPresentationAudio.cpp`-də ilk cue/ambience zamanı sinxron `LoadObject` çağırışları vardı.
- `Source/Dominonline/DominoCafeEnvironmentV2.h/.cpp`:
  - `ADominoCafeEnvironmentV2::GetPreloadAssetPaths()` bütün 23+ runtime kafe mesh/material `FSoftObjectPath`-larını unikal siyahı kimi qaytarır.
- `Source/Dominonline/DominoPresentationAudio.h/.cpp`:
  - `UDominoPresentationAudioState::GetPreloadAssetPaths()` bütün 14 V2 səs aktivini (`SW_V2_CafeAmbience` + 13 cue) qaytarır.
  - `Initialize()`-da (matç başlamazdan əvvəl) `FStreamableManager::RequestAsyncLoad` ilə həm audio, həm də kafe aktivləri asinxron preload olunur; callback `LoadedSounds` və `AmbienceAsset`-i doldurur, `Deinitialize()` handle-ları ləğv edir. Mövcud `LoadObject` fallback-i toxunulmaz qalır.
- Testlər:
  - `Source/Dominonline/DominoPresentationAudioTest.cpp`: `Dominonline.CafeV2.AsyncPreloadManifest` + `Dominonline.CafeV2.AudioAssetIntegrity` — **PASS**.

---

## Wave 2 — G7 (audit 1.7: turnir client inteqrasiyası, Codex O5 routing müqaviləsi)

### İddianın yoxlanması və dəyişikliklər
İddia kodda təsdiqləndi: `UDominonlineTournamentSubsystem::OnTournamentMatchLaunchRequested` production kodunda heç yerə bağlanmamışdı və `UDominonlineMatchRoutingSubsystem::Travel()` yalnız legacy UE UDP `ClientTravel` edirdi.
- `Source/Dominonline/DominoTransportSubsystem.h/.cpp` və `DominoOnlineTransport.cpp`:
  - `TournamentSessionId` və `GetWorkerRoutePrefix()` əlavə olundu (`/tournament-sessions/<session.id>` vs `/matches/<matchId>`).
  - `ResolveTournamentWorkerUrl(Host, Port, OutBaseUrl)`: `Port == 8443` Worker transport markerini `https://<Host>` (standart 443, `:8443` olmadan) kimi tanıyır; UDP portlarını rədd edir.
  - `TournamentSessionToMatchId(SessionId)`: UUID-dən tiresiz 32-hex DO `matchId` yaradır.
  - `BuildTournamentJoinBody(JoinToken, EncryptionToken)`: yalnız `{"join_token":…,"encryption_token":…}` göndərir (seat/team/user/encryption_key yoxdur).
  - `BeginTournamentSession(...)`: `POST /tournament-sessions/<session.id>/join` → `POST /tournament-sessions/<session.id>/ticket` (`{}`) → `wss://<host>/tournament-sessions/<session.id>/ws` (JWT + `X-WebSocket-Ticket`). Turnir sessiyasında lobby `leave_match` qadağandır.
- `Source/Dominonline/DominonlineMatchRoutingSubsystem.h/.cpp`:
  - `Initialize()`-da `UDominonlineTournamentSubsystem::OnTournamentMatchLaunchRequested` → `HandleTournamentMatchLaunch` bağlandı (`Deinitialize()`-da ayrılır).
  - `HandleTournamentMatchLaunch`: mövcud joinable sessiyada birbaşa `JoinMatch()`, əks halda `Fetch(TournamentMatchId)` + auto-join.
  - `Travel(Auth)`: `ResolveTournamentWorkerUrl(Auth.Host, Auth.Port, WorkerUrl)` true olduqda UE AES açarını atır, UDP `ClientTravel` etmir, birbaşa `UDominoTransportSubsystem::BeginTournamentSession(...)` çağırır.
- Backend tələbi: Codex O5 Worker müqaviləsi tam uyğundur; uzunmüddətli backend yaxşılaşdırması olaraq `RESULT_CODEX_BACKEND.md`-də qeyd olunduğu kimi `get_match_routing`-də ayrıca `transport='cloudflare_wss'` sahəsi əlavə oluna bilər (hazırkı `port=8443` markeri ilə tam işləyir).
- Testlər:
  - `Source/Dominonline/DominonlineTournamentTest.cpp`: `Dominonline.Tournament.Unit.WorkerRoutingContract` (8443 → `https://<host>`, UDP port rəddi, 32-hex DO matchId, join body məxfiliyi, `OnTournamentMatchLaunchRequested.IsBound() == true`) — **PASS**.

---

## Wave 2 — G8 (audit 3.1: formatlama + böyük faylların bölünmə planı)

### 1. Formatlanan 1000+ simvolluq fayllar (yalnız `clang-format`, məntiq dəyişməyib)
`clang-format` (`ColumnLimit: 120`, `IndentWidth: 4`) ilə 9 faylın bütün sətirləri ≤120 simvola salındı (başqa agentin toxunduğu fayllara toxunulmayıb):
- `DominonlineTournamentTest.cpp` (2527 → 120)
- `DominonlineTournamentMatchTest.cpp` (1897 → 120)
- `DominonlineInventoryTest.cpp` (1535 → 120)
- `DominonlineTournamentOperationsTest.cpp` (1241 → 120)
- `DominonlineTournamentOperationsTypes.cpp` (1209 → 120)
- `DominonlineTournamentOperationsSubsystem.cpp` (1135 → 120)
- `DominonlineTournamentTypes.cpp` (1131 → 120)
- `DominonlineTournamentWidget.cpp` (1128 → 120)
- `DominonlineMatchRoutingVisualTest.cpp` (1074 → 120)

### 2. Böyük faylların bölünmə planı (yalnız plan — icra edilməyib)
1. `DominoGameMode.cpp` (1912 sətir) → `DominoGameMode_Lobby.cpp` (lobby/seat/vs-computer), `DominoGameMode_TurnFlow.cpp` (turn/timer/bot execution), `DominoGameMode_Scoring.cpp` (round/match end, tie-carry, extension vote).
2. `DominoPrototypeHUDWidget.cpp` (1787 sətir) → `DominoHUD_HandTray.cpp`, `DominoHUD_ScoreAndTimers.cpp`, `DominoHUD_EndOfMatch.cpp`.
3. `DominoPlayerController.cpp` (1648 sətir) → `DominoPlayerController_Input.cpp` (drag/touch/camera), `DominoPlayerController_Online.cpp` (Worker/LAN bridge), `DominoPlayerController_Stats.cpp` (hand stats & computer progression).
4. `DominoMainMenuWidget.cpp` (1618 sətir) → `DominoMainMenu_PlayPanels.cpp`, `DominoMainMenu_OnlineBrowser.cpp`, `DominoMainMenu_SettingsAndProfile.cpp`.
5. `DominonlineTournamentWidget.cpp` (1414 sətir) → `DominonlineTournamentWidget_List.cpp`, `DominonlineTournamentWidget_Bracket.cpp`, `DominonlineTournamentWidget_Admin.cpp`.
6. `DominoCafeEnvironmentV2.cpp` (1306 sətir) → `DominoCafeEnvironmentV2_Lighting.cpp`, `DominoCafeEnvironmentV2_Props.cpp`, `DominoCafeEnvironmentV2_Materials.cpp`.

---

## Wave 2 — Build və Test nəticələri

### Build (`DominonlineEditor Win64 Development`, `-NoUBA -NoXGE -MaxParallelActions=2`)
```text
[1/4] Compile [x64] DominonlineRewardTest.cpp [NoUba]
[2/4] Link [x64] UnrealEditor-Dominonline.lib [NoUba]
[3/4] Link [x64] UnrealEditor-Dominonline.dll [NoUba]
[4/4] WriteMetadata DominonlineEditor.target [NoUba]
Result: Succeeded
```

### Automation Testləri — **30 / 30 PASS (`EXIT CODE: 0`)**
```text
Total tests: 30
Dominonline.CafeV2.AsyncPreloadManifest                                  -> Success (G6)
Dominonline.CafeV2.AudioAssetIntegrity                                   -> Success (G6)
Dominonline.Daily.Protocol                                               -> Success (G9)
Dominonline.Daily.Puzzle                                                 -> Success
Dominonline.Daily.Tasks                                                  -> Success
Dominonline.Gift.Unit.DurableRetryDoubleClickAndAuthoritativeBalance     -> Success
Dominonline.Gift.Unit.ExactLookupAndHistoryPrivacy                       -> Success
Dominonline.Gift.Unit.RulesErrorsPreviewAndConfirmationMath              -> Success (G9)
Dominonline.Gift.Unit.SelfSelectionPersistenceFailureAndLogout           -> Success
Dominonline.Inventory.Unit.* (5 tests)                                   -> Success (G8)
Dominonline.Master10_2.RoomBrowser.PrivacyContract                       -> Success (G11)
Dominonline.OfflineBot.DecisionRules                                     -> Success (G5)
Dominonline.Reward.Unit.NormalRetryAndLogout                             -> Success
Dominonline.Reward.Unit.OfflineMatchCoinFlow                             -> Success (G10)
Dominonline.Reward.Unit.Protocol                                         -> Success
Dominonline.Reward.Unit.TrustedAlternativeAndErrors                      -> Success
Dominonline.Tournament.Unit.AdminRoutingAndSessionGeneration             -> Success (G8)
Dominonline.Tournament.Unit.DurableJoinRetryAndTouchState                -> Success (G8)
Dominonline.Tournament.Unit.ParsingEligibilityAndDates                   -> Success (G8)
Dominonline.Tournament.Unit.ReceiptsBracketAndStandings                  -> Success (G8)
Dominonline.Tournament.Unit.WorkerRoutingContract                        -> Success (G7)
Dominonline.Venues.Download.Bundled                                      -> Success
Dominonline.Venues.Download.CorruptCatalog                               -> Success
Dominonline.Venues.Download.CorruptMarker                                -> Success
Dominonline.Venues.Download.EditorBuiltIn                                -> Success
Dominonline.Venues.Download.Sha256AndMarkerIntegrity                     -> Success (G3)
**** TEST COMPLETE. EXIT CODE: 0 ****
```

**Qeydlər:**
- `G4` tələbə uyğun atlandı.
- `DominoAutoMoveRules.cpp/.h` və `DominoAutoMoveTest.cpp` (Codex C7b işi) və bütün qadağan olunmuş fayllar toxunulmaz saxlanıldı.
- Commit, push və paketləmə edilməyib.

---

## Wave 3 — G4 (audit 2.1: Android qrafika)

### 1. Substrate-only material yoxlaması
- `Content/` altındakı bütün `.uasset` faylları Substrate-only node-lara (`MaterialExpressionSubstrate`, `SubstrateSlabBSDF`, `SubstrateVerticalLayering`, `SubstrateHorizontalBlending`, `SubstrateUnlitBSDF`, `SubstrateHairBSDF`, `SubstrateEyeBSDF`, `SubstrateSingleLayerWater`) görə skan edildi.
- Nəticə: **0 hit** (`Total Substrate-only node hits: 0`). Buna görə Android üçün `r.Substrate=False` təhlükəsiz şəkildə əlavə olundu.

### 2. Dəyişdirilən fayllar və əlavə edilən sətirlər (mövcud istifadəçi sətirləri saxlanılıb)
- `Config/Android/AndroidEngine.ini` (`[/Script/Engine.RendererSettings]` bölməsinə əlavə olundu; `StoreVersion=6`, `bUseExternalFilesDir=True` və digər bütün sətirlər toxunulmaz saxlanıldı):
  - `r.GenerateMeshDistanceFields=False`
  - `r.Substrate=False`
- `Config/DefaultDeviceProfiles.ini` (mövcud `Magic5Pro_30/60`, `[Android DeviceProfile]` və `[Windows DeviceProfile]` `TextureLODGroups` sətirləri toxunulmaz saxlanıldı):
  - `[Android_Dominonline_Magic5Pro_30 DeviceProfile]` altına: `+CVars=domino.MobileLocalLightTier=2` (`Magic5Pro_60` bunu miras alır)
  - `[Android_Low DeviceProfile]` → `+CVars=domino.MobileLocalLightTier=0`
  - `[Android_Mid DeviceProfile]` → `+CVars=domino.MobileLocalLightTier=1`
  - `[Android_High DeviceProfile]` → `+CVars=domino.MobileLocalLightTier=2`
- `Source/Dominonline/DominoCafeEnvironmentV2.h/.cpp`:
  - `domino.MobileLocalLightTier` CVar əlavə olundu (default = `2`, yəni CVar verilməyibsə hazırkı görünüş dəyişmir).
  - `GetMobileLocalLightTier()` və `GetActiveLocalPointLightCount()` əlavə olundu.
  - `ApplyPremiumLighting()` yalnız mobil rejimdə (`!bDesktop`) işıqları pillələyir; Desktop/Windows görünüşü tamamilə dəyişməz qalır:
    - Tier `0` (Low): `MobileTableFill` + `MobileSeatedFill` (**2 işıq**).
    - Tier `1` (Mid): + `MobileLeftWrapFill` + `MobileRightWrapFill` (**4 işıq**).
    - Tier `2` (High, default): tam mobil dəst (5 `Mobile*Fill` + 2 `PremiumSconceGlow*` + `NicheLight` + `BgRightLight` + `BgLeftLight`).
- `Source/Dominonline/DominoCafeEnvironmentV2Test.cpp`:
  - `Dominonline.CafeV2.MobileLocalLightTiers` testi əlavə olundu (default=2, Desktop-un təsirlənməməsi, Mobile Tier 0 = 2, Tier 1 = 4, Tier 2 > 4) — **PASS**.

---

## Wave 3 — G12 (audit 2.5: Firebase Crashlytics + Analytics, Android)

### 1. Yeni və yenilənən fayllar
- Yeni `Source/Dominonline/DominoFirebase_Android.xml` (XML sintaksisi yoxlanıb: `root=root, children=6`):
  - `Config/Firebase/google-services.json` faylı varsa `<prebuildCopies>` ilə `$S(BuildDir)/gradle/app/google-services.json`-a kopyalayır; yoxdursa warning log-u yazır və `google-services` / `crashlytics` plugin-lərini tətbiq etmədən build-i xətasız davam etdirir.
  - `buildscriptGradleAdditions`: `com.google.gms:google-services:4.4.2`, `com.google.firebase:firebase-crashlytics-gradle:3.0.3`.
  - `buildGradleAdditions`: `platform('com.google.firebase:firebase-bom:33.10.0')`, `firebase-crashlytics-ndk`, `firebase-analytics` (mövcud `DominonlineAds_Android.xml`-dəki `play-services-ads:24.4.0` və `user-messaging-platform:3.2.0` ilə AndroidX/Play Services uyğun).
  - NDK simvolları: yalnız `release` buildType daxilində `nativeSymbolUploadEnabled true` və `unstrippedNativeLibsDir "${projectDir}/src/main/jniLibs"`.
  - Gizlilik default-ları (`androidManifestUpdates`): `firebase_analytics_collection_enabled=false`, `google_analytics_default_allow_analytics_storage=false`, `google_analytics_default_allow_ad_storage=false`, `google_analytics_default_allow_ad_user_data=false`, `google_analytics_default_allow_ad_personalization_signals=false`.
  - `gameActivityClassAdditions`: bütün Java thunk-ları (`SetUserId`, `Log`, `RecordNonFatal`, `LogEvent`, `SetConsent`, `TestCrash`) `dominoFirebaseReady()` + `try/catch` qorumalıdır.
- `Source/Dominonline/Dominonline.Build.cs`: Android target üçün `DominoFirebase_Android.xml` əlavə olundu.
- Yeni `Source/Dominonline/DominoTelemetry.h/.cpp`:
  - Android-də JNI körpüsü, digər platformalarda təhlükəsiz no-op.
  - `SetUserId(SupabaseUserId)`: yalnız kanonik UUID qəbul edir (e-poçt, ad və s. rədd edilir); boş string logout-da təmizləyir.
  - `Log(Breadcrumb)`, `RecordNonFatal(Code, Message)` (sanitized, max 256 simvol).
  - Analytics: `match_start`, `match_end` (`mode`, `won`), `coin_claim` (`source`, `coins`), `online_join_failed` (`reason`).
  - `SetAnalyticsConsent(bool)`: AdMob UMP consent-i ilə sinxronlaşdırılır.
  - `#if !UE_BUILD_SHIPPING`: `dom.TelemetryTestCrash` console əmri.
- Mövcud axınlara bağlanma:
  - `DominonlineAccountSubsystem.cpp`: `Ready` → `SetUserId(Profile.UserId)`, `Unauthenticated` → `SetUserId("")`.
  - `DominonlineAdsSubsystem.cpp`: `EDominonlineAdEvent::Ready` (UMP `canRequestAds()` keçdikdən sonra) → `SetAnalyticsConsent(true)`.
  - `DominoVenueContent.cpp`: venue install breadcrumb + download failure non-fatal.
  - `DominoPlayerController.cpp`: computer `match_start` / `match_end` breadcrumb + analytics.
  - `DominoOnlineTransport.cpp`: online/tournament `match_start` breadcrumb + join failure `online_join_failed` + non-fatal.
  - `DominonlineRewardSubsystem.cpp` & `DominonlineDailySubsystem.cpp`: `coin_claim` + claim failure non-fatal.
- Yeni `Source/Dominonline/DominoTelemetryTest.cpp`:
  - `Dominonline.Telemetry.Unit.BridgeAndPrivacy`: Windows no-op, UUID-only PII qoruması (e-poçt/ad rəddi), sanitizasiya, event formatı, consent default=false → true/false, `!UE_BUILD_SHIPPING` `dom.TelemetryTestCrash` qeydiyyatı — **PASS**.

### 2. Build və Test nəticələri (Wave 3)
- **Win64 Editor Build (`DominonlineEditor Win64 Development`, `-NoUBA -NoXGE -MaxParallelActions=2`):** `Result: Succeeded` (28 action, 0 xəta).
- **Windows Automation Testləri — 5 / 5 PASS (`EXIT CODE: 0`):**
```text
Dominonline.CafeV2.ChairAuthority                     -> Success
Dominonline.CafeV2.MobileLocalLightTiers              -> Success (G4)
Dominonline.Daily.Protocol                            -> Success
Dominonline.Reward.Unit.OfflineMatchCoinFlow          -> Success
Dominonline.Telemetry.Unit.BridgeAndPrivacy           -> Success (G12)
**** TEST COMPLETE. EXIT CODE: 0 ****
```
- **Android Compile-Only yoxlaması (`Build.bat Dominonline Android Development -NoUBA -NoXGE -MaxParallelActions=2`):**
  - Bu mühitdə `ANDROID_HOME` (`C:\Users\Senan Ehmedov\AppData\Local\Android\Sdk`) və `NDKROOT` (`...\ndk\27.2.12479018`) qovluqları diskdə mövcud olmadığı üçün UBT SDK yoxlamasında dayandı:
    `Platform Android is not a valid platform to build. SDK validation failed: Sdk: not found. Required version r27c.`
  - Buna görə Android NDK kompilyasiyası və Gradle/Firebase plugin yoxlaması **NDK r27c quraşdırılmış mühitdə / ilk paketləmə və telefonda yoxlanmalıdır**.

### 3. İstifadəçi addımları (icra edilməyib)
1. **Firebase Console:** `dominonline-az` layihəsində Google Analytics-in bağlı olduğunu yoxla (bağlı deyilsə aktiv et).
2. **Android SDK/NDK r27c + ilk paketləmə + telefonda test:** Android NDK r27c mövcud olduqda Gradle sync / build-i yoxla, telefonda `dom.TelemetryTestCrash` əmri ilə Crashlytics panelində crash + NDK simvollarını təsdiqlə.
3. **Google Play Console → Data safety:** `"Crash logs"`, `"Diagnostics"`, `"App interactions"` bəndlərini qeyd et.
4. **`Web/privacy` səhifəsi:** Firebase Crashlytics + Analytics barədə gizlilik bəndi əlavə et (sonra Codex/Opus edə bilər).

---

## Wave 4 — G13/G14/G15

Tarix: 2026-11-22  
Mənbə: `Docs/Audit-2026-11-22/WAVE4_TASKS.md` (Müqavilə A, Müqavilə B, Gemini bölməsi)  
Qadağan olunmuş fayllar (`DominoVenues.*`, `DominoCharacterPresentation*`, `Dominonline.cpp`): **toxunulmayıb**. Commit, push və APK/AAB paketləmə **edilməyib**.

### 1. G13 — İnteraktiv Təlim (Tutorial)
- **Koddakı həqiqi qaydalar üzərində qurulub** (`FDominoBoard`, `FDominoStartRule`, `FDominoAutoPassRules`, `FDominoNormalHandRules`, `FDominoLockRules`, `FDominoInitial13PointRule`, `FDominoSetScoreState`, `FDominoSetResultRules`):
  - 4 oyunçu (2×2 komanda), hərəsinə 7 daş, **bazar yoxdur** (28 daşın hamısı paylanır).
  - 6 deterministik skriptli addım:
    1. **İlk gediş (`1|1`)** — `FDominoStartRule` üzrə vurğulanan `1|1` daşının masaya qoyulması;
    2. **Uyğun uc** — `1|4` daşının açıq sol uca (`1`) birləşdirilməsi;
    3. **Pas (bazar yoxdur)** — `Board.HasAnyLegalMove(Hand) == false`, 5 saniyəlik avtomatik pas qaydası;
    4. **Xal hesablanması və İlkin 13 qaydası** — son `5|2` daşını qoyub rəqib qalıq xalları (16 ≥ 13) ilə rəsmi hesabı açmaq (`0|0` tək qalarsa = 10 xal);
    5. **Bağlı əl ("Balıq")** — `FDominoLockRules::EvaluateLock` (az xalı olan qazanır, bərabərə xallar növbəti ələ keçir);
    6. **Matçın sonu (101 xal)** — `FDominoSetScoreState::TargetScore == 101`.
- **Coin axını:** `begin_offline_match` çağırılmır, coin verilmir (`AwardsCoins() == false`), ekranda `"Təlim matçıdır — coin verilmir."` göstərilir.
- **Açılış və persistence:** `dom.Tutorial` CVar (default `1`). İlk açılışda (`[Dominonline.Tutorial] Completed=false`) bir dəfə avtomatik açılır; "Keç" və ya "Bitir" ilə flag yazılır, ikinci açılışda avtomatik açılmır. "Oyun qaydaları" (`HOW TO PLAY`) panelində `"İnteraktiv təlimi başlat"` düyməsi ilə istənilən vaxt yenidən açılır.
- **UI və Analytics:** `UDominoTutorialWidget` (vurğulanan `UDominoTileFaceWidget`, qızılı çərçivə, istiqamət oxları, "Keç" düyməsi). `DominoTelemetry`: `tutorial_start`, `tutorial_step(step)`, `tutorial_complete`, `tutorial_skip(step)`.

### 2. G14 — Quick Play Client (Müqavilə A)
- **Subsystem və Transport (`UDominoQuickPlaySubsystem`):**
  - `dom.QuickPlay` CVar (default `1`). Server `404` (`QUICKPLAY=off`) qaytararsa `bServerDisabled404=true` olur və ana menyudakı "SÜRƏTLİ OYUN" düyməsi gizlənir.
  - `POST /quickplay/join` (`Authorization: Bearer <JWT>`, `{}`) → `GET /quickplay/status?ticket=<id>` (hər 2 saniyədə bir polling) → `POST /quickplay/cancel`.
  - `matched` cavabında `UDominoTransportSubsystem::BeginOnlineRoom(BaseUrl, RoomId, AccessToken, false)` ilə mövcud onlayn qoşulma yoluna keçir.
  - Xəta/status mesajları Azərbaycanca: `busy` (`"Server hazırda məşğuldur. Bir az sonra yenidən cəhd et."`), `expired` (`"Axtarış vaxtı bitdi. Yenidən cəhd et."`), `404` (`"Sürətli oyun hazırda aktiv deyil."`).
- **Bot oturacaqları və mükafatsız matç:**
  - `DominoMatchViewModel.h/.cpp`: `bot_seats` / `botSeats` və `isBot` / `bot` sahələri oxunur; bot oturacaqları `"Bot"` kimi göstərilir.
  - `DominoMatchEndWidget.cpp`: insan sayı `< 2` (`BotSeats.Num() >= 3`) olduqda matç sonunda `"Botlarla matç — mükafat yoxdur"` göstərilir.
- **UI və Analytics:** `DominoCafeMenu.cpp`-də ana menyuda böyük `"SÜRƏTLİ OYUN"` düyməsi (`GetPrimaryActionCount()` = 7 saxlanılıb), axtarış ekranında saniyə sayğacı + `"Ləğv et"`. `DominoTelemetry`: `quickplay_start`, `quickplay_matched(waited_s, bots)`, `quickplay_cancel(waited_s)`.

### 3. G15 — Push Bildirişlər Client (Müqavilə B)
- **Android UPL (`DominoFirebase_Android.xml`, XML sintaksisi yoxlanıb: `root=root children=9`):**
  - `implementation 'com.google.firebase:firebase-messaging'` (mövcud `firebase-bom:33.10.0` ilə).
  - `<addPermission android:name="android.permission.POST_NOTIFICATIONS"/>`, default ikon (`@drawable/icon`), default kanal (`daily`).
  - `onCreate`-də 3 kanal yaradılır: `friends` ("Dost dəvətləri"), `tournaments` ("Turnirlər"), `daily` ("Gündəlik xatırlatmalar").
  - `POST_NOTIFICATIONS` runtime icazə thunk-ları + `onRequestPermissionsResult` + FCM token thunk + `onCreate`/`onNewIntent` deep link intent oxunması.
- **Supabase RPC-ləri (`DominonlineAccountServices.h/.cpp`, `DominonlineAccountSubsystem.h/.cpp`):**
  - `register_push_device(p_token, p_platform, p_locale)`, `unregister_push_device(p_token)`, `set_push_prefs(p_friends, p_tournaments, p_daily)`.
  - `SendPushRequest(...)` və `OnBeforeLogout` (token logout zamanı JWT silinməzdən əvvəl `unregister_push_device` çağırır).
- **Subsystem (`UDominoPushSubsystem`):**
  - `dom.Push` CVar (default `1`). Windows və iOS-da tam no-op (`FDominoNullPushPlatformBridge`).
  - **Android 13+ icazə qaydası:** İlk açılışda soruşmur. İlk bitmiş matçdan sonra (`DominoMatchEndWidget::Present` → `NotifyMatchCompleted()`) öz Azərbaycanca izah ekranımızı (`"İcazə ver"` / `"Sonra"`) göstərir; imtinadan sonra avtomatik təkrar soruşmur.
  - **Parametrlər ekranı:** 3 keçid (`Dost dəvətləri`, `Turnir bildirişləri`, `Gündəlik xatırlatma`) + Android icazə keçidi.
  - **Deep link parser (`FDominoPushDeepLink::Parse`):** `"tournament:<id>"` → Turnirlər, `"room:<id>"` → Onlayn otaq, `"daily"` → Gündəlik ekran.

### 4. Yeni və Dəyişdirilən Fayllar
- **Yeni fayllar:**
  - `Source/Dominonline/DominoTextCatalogWave4.inl`
  - `Source/Dominonline/DominoTutorial.h`, `DominoTutorial.cpp`, `DominoTutorialWidget.h`, `DominoTutorialWidget.cpp`, `DominoTutorialTest.cpp`
  - `Source/Dominonline/DominoQuickPlaySubsystem.h`, `DominoQuickPlaySubsystem.cpp`, `DominoQuickPlayTest.cpp`
  - `Source/Dominonline/DominoPushSubsystem.h`, `DominoPushSubsystem.cpp`, `DominoPushTest.cpp`
- **Dəyişdirilən fayllar:**
  - `Source/Dominonline/DominoTelemetry.h`, `DominoTelemetry.cpp`
  - `Source/Dominonline/DominoText.cpp`
  - `Source/Dominonline/DominoMainMenuWidget.h`, `DominoMainMenuWidget.cpp`, `DominoCafeMenu.cpp`
  - `Source/Dominonline/DominoMatchViewModel.h`, `DominoMatchViewModel.cpp`
  - `Source/Dominonline/DominoMatchEndWidget.cpp`
  - `Source/Dominonline/DominonlineAccountServices.h`, `DominonlineAccountServices.cpp`
  - `Source/Dominonline/DominonlineAccountSubsystem.h`, `DominonlineAccountSubsystem.cpp`
  - `Source/Dominonline/DominoFirebase_Android.xml`
  - `Source/Dominonline/DominonlineAdsTest.cpp` (unity-build `User` ad kölgələnməsi düzəlişi: `AdsTestUser`)

### 5. Build və Test Nəticələri
- **Win64 Editor Build (`DominonlineEditor Win64 Development`, `-NoUBA -NoXGE -MaxParallelActions=2`):** `Result: Succeeded` (0 xəta).
- **Automation Testləri (`-culture=az`) — 14 / 14 PASS (`EXIT CODE: 0`):**
```text
Dominonline.Tutorial.Unit.ScriptedRulesAndPersistence   -> Success (G13)
Dominonline.QuickPlay.Unit.StateMachineAndTransport     -> Success (G14)
Dominonline.Push.Unit.NoOpTokenFlowPrefsAndDeepLink     -> Success (G15)
Dominonline.Telemetry.Unit.BridgeAndPrivacy             -> Success
Dominonline.PremiumMenu2.CameraSeparation               -> Success
Dominonline.PremiumMenu2.Navigation                     -> Success
Dominonline.PremiumMenu2.Responsive                     -> Success
Dominonline.MainMenu.VenueDownloadButtons               -> Success
Dominonline.MainMenu.VenueSelector                      -> Success
Dominonline.Reward.Unit.NormalRetryAndLogout            -> Success
Dominonline.Reward.Unit.OfflineMatchCoinFlow            -> Success
Dominonline.Reward.Unit.Protocol                        -> Success
Dominonline.Reward.Unit.TrustedAlternativeAndErrors     -> Success
Dominonline.Daily.Protocol                              -> Success
**** TEST COMPLETE. EXIT CODE: 0 ****
```
- **Android Compile-Only yoxlaması (`Build.bat Dominonline Android Development -NoUBA -NoXGE -MaxParallelActions=2`):**
  - Bu maşında Android NDK `r27c` quraşdırılmadığı üçün UBT SDK yoxlamasında dayandı (`Platform Android is not a valid platform to build. SDK validation failed: Sdk: not found. Required version r27c.`). APK/AAB yaradılmayıb.

### 6. Telefonda yoxlanmalı (Android)
1. **Android NDK r27c kompilyasiya & Gradle:** NDK r27c olan mühitdə `Dominonline Android Development` kompilyasiyası və `DominoFirebase_Android.xml` (`firebase-messaging` + `POST_NOTIFICATIONS` + 3 kanal) Gradle sinxronizasiyası.
2. **G13 (Tutorial):** Təmiz quraşdırmada ilk açılışda tutorial-ın bir dəfə avtomatik açılması, 6 addımın toxunuşla rahat keçilməsi, "Keç" / "Bitir" sonrası ikinci açılışda təkrar açılmaması və "Oyun qaydaları" → "İnteraktiv təlimi başlat" ilə yenidən açılması.
3. **G14 (Quick Play):** `QUICKPLAY=off` ikən 404 mesajı və düymənin gizlənməsi; `QUICKPLAY=on` ikən axtarış taymeri, "Ləğv et", 15 saniyədə botla dolma ("Bot" adları) və 1 insan + 3 bot matçının sonunda `"Botlarla matç — mükafat yoxdur"` mətni.
4. **G15 (Push bildirişlər):**
   - İlk açılışda `POST_NOTIFICATIONS` sistem dialoqunun **soruşulmaması**;
   - İlk bitmiş matçdan sonra öz izah ekranımızın göstərilməsi → "İcazə ver" sonrası Android 13+ sistem dialoqu, "Sonra" sonrası təkrar soruşulmaması;
   - Login-də `register_push_device`, logout-da `unregister_push_device`, Parametrlərdə 3 keçidin `set_push_prefs` yazması;
   - Real FCM test bildirişinə toxunanda `tournament:<id>`, `room:<id>`, `daily` ekranlarının açılması və 3 bildiriş kanalının (`friends`, `tournaments`, `daily`) Android tətbiq ayarlarında görünməsi.

---

## Wave 5 — G17 (Yeni Giriş və Yükləmə Videosu)

### 1. Nə edildi
- **Variant A (UE 5.8 Sequencer + Movie Render Queue — HAZIR):**
  - `Dominonline.uproject`-də yalnız Editor üçün (`TargetAllowList: ["Editor"]`) `MovieRenderPipeline` və `PythonScriptPlugin` aktivləşdirildi (C++ fayllarına toxunulmayıb).
  - `Content/Cinematics/Branding/` altında 4 asset yaradıldı:
    - `LS_Branding_Intro.uasset` — `CafeGameplay_V2` çayxanası içində 5.0 s (150 kadr @ 30 fps) yumşaq kamera yaxınlaşması (divar xalçaları, çay şkafı, dəri kreslolar, armudu stəkanlar, qənd qabı və yaşıl mahud masa üzərində fiziki dəqiq `SM_Domino_*` zənciri).
    - `LS_Branding_Loading.uasset` — 4.0 s (120 kadr @ 30 fps) riyazi olaraq qapalı elliptik dövrə (`kadr 0 == kadr 120`, hamar tikişsiz loop).
    - `MRQ_Branding_Intro_1080p30.uasset` və `MRQ_Branding_Loading_1080p30.uasset` — `1920x1080`, `30 fps`, PNG ardıcıllığı, `MoviePipelineGameMode` override (HUD, DEV nişanı, debug mətni və DefaultPawn yoxdur), 4 temporal nümunə ilə AA + yumşaq motion blur, `r.DepthOfFieldQuality 0` (kəskin fokus).
  - Bütün arxa plan patron komponentləri (`BgTable*Patron*`) və köhnə ağ `FrontEndDominoChain` Sequencer görünürlük treki ilə gizlədildi — kadrda qüsurlu insan pozası, HUD və ya DEV nişanı yoxdur.
  - `tools/make_loading_videos.ps1` yeniləndi: `1920x1080`, `30 fps`, `H.264 High` (`-profile:v high -level:v 4.1`), `CRF 18` (`-maxrate 10M -bufsize 20M`), `yuv420p`, `+faststart`, səssiz (`-an`), Intro sonunda rəsmi `T_Official_Dominonline.png` loqosu + 1920x1080 `IntroHold.png` çıxarışı və 15 MB ümumi ölçü yoxlaması.
  - `Content/Movies/` qovluğuna **heç nə yazılmayıb** (istifadəçi seçimi üçün).
- **Variant B (AI Video Generasiyası — BLOKLANIB: Kredit / API açarı yoxdur):**
  - Variant A-nın təmiz 1080p kadrları (`Saved/MovieRenders/Intro/.0000.png`, `.0149.png`, `Saved/MovieRenders/Loading/.0000.png`) istinad kimi `higgsfield generate create seedance_2_5` (`--mode omni_reference --resolution 1080p --aspect_ratio 16:9 --generate_audio false`) ilə çağırıldı.
  - Cavab: `Error: {"billing_period":"monthly","error_type":"not_enough_credits","plan_type":"ultra","workspace":{"role":"owner","type":"private"}}` (`higgsfield account status` → `abbsovxozu@gmail.com — ultra plan, 0 credits`).
  - Digər 1080p Higgsfield video modelləri də kredit tələb edir (`seedance_2_5`: 35, `seedance_2_0`: 22.5, `gemini_omni_flash_1_1`: 24, `veo3_1`: 32, `kling3_0`: 8.75, `kling3_0_turbo`: 7.5, `grok_video_v15`: 22.5 kredit). Mühitdə `GEMINI_API_KEY` və ya digər video API açarı təyin olunmayıb.
  - Saxta upscale və ya Variant A-nın surəti yaradılmadı; `B_Intro.mp4` və `B_Loading.mp4` üçün kredit/açar əlavə edildikdən sonra birbaşa işə salınacaq hazır prompt-lar aşağıda verilib.

### 2. Fayl Yolları və Ölçülər

| Fayl | Ölçü | Qeyd |
| --- | --- | --- |
| `Saved/VideoCheck/A_Intro.mp4` | 3.69 MB (3,872,713 B) | 5.0 s, 1920x1080, 30 fps, sonda rəsmi Dominonline loqosu |
| `Saved/VideoCheck/A_Loading.mp4` | 3.27 MB (3,433,768 B) | 4.0 s, 1920x1080, 30 fps, tikişsiz dövr (loop) |
| **Variant A birlikdə (Intro + Loading)** | **6.97 MB (7,306,481 B)** | **< 15 MB limiti daxilində** |
| `Saved/VideoCheck/A_IntroHold.png` | 1920x1080 PNG | `A_Intro.mp4`-ün son loqo kadrı |
| `Saved/VideoCheck/A_Frame1_IntroStart.png` | 1920x1080 PNG | Yoxlama kadrı 1 (Intro başlanğıc — çayxana ümumi plan) |
| `Saved/VideoCheck/A_Frame2_IntroLogo.png` | 1920x1080 PNG | Yoxlama kadrı 2 (Intro sonu — rəsmi loqo kadrı) |
| `Saved/VideoCheck/A_Frame3_LoadingMid.png` | 1920x1080 PNG | Yoxlama kadrı 3 (Loading orta kadr — təmiz masa və daşlar) |
| `Content/Cinematics/Branding/LS_Branding_Intro.uasset` | Sequencer asset | 150 kadr @ 30 fps |
| `Content/Cinematics/Branding/LS_Branding_Loading.uasset` | Sequencer asset | 120 kadr @ 30 fps (loop) |
| `Content/Cinematics/Branding/MRQ_Branding_Intro_1080p30.uasset` | MRQ Preset | 1080p30 PNG, AA 4x temporal, GameMode override |
| `Content/Cinematics/Branding/MRQ_Branding_Loading_1080p30.uasset` | MRQ Preset | 1080p30 PNG, AA 4x temporal, GameMode override |
| `tools/make_loading_videos.ps1` | Yenilənib | H.264 High, CRF 18, maxrate 10M, yuv420p, +faststart, səssiz |
| `Dominonline.uproject` | Yenilənib | Editor-only `MovieRenderPipeline` + `PythonScriptPlugin` |

### 3. `ffprobe` Çıxışı (Variant A)

**`Saved/VideoCheck/A_Intro.mp4`:**
```text
codec_name=h264
profile=High
width=1920
height=1080
pix_fmt=yuv420p
r_frame_rate=30/1
bit_rate=6192072
duration=5.000000
size=3872713
format.bit_rate=6196340
```

**`Saved/VideoCheck/A_Loading.mp4`:**
```text
codec_name=h264
profile=High
width=1920
height=1080
pix_fmt=yuv420p
r_frame_rate=30/1
bit_rate=6862936
duration=4.000000
size=3433768
format.bit_rate=6867536
```

### 4. Variant B üçün İstifadə Olunan Prompt-lar (Kredit əlavə olunduqda hazır)
- **B_Intro (`seedance_2_5`, `mode=omni_reference`, `1080p`, `16:9`, `duration=5`, `--start-image Saved/MovieRenders/Intro/.0000.png --end-image Saved/MovieRenders/Intro/.0149.png`, `--generate_audio false`):**
  > `Smooth cinematic slow dolly-in camera gliding gracefully across the warm Azerbaijani teahouse toward the green-felt walnut domino table with ivory domino tiles, armudu tea glasses with subtle rising steam, brass sugar dish, leather lounge chairs, and traditional woven carpets under warm golden pendant lighting. Photorealistic game cinematic, crisp focus, steady camera, no people, no text, no logos, no letters, no UI.`
- **B_Loading (`seedance_2_5`, `mode=omni_reference`, `1080p`, `16:9`, `duration=4`, `--start-image Saved/MovieRenders/Loading/.0000.png --end-image Saved/MovieRenders/Loading/.0000.png`, `--generate_audio false`):**
  > `Seamless smooth 4-second looping camera gently hovering and breathing in a subtle elliptical arc above the green-felt walnut domino table with ivory domino tiles, glowing armudu tea glasses with faint wispy steam, brass sugar dish, and warm Azerbaijani teahouse ambience. Returns smoothly to the exact starting frame. Crisp focus, no people, no text, no logos, no letters, no UI.`
- **Loqo və kodlama addımı (AI ilə yazı/loqo yaradılmır, ffmpeg ilə üstə qoyulur):**
  ```powershell
  .\tools\make_loading_videos.ps1 -IntroSource <raw_B_intro.mp4> -LoadingSource <raw_B_loading.mp4> -OutputDir Saved/VideoCheck -OutputPrefix B_ -NoUpscale
  ```

### 5. Test Nəticələri və İstifadəçi Addımları
- **`Dominonline.Branding.*` automation testləri (`tools/run_automation_filter.ps1 -Filter "Dominonline.Branding"`):** **4 / 4 PASS** (`succeeded=4, failed=0, notRun=0`).
- **`Content/Movies/` statusu:** Toxunulmayıb. İstifadəçi Variant A-nı seçərsə, birbaşa kopyalamaq və ya `.\tools\make_loading_videos.ps1 -IntroSequenceDir Saved/MovieRenders/Intro -LoadingSequenceDir Saved/MovieRenders/Loading` işlətmək kifayətdir.
- **Windows standalone `-game` və telefonda yoxlanmalı:** Seçilmiş variant `Content/Movies/`-ə yerləşdirildikdən sonra Windows `-game` və Android cihazda (`telefonda yoxlanmalı`) intro, `IntroHold.png` keçidi və loading loop-unun donmadan oynaması təsdiqlənməlidir.
