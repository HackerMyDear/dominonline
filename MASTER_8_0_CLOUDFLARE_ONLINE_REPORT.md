# DOMINONLINE UNREAL — MASTER 8.0

Cloudflare Online Multiplayer · lokal implementasiya və qəbul hesabatı

## 1. Executive summary

**PASS — lokal MASTER 8.0 qəbul meyarları. Production: NO-GO.**

Son Windows build keçib; Unreal reqressiyası **136/136**, backend **94/94**, rendered online PIE **1/1**, rendered P0 PIE **1/1**. Dörd ayrıca native Unreal client lokal Worker-də **19 əl**, yekun **3:2**, **7 reconnect**, **414** ortaq vəziyyətdə 28 daşın conservation/unikal ownership yoxlamasını tamamlayıb. Hamısı eyni nəticəni və öz lokal receipt profilini oxuyub, overlay bağlandıqdan sonra təmiz menyuya qayıdıb. UDP reqressiyası ayrıca **9 əl, 32 pass, 6 reconnect** ilə keçib.

Tarix: 19 oktyabr 2026, Asia/Baku; logların UTC vaxtı 18 oktyabrdır. Layihə kökü: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline`. Bu nəticələr localhost/izolə auth sübutudur. Real provider reward persistence və ictimai internet **BLOCKED**; Android cihazı **NOT TESTED**. Ümumi/tarixi ECONNRESET məsələsi **UNRESOLVED** qalır.

## 2. Online architecture

**PASS.** Cloudflare online standalone tətbiq transportudur: hesab → native HTTP create/join → bir istifadəli ticket → WebSocket → doğrulanmış remote view → yalnız oxunan presentation values → mövcud premium HUD, board, əl mesh-ləri, kamera və character təqdimatı. HUD/controller əmri əks istiqamətdə Worker-ə gedir.

Worker/DO üzvlük, seat, paylanma, gediş, timer, score və nəticə authority-sidir. LAN/UDP öz C++ GameMode/replication authority-sini saxlayır. Worker snapshot-u `ADominoGameState`, `ADominoPlayerState` və `ADominoGameMode`-a yazılmır. Dörd online prosesin `udpIdle` və `presentationAgrees` göstəriciləri real müşahidələrdə yoxlanılıb. Əlavə transport subsystem yaradılmayıb.

## 3. Exact modified files

M8 başlanğıcındakı 379 fayllıq backup ilə SHA-256 müqayisəsində **49 code/script faylı** dəyişib və ya əlavə edilib; dörd sənəd ayrıca aşağıdadır. Bu siyahı Git-in bütün əvvəlki dirty/untracked işlərini M8 dəyişikliyi kimi saymır.

- modified: [Backend/CloudflareMultiplayerPoC/scripts/build-native.ps1](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/scripts/build-native.ps1>)
- modified: [Backend/CloudflareMultiplayerPoC/scripts/local-reward-ledger.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/scripts/local-reward-ledger.ts>)
- new: [Backend/CloudflareMultiplayerPoC/scripts/master8-native-online.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/scripts/master8-native-online.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/src/auth/SupabaseTokenVerifier.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/auth/SupabaseTokenVerifier.ts>)
- new: [Backend/CloudflareMultiplayerPoC/src/match/Initial13.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/Initial13.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/src/results/TrustedResult.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/results/TrustedResult.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/src/worker.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/src/worker.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/test/differential.test.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/test/differential.test.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/test/engine.test.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/test/engine.test.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/test/gateway.test.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/test/gateway.test.ts>)
- new: [Backend/CloudflareMultiplayerPoC/test/master8-http-lifecycle.test.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/test/master8-http-lifecycle.test.ts>)
- new: [Backend/CloudflareMultiplayerPoC/test/master8-initial13.test.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/test/master8-initial13.test.ts>)
- new: [Backend/CloudflareMultiplayerPoC/test/master8-online-soak.test.ts](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/test/master8-online-soak.test.ts>)
- modified: [Backend/CloudflareMultiplayerPoC/test/native/CoreMinimal.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/test/native/CoreMinimal.h>)
- modified: [Backend/CloudflareMultiplayerPoC/test/native/runner.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/test/native/runner.cpp>)
- modified: [Source/Dominonline/Domino3DPrototype.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/Domino3DPrototype.cpp>)
- modified: [Source/Dominonline/DominoBranding.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoBranding.cpp>)
- modified: [Source/Dominonline/DominoCafeHUD.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoCafeHUD.cpp>)
- modified: [Source/Dominonline/DominoCafeMenu.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoCafeMenu.cpp>)
- new: [Source/Dominonline/DominoCloudOnlineFixture.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoCloudOnlineFixture.cpp>)
- new: [Source/Dominonline/DominoCloudOnlinePIETest.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoCloudOnlinePIETest.cpp>)
- modified: [Source/Dominonline/DominoMainMenuWidget.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.cpp>)
- modified: [Source/Dominonline/DominoMainMenuWidget.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoMainMenuWidget.h>)
- modified: [Source/Dominonline/DominoMaster6Test.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoMaster6Test.cpp>)
- new: [Source/Dominonline/DominoMaster8Test.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoMaster8Test.cpp>)
- modified: [Source/Dominonline/DominoMatchViewModel.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoMatchViewModel.cpp>)
- modified: [Source/Dominonline/DominoMatchViewModel.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoMatchViewModel.h>)
- modified: [Source/Dominonline/DominonlineAccountSubsystem.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountSubsystem.cpp>)
- modified: [Source/Dominonline/DominonlineAccountSubsystem.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountSubsystem.h>)
- modified: [Source/Dominonline/DominonlineQAControlCenter.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineQAControlCenter.cpp>)
- new: [Source/Dominonline/DominoOnlinePresentation.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoOnlinePresentation.cpp>)
- new: [Source/Dominonline/DominoOnlineTransport.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoOnlineTransport.cpp>)
- modified: [Source/Dominonline/DominoPlayerController.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPlayerController.cpp>)
- modified: [Source/Dominonline/DominoPlayerController.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPlayerController.h>)
- new: [Source/Dominonline/DominoPresentationState.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPresentationState.cpp>)
- new: [Source/Dominonline/DominoPresentationState.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPresentationState.h>)
- modified: [Source/Dominonline/DominoPrototypeHUDWidget.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPrototypeHUDWidget.cpp>)
- modified: [Source/Dominonline/DominoPrototypeHUDWidget.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoPrototypeHUDWidget.h>)
- modified: [Source/Dominonline/DominoSeatLobbyWidget.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoSeatLobbyWidget.cpp>)
- modified: [Source/Dominonline/DominoShufflePresentation.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoShufflePresentation.cpp>)
- modified: [Source/Dominonline/DominoShufflePresentation.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoShufflePresentation.h>)
- modified: [Source/Dominonline/DominoTransportProtocol.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoTransportProtocol.cpp>)
- modified: [Source/Dominonline/DominoTransportSubsystem.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.cpp>)
- modified: [Source/Dominonline/DominoTransportSubsystem.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominoTransportSubsystem.h>)
- new: [tools/validate_master8_loopback.ps1](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/tools/validate_master8_loopback.ps1>)
- new: [tools/validate_master8_p0.ps1](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/tools/validate_master8_p0.ps1>)
- new: [tools/validate_master8_regressions.ps1](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/tools/validate_master8_regressions.ps1>)
- new: [MASTER_8_0_PLAN.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/MASTER_8_0_PLAN.md>)
- new: [Docs/CLOUDFLARE_ONLINE_PRESENTATION.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Docs/CLOUDFLARE_ONLINE_PRESENTATION.md>)
- new: [Docs/MASTER8_INTERNET_ANDROID_READINESS.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Docs/MASTER8_INTERNET_ANDROID_READINESS.md>)
- new: [MASTER_8_0_CLOUDFLARE_ONLINE_REPORT.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/MASTER_8_0_CLOUDFLARE_ONLINE_REPORT.md>)

Manifest: [change-inventory.json](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/change-inventory.json>). [Baseline](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Baseline/manifest.json>) qorunub. Yeddi protected config və 15 native rule/GameMode mənbəyi dəyişməyib: [config hash yoxlaması](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/protected-config-checks.json>), [native rule yoxlaması](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/native-rule-preservation.json>). Əvvəlki 52 Content status sətri saxlanılıb, əlavə Content status dəyişikliyi yoxdur; bütün əvvəlki dirty binary-lər üçün ayrıca başlanğıc hash-i olmadığı açıq qeyd edilir: [asset status müqayisəsi](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/asset-status-preservation.json>). Stage/commit edilməyib.

## 4. Cloudflare transport implementation

**PASS — lokal native HTTP/WS.** Mövcud `UDominoTransportSubsystem` account sahibini, connection generation-u, create/join, ticket/WS, snapshot request, pending action və recovery-ni idarə edir. Normal endpoint `[Dominonline.Online] BaseUrl` ilə HTTPS tələb edir; TLS yoxlaması zəiflədilməyib. Bu tapşırıq config-ə endpoint/credential yazmır. Yalnız Editor+Windows+development automation-da açıq `-DominoMaster8Worker` bayrağı `http://127.0.0.1:18786` istisnasını verir.

POST `/matches/:id/join` yalnız doğrulanmış `join_match` envelope qəbul edir. Yeni üzvlük serialized transaction daxilində cari revision-a bağlanır; gameplay-in exact revision yoxlaması saxlanılır. Mövcud üzvün menu re-entry-si eyni seat/hand/timer-i dəyişmədən bounded canonical receipt qaytarır və ticket/snapshot yoluna keçir. Bu son kənar hal gateway və active-match soak testlərində ayrıca yoxlanılıb; tam app-restart native login axını **NOT TESTED**.

Recovery altı cəhd/90 saniyə ilə məhduddur; pending ACK üçün 15 saniyə timeout, capped backoff və eyni canonical move ID ilə retry var. Revision conflict əvvəlcə mövcud WS üzərində fresh snapshot gözləyir. Account owner dəyişməsi/logout həssas vəziyyəti təmizləyir. `4002` superseded session terminaldır və köhnə private view silinir. [arxitektura müqaviləsi](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Docs/CLOUDFLARE_ONLINE_PRESENTATION.md>)

## 5. Menu and lobby integration

**PASS.** Mövcud premium “OYNA” səthində “ONLAYN OYNA”, otaq yarat/qoşul, 32 hex dəvət kodu, dörd seat, hazır və start marşrutu əlavə edilib. Credential UI-yə verilmir. Auth/endpoint hazır olmadıqda Azərbaycan dilində səbəb göstərilir. Təkrar klik/pending input gating mövcuddur.

Son dörd native proses menu-nun real button delegate-lərindən create/join edib; controller/HUD vasitəsilə seat/ready/start və gameplay göndərib. Bu, fiziki insan klik/touch sınağı deyil. [dörd menu-entry sübutu](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client0-menu-entry.json>), [dörd hazır oyunçu şəkli](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client0-lobby-ready.png>). Hər client üçün `clientN-menu-entry.json`, `clientN-summary.json` var. Son summary-lərdə `cleanMenu`, `overlayReleased`, `menuSurfaceVisible` hamısı true-dur.

Lobby panelində aşağı action-lar scroll vasitəsilə əldə olunur. Bütün ölçü/touch/klaviatura kombinasiyalarının ayrıca vizual matrisi **NOT TESTED**. Qəsdən lobby tərk etmə/retention siyasətinin tam native UI E2E-si ayrıca tamamlanmalıdır; backend leave/TTL cleanup testləri keçib.

## 6. 3D presentation adapter

**PASS.** `FDominoPresentationState` və `FDominoPresentationPlayer` adi value-lardır: UObject, replication və rule mutation yoxdur. UDP variantı mövcud actor state-dən, Worker variantı validated remote view-dən oxuyur. Controller, board visualizer, cafe HUD, seat lobby, shuffle/character event və brand readiness eyni təqdimat səthini istifadə edir.

Canonical tile ID ilə oriented endpoint/sequence/side ayrıca qorunur. Öz exact hand-i və opponent count-ları ayrıdır; settled-hand result-ları yeni live hand kimi istifadə edilmir. Unix millisecond deadline-ı float-a birbaşa çevrilmir: kiçik relative clock saxlanılır. Yeni paylanma və eyni round daxilində board reset-də 7→7 count uyğunluğu input-u açmır; fresh private snapshot tələb olunur.

Worker GAME-003 initial-13 state-i match lifetime boyunca saxlayır, [1|1] açılışını və phantom/official award ayrımını təqdim edir. 300 scoring ardıcıllığı dəyişdirilməmiş native C++ qaydası ilə müqayisə edilib. Mövcud extension qaydasındakı 4 və 7 kimi aralıq hədəflər snapshot/event-də qəbul edilir; ilkin room start seçimləri 3/5/6 olaraq qalır.

## 7. Online move handling

**PASS.** Selection, preview və drag mövcud premium HUD/geometry yolundadır. Daimi əl/lövhə/score dəyişməsi yalnız authority event/snapshot-undan gəlir. Action envelope observed revision və fresh move ID daşıyır; ACK/public/private state və recovery baryerləri input-u idarə edir. Rejection preview/pending vəziyyətini buraxır.

Son native qaçışda qəbul edilmiş play/pass əmrləri seat-lərə görə **119, 121, 123, 121** — cəmi **484** olub. `clientN-submissions.jsonl` move ID-ləri `clientN-acks.jsonl` ilə müqayisə edilib. Duplicate, stale revision, wrong turn, tile ownership, illegal side/placement və tie-lock/required-double sərhədləri backend/native contract testlərində yoxlanılıb. Hər mənfi hadisənin ayrıca dörd-native E2E injection-u iddia edilmir. [son acceptance summary](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/summary.json>)

## 8. Four-native-client E2E results

**PASS.** Son qaçış: [Worker acceptance](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/summary.json>). Dörd ayrı PID: **2760, 21680, 14988, 17336**. Match `5353446767994a9f9ea04cc60294b59f`; target 3; **19 əl**; final revision **569**; winner team 0; match wins **3:2**; son physical set score **115:33**.

**417** common revision müşahidəsi, **414** dörd-replica conservation yoxlaması; public board/score uyğunluğu, yalnız own private hands, 28 unikal daş, idle UDP authority və adapter uyğunluğu yoxlanılıb. Dörd final result, dörd own local profile və dörd overlay-siz clean menu təsdiqi var. Bir proses real **D3D11 standalone PIE**, üçü xarici native **NullRHI** client-dir. NullRHI vizual sübut kimi sayılmır.

Node gameplay əmri göndərməyib (**0**); yalnız runtime/JWT/process orchestration, read-only authority müqayisəsi və trusted local reward publisher olub. JWT/JWKS və auth/profile ilkin cavabları izolə fixture-dir, real Supabase login deyil. Əlavə əvvəlki tam native qaçış da 45 əl/revision 1369 ilə saxlanılıb: [əvvəlki qaçış](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-703e8d60-7d9a-4ff4-a30c-83466b22094d/summary.json>).

İcra olunmuş komanda, backend qovluğunda: `node --import tsx scripts/master8-native-online.ts --pie`; log: [native-online-pie-final.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/native-online-pie-final.log>).

## 9. Online reconnection results

**PASS — yeddi actual WebSocket close, fresh ticket/snapshot və əvvəlki seat-ə qayıdış.** Hamısı client 2-də, eyni match/account daxilindədir. Hər drop input-u bağlayıb; sonrakı native state-də seat 2, eyni match, ən az əvvəlki revision, recovered transport və açıq input yoxlanılıb.

- 1. BeforeFirstMove: reviziya 12, seat 2, əl 1; input bağlıdır. [sübut](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client2-drop1.json>)
- 2. OwnTurn: reviziya 15, seat 2, əl 1; input bağlıdır. [sübut](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client2-drop2.json>)
- 3. OtherTurn: reviziya 17, seat 2, əl 1; input bağlıdır. [sübut](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client2-drop3.json>)
- 4. AfterOwnPlacement: reviziya 20, seat 2, əl 1; input bağlıdır. [sübut](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client2-drop4.json>)
- 5. HandCompletion: reviziya 37, seat 2, əl 1; input bağlıdır. [sübut](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client2-drop5.json>)
- 6. PotentialFinalSet: reviziya 165, seat 2, əl 6; input bağlıdır. [sübut](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client2-drop6.json>)
- 7. AfterMatchCompletion: reviziya 569, seat 2, əl 19; input bağlıdır. [sübut](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client2-drop7.json>)

“PotentialFinalSet” 101–0 setinin iki match win verə bilməsini nəzərə alır; bu son qaçışda wins 0:2 ikən baş verib. Qanuni iki-xallıq qələbə səbəbindən mütləq target−1 playing state yaranacağı fərz edilməyib.

Invalid/expired/replayed ticket, duplicate session fencing və stale action backend testlərində ayrıca keçib. Fiziki Wi-Fi söndürülməsi, real operator keçidi, uzun WAN latency və tam tətbiq/proses restart-ından native giriş **NOT TESTED**. Lokal socket recovery bunların hamısının sübutu deyil.

## 10. Security findings

**PASS — icra edilmiş lokal qoruma.** ES256/RS256 verification, issuer/audience/role/expiry, legacy Auth fail-closed/revocation mocks, member-only snapshot/result/ticket, bir istifadəli ticket, identity/session fencing, strict frame/body limits, account/IP/resource budgets, duplicate canonical receipt və transactional state/result integrity testləri keçib. Client-supplied identity/seat header-ləri authority sayılmır. Display name verified identity metadata-sından bounded/controls-stripped mətn kimi gəlir və permission vermir.

DominoQA read-only bölməsi mode, match/seat/turn, ACK/snapshot revision, WS/recovery/input/pending status və canonical error göstərir. Profil/balans yazmır, exact hand və credential göstərmir. Real state-in diaqnostika oxusu ilə dəyişmədiyi reqressiyada yoxlanılıb.

140 acceptance text faylında JWT və logged Bearer credential pattern-i tapılmayıb: [məhdud pattern scan](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/acceptance-credential-pattern-scan.json>). Bu bütün mümkün secret-lərin olmamasının universal sübutu deyil. Protected config/pilot/Supabase faylları hash ilə dəyişməzdir. Real provider auth rotation/revocation, public ingress və geniş abuse/operational sınaq **BLOCKED / NOT TESTED**. UDP-nin əvvəlki shared-key/privacy və host-migration məhdudiyyətləri bu ayrıca online transportla avtomatik həll olunmuş sayılmır.

## 11. Reward integration status

**PASS — yalnız izolə lokal end-to-end receipt/profile zənciri. BLOCKED — real provider persistence.** Native match-in real DO finalization outbox-u privileged local namespace-dən oxunub; ephemeral server key ilə attest edilib; verification-dan sonra real SQLite transaction-da dörd receipt yazılıb; JWT-authenticated own-profile loopback servisi Native AccountSubsystem tərəfindən oxunub.

Mid-transaction fault rollback-də 0 receipt qalıb. Səkkiz concurrent Promise retry-dan yalnız biri yeni commit edib, cəmi dörd own receipt yaranıb. Saxta score ilə attestation rədd edilib. Policy-v1 fixture: qalib completion **15 XP**, digər completion **10 XP**, **0 Coin**; 10+15 bonus şəklində toplanmır. Dörd native account öz gözlənilən XP/Coin-ni təsdiqləyib. [trusted reward proof](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/local-trusted-reward-proof.json>), `clientN-reward.json`.

Bu bir prosesli lokal writer və SQLite fault/reopen sübutudur; real distributed writer, power-loss test, service credentials, production SQL/RLS və real provider hesabına yazı deyil. Client heç bir reward məbləğini authority-yə submit etmir. Production Supabase profili və canlı wallet dəyişdirilməyib.

## 12. ECONNRESET investigation

**PASS — konkret lokal səbəblər, reproducer və recovery sübutu. UNRESOLVED — bütün tarixi/real şəbəkə reset-lərinin ümumi bağlanması.**

Son trace-də iki qəsdən yaradılmış peer reset ssenarisi ayrıdır: tam cavabdan əvvəl reset və 200 header/yarım body-dən sonra reset. İkinci halda `master8_partial_peer_reset` → `master8_partial_body_error` (`ECONNRESET`) → sağlam yeni bağlantıda `master8_http_recovery_complete` ardıcıllığı var. Caller abort ayrıca `AbortError`, gecikən body isə tam uğurlu oxu ilə yoxlanılıb. UTC/PID/loopback peer port-ları saxlanılır; auth header/body loglanmır. [correlated acceptance](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/econnreset-correlated-acceptance.json>), [son trace](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/backend-final-trace-5.jsonl>).

M7-də müəyyənləşdirilmiş oxunmamış request-body → early DO rejection stream lifetime səbəbi və bounded buffered-forward düzəlişi qorunub. Yeni tam suite-də 300 real rejection cavabı və lazy reader diagnostic testi keçib; trace-də planlaşdırılmamış wrapped `body_error` yoxdur. Bu say expected `master8_partial_body_error` probe-unu gizlətmir. Tarixi sübut: [M7 correlated reset](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master7/reset-failure-correlated.json>).

Uğursuz M8 cəhdləri saxlanılıb. `native-online-7` client2 logunda paging-file/RAM allocation fatal error var; onun/forced stop-ların ardınca workerd `WSARecv #64` görünür. Per-socket peer trace olmadığından həmin bütün #64-ləri bir səbəbə qəti bağlamaq olmaz. İlk incremental build-də header/object uyğunsuzluğu ilə `TSharedPtr` crash-i, fixture cadence və near-final scenario səhvləri də düzəldilib. Ağır sınaqlar sonra ardıcıl, client startup-ları pilləli işlədilib. Son iki uğurlu tam online acceptance logu əvvəlki failed cəhdlərlə əvəz edilməyib.

## 13. Unreal tests

**PASS.** Son incremental Windows Editor build: [build-18.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/build-18.log>). Unreal **136/136**, 0 fail: [reqressiya JSON](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Regression-d66e0917efa34bac990fe8ec4bcebd7b/index.json>). Əvvəlki 128 test, M7-nin 3 reconnect testi və M8-in 5 testi seçilib. Yeni testlər presentation/orientation/privacy, relative deadlines, settled result/GAME-003, same-count/new-round/same-round redeal baryeri və extended target snapshot/event-ləridir. Köhnə diaqnostika testinin M8 başlığı/provider BLOCKED mətni yenilənib; mutation/turn/revision yoxlamaları saxlanılıb. Superseded session üçün terminal behavior assertion-u əlavə edilib.

Rendered online PIE **1/1**: [online automation](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/PIE-Automation/index.json>). P0 rendered PIE **1/1**: [P0 automation](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/P0PIE-ef1c757c050c4a9184966685bc616500/Automation/index.json>). Bunlar 136-lıq NullRHI reqressiya sayından ayrıdır.

Kök qovluqda icra olunan komandalar:

```powershell
& 'C:/Program Files/Epic Games/UE_5.8/Engine/Build/BatchFiles/Build.bat' DominonlineEditor Win64 Development '-Project=C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Dominonline.uproject' -WaitMutex -NoHotReloadFromIDE -NoXGE -NoUBA -MaxParallelActions=2
& './tools/validate_master8_regressions.ps1'
& './tools/validate_master8_p0.ps1'
```

İlkin failed regression logları `unreal-regressions-1/2.log` və ayrı unikal report qovluqlarında saxlanılıb. Son nəticə `unreal-regressions-3.log`-dur. Turnkey-nin startup-da başqa platforma SDK statusu göstərməsi Android build/package əməliyyatı deyil.

## 14. Backend tests

**PASS — 94/94, 0 fail; TypeScript check PASS.** [backend-final-4.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/backend-final-4.log>), [typecheck-final-4.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/typecheck-final-4.log>). Bu son suite existing-member resume patch-indən sonra işlədilib; native full-match transport/render sübutları həmin kiçik join kənar halından əvvəlki qaçışdır, active resume/replay/conflict isə son gateway/soak-da ayrıca test edilib.

Bounded real-runtime soak: **4 otaq**, maksimum **2 paralel otaq**, **16 WS upgrade**, **12 reconnect**, **16 malformed frame**, **4 oversized close**, **2 lobby cleanup**. Pilot test cap-ləri genişləndirilməyib. Existing SQLite rollback/concurrency/receipt, complete runtime restart, deadline/alarm race, finalization/TTL cleanup və disabled production testləri keçib. 300 Initial13 native sequence və extension 4/7/no-vote testləri də daxildir. “200 client/50 engine match” testi simulation-dır və dörd native client sübutu ilə qarışdırılmır.

Backend qovluğunda icra olunan əsas komandalar:

```powershell
& 'C:/Program Files/nodejs/npm.cmd' run check
$env:DOMINONLINE_NATIVE_TEST_OUTPUT=(Get-ChildItem -LiteralPath '../../Saved/Master8' -Directory -Filter 'Native-Final-*' | Sort-Object LastWriteTime -Descending | Select-Object -First 1).FullName
$env:DOMINONLINE_LIFECYCLE_TRACE='C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/backend-final-trace-5.jsonl'
& 'C:/Program Files/nodejs/node.exe' --import tsx --test --test-concurrency=1 test/*.test.ts
```

Native runner `scripts/build-native.ps1` ilə ayrıca unikal output-da dəyişdirilməmiş C++ rule source-larından qurulub: `backend-native-build-2.log`. Yeni runner build-i üçün output path yeni olmalıdır; script mövcud output-u overwrite etmir. Saatlarla WAN soak və dört-native active Worker restart E2E **NOT TESTED**.

## 15. Rendered gameplay evidence

**PASS — real D3D11 PIE game window.** Son online qaçışın ayrıca baxılmış şəkilləri:

- [Onlayn panel](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client0-online-panel.png>)
- [Dörd hazır oyunçu](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client0-lobby-ready.png>)
- [Worker gameplay](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client0-playing.png>)
- [Təsdiqlənmiş yekun nəticə](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client0-result.png>)
- [Overlay-siz təmiz menyu](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/Worker-819d035c-9bc1-4aad-9d9a-948836bf3272/client0-menu.png>)

İlkin PIE cəhdinin editor viewport şəkilləri vizual acceptance kimi qəbul edilməyib; son fixture birbaşa real Slate game window çəkir. Rendering device/report D3D11_SM5 göstərir. Üç NullRHI proses şəkil sübutu deyil.

**PASS — P0 drag-preview.** 0|0, 1|5, 2|6, 3|3 və 6|6 hər iki board end-də free drag/endpoint/placement: **30 şəkil**, real Slate down/move/capture/up, endpoint switching, authoritative release, illegal release və capture-loss cancel. [P0 şəkilləri](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/P0PIE-ef1c757c050c4a9184966685bc616500/Images>). Beş təmsilçi ayrıca baxılıb; hamısının əl ilə baxıldığı iddia edilmir. Exact selected face, normal physical preview scale və blank-00 davranışı qorunub. Bəzi P0 capture frame-lərində qismən HUD text görünməsi bütün typography/UI state-ləri üçün acceptance iddiasını məhdudlaşdırır. [vizual baxış indeksi](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/visual-review.json>).

Android touch/device, dörd rendered cihaz və bütün immersive character animation/UI ölçü matrisi **NOT TESTED**.

## 16. LAN regression results

**PASS — real encrypted UDP loopback.** [UDP summary](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/UDPReconnect-3510f88e660f4b80a2b14e8fc8c05529/summary.json>); seed **600001**; bir listen host + üç native client; **9 əl**, **32 pass**, **943** per-process observation, **218** dörd-replica active state conservation yoxlaması. Yekun **3:0**, dörd eyni result, dörd təmiz menyu, hidden-hand isolation PASS.

**6 actual UDP disconnect/re-entry**, epoch fencing ilə: BeforeFirstMove, OwnTurn, OtherTurn, AfterTilePlacement, HandCompletion, AfterMatchCompletion. Server hands/score/result fixture tərəfindən final yaratmaq üçün yazılmayıb. Əmrlər mövcud controller RPC-lərindən gedib.

Kökdə icra: `& './tools/validate_master8_loopback.ps1'`; log: [udp-loopback.log](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/udp-loopback.log>). Bu M7 harness-in yeni M8 evidence root-u və startup memory pacing-i olan nüsxəsidir; M7 logları overwrite edilməyib. Port `127.0.0.1:19877`-dir, auth/directory materialı lokal synthetic fixture-dir. Fiziki dörd insan/same-Wi-Fi, WAN UDP və M7 host-loss mənfi sınağının bu son qaçışda təkrarı **NOT TESTED**; həmin əvvəlki sübutlar M7 reportunda qalır.

## 17. Android readiness

**NOT TESTED — real Android cihazı.** [Android/internet checklist](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Docs/MASTER8_INTERNET_ANDROID_READINESS.md>) hazırlanıb: touch selection/drag/endpoints, safe area/orientation, keyboard/focus, minimum tap targets, font/HUD clipping, background/foreground, lock screen, Wi-Fi↔mobile, pending move recovery və device performance/memory/thermal ölçüləri.

Windows mouse/renderer və desktop responsive reqressiyaları Android fiziki input/rendering nəticəsi deyil. Android build, cook, package, APK/AAB/OBB və signing əmri icra edilməyib. Cihaz sınağı üçün növbəti ayrıca icazəli mərhələdə SDK/NDK/JDK/arm64, manifest/network permission, TLS store və lifecycle yoxlanmalıdır.

## 18. Internet deployment blockers

**BLOCKED — public/cross-network acceptance.** Public HTTPS/WSS endpoint, DNS/TLS, təsdiqlənmiş client endpoint, həqiqi provider issuer/JWKS rotation/revocation, DO rollout/state schema uyğunluğu və əməliyyat səlahiyyəti lazımdır. Mövcud strict v1 client-lər yeni optional display/resolved-result sahələrini tanımaya bilər; uyğun build/protocol rollout və rollback planı tələb olunur.

Trusted production outbox consumer/writer, credential storage/rotation, provider SQL/RLS və real reward policy ayrıca tamamlanmalıdır. Müxtəlif Wi-Fi/operator şəbəkələrində dörd real cihaz, NAT/proxy/firewall, packet loss/high latency, restart/retention və abuse/observability/load sınaqları gözləyir. Cari rate/resource cap-lər, retention, backpressure, billing metrics/büdcə və rollback acceptance checklist-dədir; canlı billing və təsdiqlənmiş xərc proqnozu yoxdur.

Heç bir Worker deploy, public listener/tunnel, production pilot açılması, Supabase production yazısı və Android paketləmə aparılmayıb. Localhost PASS cross-network PASS deyil. [hazırlıq checklist-i](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Docs/MASTER8_INTERNET_ANDROID_READINESS.md>)

## 19. Production GO/NO-GO verdict

**NO-GO — production. PASS — göstərilmiş lokal qəbul scope-u.** Dörd native online participation, actual premium 3D render, authoritative tile/score synchronization, yeddi recovery, LAN reqressiyası və P0 qorunması faktiki sübutla bağlanıb. Safety/protected config və native C++ rule source-ları saxlanılıb.

Production provider persistence/public internet **BLOCKED**. Real Android, uzun WAN soak, bütün restart/device/UI matrisi **NOT TESTED**. Ümumi/tarixi ECONNRESET **UNRESOLVED**. Bu sərhədlər lokal SQLite və synthetic JWT nəticəsi ilə PASS-a çevrilmir.

Son yoxlamanın əsas faylları: [protected configs](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/protected-config-checks.json>), [native rule preservation](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/native-rule-preservation.json>), [resource cleanup](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/resource-cleanup.json>). Stage/commit edilməyib; əvvəlki dirty/untracked iş saxlanılıb.

## 20. Recommended next steps

1. Ayrı icazəli staging planında real auth, retained-member native app-restart axını, lobby intentional leave/retention, long-delay/server-restart matrisi və v1 build compatibility-ni tamamlayın.
2. Trusted outbox → production writer → unique receipt → own provider profile zəncirini həqiqi provider policy/SQL/RLS ilə ayrıca icazəli mühitdə yoxlayın. Lokal receipt PASS-ını canlı iqtisadiyyat GO kimi istifadə etməyin.
3. Deploy üçün ayrıca icazədən sonra TLS/DNS/rollback/observability/billing gate-lərini və dörd müstəqil şəbəkə cihazını yoxlayın. Bu tapşırıq həmin deploy-u icra etmir.
4. Multiplayer/backend etibarlılığı qəbul ediləndən sonra ayrıca icazə ilə Android device test mərhələsinə keçin; touch, typography, lifecycle, memory/thermal və şəbəkə keçidlərini real cihazda təsdiqləyin.
