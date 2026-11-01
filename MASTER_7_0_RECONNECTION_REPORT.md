# DOMINONLINE — MASTER 7.0 RECONNECTION REPORT

18 oktyabr 2026 · UE 5.8.3 · yalnız lokal Windows/Miniflare yoxlaması

Layihə kökü: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline`.
Bu hesabatdakı nisbi fayl və sübut yolları həmin kökə aiddir. Statuslar: **PASS / FAIL / BLOCKED / NOT TESTED / UNRESOLVED**.

## 1. İcra xülasəsi

**PASS — aktiv UDP matçına real geri qoşulma.** Bir listen host və üç ayrıca Unreal client prosesi eyni matçı tamamladı: 9 əl, 32 təsdiqlənmiş keçid, 3:0 nəticə. Eyni client altı dəfə bağlantısını bağlayıb əvvəlki oturacağına qayıtdı. Yeni connection ID, artan epoch, snapshot baryeri, owner-only əl izolyasiyası və dörd təmiz menyu qayıdışı yoxlanıldı.

**PASS — Windows Editor build, 131/131 Unreal reqressiyası, 90/90 backend testi.** Backend-in son üç paralel və bir serial qaçışı ayrı-ayrılıqda 90/90 keçdi. Real UDP üzərindən yanlış imza rədd edildi. Host itkisi sınağı məhdud recovery və otaq/input təmizliyini təsdiqlədi.

**PASS — lokal native Unreal–Worker müqaviləsi.** Həqiqi Worker kodu lokal ES256 JWT-ni yoxladı; native HTTP create/ticket, WebSocket snapshot/move/ack/reconnect, Worker-in dayandırılması və logout yoxlanıldı. Tam Main Menu → Cloudflare → 3D matç yolu **BLOCKED** olaraq qalır.

**BLOCKED — real hesablar üçün etibarlı XP/Coin persistence.** İmzalı nəticə və real lokal SQLite tranzaksiyaları üçün təməl quruldu; oyun hesabının balansına bağlanmayıb. Player-controlled listen host rəqabətli mükafat etibar mənbəyi deyil.

**UNRESOLVED — bütün tarixi ECONNRESET hadisələrinin yekun izahı.** Konkret lokal harness body-lifecycle problemi təkrarlandı və düzəldildi; son məhdud qaçışlarda nəzarətli `/reset` testi xaricində reset görünmədi. Bunun bütün keçmiş və gələcək resetləri aradan qaldırdığı iddia edilmir.

**Production verdict: NO-GO — BLOCKED.** Real provayder/session verification, fərdi transport açarları, tam Cloudflare–3D inteqrasiyası, trusted reward writer və Android cihaz sübutu tamamlanmayıb.

## 2. Authority matrix və tam lifecycle

| Məlumat / mərhələ | UDP listen-host yolu | Cloudflare yolu | Sərhəd və status |
|---|---|---|---|
| Main Menu / təqdimat | Yerli PlayerController və UMG | Remote view yalnız status/müqavilə səviyyəsindədir | UDP PASS; tam Cloudflare menyu marşrutu BLOCKED |
| Hesab kimliyi | AccountSubsystem provayder sessiyasını saxlayır; otaq directory RPC-si girişi yoxlayır | Worker JWT issuer/audience/signature/expiry yoxlayır | Lokal sintetik auth PASS; real provayder NOT TESTED |
| Reconnect kimliyi | İlkin şifrəli controller bağlantısında qeydə alınmış fərdi Ed25519 açarı və server sessiyası | Ticket və Durable Object session fencing | UDP connection continuity PASS; provider identity-nin hostda ayrıca təsdiqi BLOCKED |
| Otaq üzvlüyü | Supabase directory grant + SecureGameInstance room materialı | Worker/PilotGuard və MatchDurableObject | İki ayrı otaq sistemi; bir-birinə qarışdırılmayıb |
| Oturacaq / komanda | GameMode.ControllerSeats; 0/2 və 1/3 | MatchEngine.players / DO | Hər öz nəqliyyatında server authority; UDP PASS |
| Daş paylanması | GameMode.ServerHands və C++ dealer | DO-da MatchEngine hands/dealer | Client paylamır; mövcud qaydalar saxlanılıb |
| Növbə / qanuni gediş | C++ GameMode və TurnState | DO transaction + MatchEngine.apply | Mövcud validatorlardan istifadə olunur |
| Lövhə | Server Board → replicated GameState | DO state/events → remote view | Cloudflare view UDP GameState-ə yazmır |
| Dəqiq əl | ServerHands → owner-only PlayerState.PrivateHand | privateState yalnız həmin üzvün əlini qaytarır | Tətbiq səviyyəsində əl izolyasiyası PASS |
| Hesab / GAME-003 | C++ SetScoreState, MatchState, Initial13PointRule | Mövcud TypeScript engine qaydaları | M7 scoring kodunu dəyişməyib; C++ GAME-003 reqressiyaları PASS |
| Matçın tamamlanması | GameMode authoritative completion / hand review | DO atomic state + finalizations outbox | Bir yolun nəticəsi digərinə authoritative nəticə kimi ötürülmür |
| Nəticə oxuma | Replicated yekun nəticə | Yeni authenticated GET `/matches/:id/result` | DO outbox-dan oxuyur; client score qəbul etmir |
| XP/Coin uyğunluğu | Listen host bunu etibarlı şəkildə təsdiqləyə bilməz | Trusted internal signer / gələcək writer tələb olunur | Təməl PASS; real eligibility/persistence bridge BLOCKED |
| Balans / səviyyə | Mövcud hesab RPC-si və backend ledger authority olmalıdır | Lokal SQLite yalnız izolə receipt sübutudur | Oyun profili dəyişdirilmir; real persistence BLOCKED |
| Menyuya qayıdış | Room metadata, açarlar, routing, widget və pending travel təmizlənir | Transport disconnect/logout private view-u təmizləyir | Lokal icra olunmuş yollar PASS |

Minimum təhlükəsiz arxitektura: mövcud UDP serverini gameplay authority saxla; əvvəlki controller-i kriptoqrafik continuity ilə yenisinə bağla; yeni sahiblik epoch-u və revision baryeri olmadan input açma. Worker gameplay authority-si ayrıca rejim olaraq qalır. Trusted mükafat üçün ayrıca idarə olunan authority və transactional writer lazımdır.

## 3. Təsdiqlənmiş səbəblər və düzəlişlər

1. **PASS — aktiv matça blanket admission qadağası.** Əvvəlki listen-host admission matç başlayandan sonra bütün girişi `FRIEND_ROOM_STARTED` ilə rədd edirdi. İndi yalnız serverdə mövcud, vaxtı bitməmiş session/room/match əlaqəsi reconnect challenge mərhələsinə keçə bilir.
2. **PASS — əvvəlki seat-restore hook-un etibarlı association çatışmazlığı.** Client-in verdiyi seat qəbul edilmir. Oturacaq ilkin controller-dən server tərəfindən götürülür; public key server session registry-sinə bağlanır.
3. **PASS — köhnə controller və köhnə action üçün application fencing yox idi.** İndi epoch + connection ID + artan sequence + authoritative revision mövcud gameplay validatorundan əvvəl yoxlanır.
4. **PASS — recovery-ni köhnə snapshot-un tamamlaması yarışı.** İlk host-loss sınağında köhnə bağlantının son snapshot-u recovery-ni vaxtından əvvəl bitirə bilirdi. Recovery başlananda epoch yadda saxlanılır; yalnız daha yeni təsdiqlənmiş epoch recovery-ni tamamlaya bilər. Bunun üçün reqressiya testi və yenidən real host-loss sınağı keçirildi.
5. **PASS — pending net driver üçün bounded cancellation.** Cəhd deadline-ı yalnız world driver-ə baxmır: PendingNetGame driver də engine failure/cancel yolundan bağlanır. Terminal failure pending travel-i və branding overlay-ni ləğv edir, təmiz menyu world-u açır.
6. **PASS — lokal HTTP body lifetime.** Miniflare ingress-in oxunmamış request stream-ini erkən rədd edən DO-ya ötürməsi response-body reset yarada bildi. Yalnız test harness girişləri bounded buffering ilə stream ownership-i ayırır. Heç bir reset catch/retry ilə gizlədilməyib.
7. **PASS — iki köhnə UI testinin dil asılılığı.** İngiliscə gözləntilər aktiv Azərbaycan dili altında uğursuz oldu. Testlər dili scoped şəkildə seçib əvvəlki dili bərpa edir və Azərbaycan dilində nəticə/auto-pass mətnini də yoxlayır. Məhsulun dili və scoring qaydaları dəyişdirilməyib.

İlkin uğursuz build/test/fixture logları saxlanılıb. İlk host-protocol admission xətası, GUID-lərin lowercase müqaviləsi və fixture-in completion/menu baryerləri qəbul qaçışlarından əvvəl düzəldilib; əvvəlki uğursuz qaçışlar PASS kimi sayılmır.

## 4. Dəqiq dəyişdirilmiş fayllar

Tapşırığın əvvəlində 311 source/tool faylı `Saved/Master7/Baseline/` daxilində saxlanılıb. Git-in əvvəlki dirty/untracked vəziyyəti də oradadır. Dəqiq siyahı `Saved/Master7/modified-files.json`, baseline-a qarşı review diff `Saved/Master7/implementation.diff` faylındadır.

<!-- FILES_START -->
**Dəyişdirilən mövcud source/test faylları:**

- `Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts`
- `Backend/CloudflareMultiplayerPoC/src/worker.ts`
- `Backend/CloudflareMultiplayerPoC/test/disabled-state-worker.ts`
- `Backend/CloudflareMultiplayerPoC/test/lifecycle-trace.ts`
- `Backend/CloudflareMultiplayerPoC/test/reliability.test.ts`
- `Backend/CloudflareMultiplayerPoC/test/verification-worker.ts`
- `Source/Dominonline/DominoDragPIETest.cpp`
- `Source/Dominonline/DominoGameMode.cpp`
- `Source/Dominonline/DominoGameMode.h`
- `Source/Dominonline/DominoGameState.cpp`
- `Source/Dominonline/DominoGameState.h`
- `Source/Dominonline/DominoHandEndTest.cpp`
- `Source/Dominonline/DominoMaster6Network.cpp`
- `Source/Dominonline/DominoMaster6Test.cpp`
- `Source/Dominonline/DominoMaster6WorkerTest.cpp`
- `Source/Dominonline/DominoNetworkFixture.cpp`
- `Source/Dominonline/DominoPlayerController.cpp`
- `Source/Dominonline/DominoPlayerController.h`
- `Source/Dominonline/DominoPlayerState.cpp`
- `Source/Dominonline/DominoPlayerState.h`
- `Source/Dominonline/DominoPrototypeHUDTest.cpp`
- `Source/Dominonline/DominonlineFriendRoomSubsystem.cpp`
- `Source/Dominonline/DominonlineQAControlCenter.cpp`
- `Source/Dominonline/DominonlineSecureGameInstance.cpp`
- `Source/Dominonline/DominonlineSecureGameInstance.h`

**Əlavə edilən source/tool/report faylları:**

- `Backend/CloudflareMultiplayerPoC/scripts/local-reward-ledger.ts`
- `Backend/CloudflareMultiplayerPoC/scripts/master7-local-worker.ts`
- `Backend/CloudflareMultiplayerPoC/scripts/master7-reset-probe.ts`
- `Backend/CloudflareMultiplayerPoC/src/results/TrustedResult.ts`
- `Backend/CloudflareMultiplayerPoC/test/buffered-forward.ts`
- `Backend/CloudflareMultiplayerPoC/test/master7-forward.test.ts`
- `Backend/CloudflareMultiplayerPoC/test/master7-lifecycle.test.ts`
- `Backend/CloudflareMultiplayerPoC/test/master7-rewards.test.ts`
- `Docs/UDP_RECONNECT_PROTOCOL_V1.md`
- `MASTER_7_0_ANDROID_TEST_PLAN.md`
- `MASTER_7_0_PLAN.md`
- `MASTER_7_0_RECONNECTION_REPORT.md`
- `Source/Dominonline/DominoReconnect.cpp`
- `Source/Dominonline/DominoReconnect.h`
- `Source/Dominonline/DominoReconnectStatusWidget.cpp`
- `Source/Dominonline/DominoReconnectStatusWidget.h`
- `Source/Dominonline/DominoReconnectTest.cpp`
- `Source/Dominonline/DominoUdpReconnectClient.cpp`
- `Source/Dominonline/DominoUdpReconnectServer.cpp`
- `tools/validate_master7_host_loss.ps1`
- `tools/validate_master7_invalid_proof.ps1`
- `tools/validate_master7_loopback.ps1`
- `tools/validate_master7_regressions.ps1`
<!-- FILES_END -->

## 5. Reconnection arxitekturası

Müqavilə: [UDP_RECONNECT_PROTOCOL_V1.md](Docs/UDP_RECONNECT_PROTOCOL_V1.md).

- Əvvəlki şifrəli bağlantıda hər proses fərdi Ed25519 keypair yaradır. Private seed yalnız proses yaddaşındadır; host yalnız public key saxlayır.
- Server session ID, seat, room ID, match ID, display name, active connection ID, epoch və action sequence saxlayır.
- Disconnect identity-ni 90 saniyə rezerv edir. Mövcud normal move/pass deadline-ları davam edir; dörd insan otağına bot əlavə olunmur.
- Yeni candidate controller oturacaqsız və şəxsi əlsizdir. Server 10 saniyəlik random challenge-i session/room/match/seat/epoch/new connection ilə bağlayır.
- İmza təsdiqləndikdə challenge istehlak edilir, epoch artır, server eyni seat-i bərpa edir və authoritative state yenidən replicate olunur.
- GameState server-owned match/room ID və monoton revision daşıyır. PlayerState owner-only schema/epoch/revision/digest baryeri daşıyır. Public state və yalnız öz əlini əhatə edən digest uyğun gəlmədən input açılmır.
- Unreal reliable replication/RPC ordering saxlanılıb. Yeni networking stack və client tərəfindən authoritative state yazılması əlavə edilməyib.
- Recovery ən çox altı cəhd, hər cəhd üçün 15 saniyə və ümumi 90 saniyə ilə məhdudlaşdırılıb. Köhnə snapshot recovery-ni dayandıra bilmir.

Compatibility analizi: player-room remote join `DominoReconnectProtocol=1` elan edir. Köhnə build-lər bu serverə səssiz qoşula bilmir; `RECONNECT_PROTOCOL_REQUIRED` alır. Yerli listen-host player-i remote URL yoxlamasından ayrıdır. Managed dedicated admission və Worker WebSocket protocol v1 dəyişdirilməyib. Otaqdakı dörd iştirakçı yenilənmiş eyni build istifadə etməlidir.

## 6. Reconnection təhlükəsizliyi

**PASS — icra olunmuş qoruma:** server-derived seat; room/match binding; challenge expiry; reservation expiry; challenge idempotency; yanlış key/signature; replay; ikinci candidate; active owner; köhnə connection/epoch/revision/sequence; duplicate action; köhnə snapshot-un recovery-ni bitirməsi; owner-only hand projection.

Yanlış imza real dörd prosesli UDP testində yeni candidate controller-in öz server RPC-si ilə göndərildi. Server seat vermədi; client `RECONNECT_PROOF_INVALID` ilə açar/metadata-nı təmizləyib menyuya qayıtdı. Bu injection yalnız açıq Windows Editor automation fixture flag-ləri altında mövcuddur.

**BLOCKED — daha geniş identity/privacy etibarı:** bu iş ilkin qəbul edilmiş şifrəli controller sessiyasının continuity-sini təsdiqləyir. Listen host enrollment zamanı Supabase/Worker provider identity-sini ayrıca yoxlamır. İlkin player-room transport AES materialı ortaqdır; owner-only replication tətbiq izolyasiyasını təmin edir, ortaq açarı bilən zərərli iştirakçının packet capture-dan məxfi əl deşifrəsinə qarşı sübut deyil. Fərdi participant transport keys və independently verified admission lazımdır.

Public session ID/public key oğurluğu imza yaratmağa kifayət etmir. Tam komprometasiya olunmuş private seed-in oğurluğuna qarşı müqavimət iddia edilmir. Logout, account switch və intentional leave in-memory capability-ni təmizləyir. Prosesin öldürülməsindən sonra həmin key ilə recovery və host migration **BLOCKED**.

## 7. ECONNRESET araşdırması

**UNRESOLVED — ümumi/tarixi problemin tam bağlanması. PASS — müəyyən edilmiş lokal harness səbəbi və onun düzəlişi.**

Yeni konkret hadisə: Node PID 23616, request `e550fb66-214c-4777-b30d-6dce3e2347e1`, local port 56521 → `127.0.0.1:56520`, `/create`. UTC 17:48:42.101-də 503 response headers gəldi; .103-də socket `ECONNRESET`; .105-də `response.text()` body error qeydə alındı. `disabled_dispose_begin` yalnız body error-dan sonra .105-də başladı. Bu hadisə sadəcə final teardown ilə izah edilmir.

Sübut: `Saved/Master7/reset-failure-correlated.json`, `backend-final-trace.jsonl`, `backend-final-serial.log`. Fix-dən əvvəlki serial run **FAIL — 88/89**. Hədəf təkrarlarında 8 qaçışdan 2-si həmin body termination ilə uğursuz oldu (`reset-focused-*.log`).

Minimal probe 1,200 real sorğunu müqayisə etdi: birbaşa Worker yollarında reset olmadı; oxunmamış body-ni DO-ya ötürən `/object/early` variantında 150 sorğudan 2 reset görüldü; body-ni oxuyan DO variantlarında 300/300 tam cavab alındı. Probe nəticəsi: `reset-object-probe.json`; script: `scripts/master7-reset-probe.ts`. Bu, lokal stream-lifetime səbəbinə nəzarətli dəlildir, production ingress iddiası deyil.

`test/buffered-forward.ts` request body-ni mövcud limit daxilində oxuyub yeni Request ilə local DO-ya ötürür. `disabled-state-worker.ts` və `verification-worker.ts` bunu istifadə edir; production Worker-ə auth bypass və ya ümumi retry əlavə edilməyib. Fix-dən sonra hədəf 8/8, yeni 300-sorğulu real Worker/DO reqressiyası və son 3 paralel + 1 serial tam suite keçdi. Son acceptance trace-də yalnız dörd qaçışın qəsdən yaratdığı `/reset` socket xətaları var; real body error yoxdur.

Diaqnostika request correlation ID, UTC, PID, local/remote address/port, socket ID, lifecycle, response/body completion, cancellation, byte counts və canonical error code saxlayır. Auth header, token, parol, signature və payload loglanmır. Diaqnostikanın eager reader yaradıb testdən sonra xətaya səbəb olduğu ayrıca ara dəyişiklik düzəldilib; onun uğursuz logları `backend-concurrent-*.log` kimi saxlanılıb.

Qalan məhdudiyyət: daha uzun soak, müxtəlif workerd/Node versiyaları və real şəbəkə peer-i sınaqdan keçirilməyib. Bütün keçmiş resetlərin eyni səbəbdən yarandığı sübut edilməyib; ümumi status buna görə UNRESOLVED saxlanılır.

## 8. Cloudflare–Unreal E2E sübutu

**PASS — `Saved/Master7/Worker-df332e5c-2e3b-46bf-a28d-b034ca5e19a9/`.** `Automation/index.json`, `native-summary.json`, `native.log`, `lifecycle.jsonl` və `worker-stopped.json` baxılmalıdır.

Həqiqi `src/worker.ts` yalnız `127.0.0.1:18786` üzərində Miniflare-də işləyib. JWT-lər izolə lokal ES256 keypair ilə imzalanıb; trusted JWKS və login/profile cavabları fixture-dir. Real provayder auth-u deyil.

Native Unreal HTTP create/ticket, WebSocket private snapshot, qanuni daş 11 yerləşdirilməsi, authoritative revision 16 təsdiqi, HTTP ilə müqayisə, reconnect snapshot-u, actual Worker stop, unavailable ticket və logout cleanup icra olunub. Bitməmiş matçın `/result` sorğusu native client-də real 409 `result_not_ready` qaytardı. Digər üç identity setup üçün Node HTTP orchestration-dır; dörd Unreal Worker client-i kimi təqdim edilmir.

Yeni GET `/matches/:id/result` yalnız authenticated üzvə completed DO outbox nəticəsini qaytarır; yanlış hesab, expired session, ready olmayan nəticə və client-supplied POST reward yoxlamaları local backend inteqrasiya testində keçib. Nəticə payload-unda gizli hands yoxdur və `rewardPersistence: blocked` açıqdır.

**BLOCKED — tam Main Menu → Cloudflare room → café 3D → full match → result submission.** Mövcud 3D tile/board/HUD controller axını replicated C++ GameState/PlayerState-dən oxuyur; Worker isə ayrı remote view və ayrı match engine idarə edir. Authenticated menu create/join/seat action routing və vahid presentation adapter yoxdur. Worker snapshot-unu UDP authoritative GameState-ə yazmaq iki authority yaradardı; bu edilməyib. Tam 3D Worker matçı PASS kimi sayılmır.

## 9. Nəticə və mükafat bütövlüyü / persistence

**PASS — təhlükəsiz lokal təməl.** `TrustedResult.ts` authoritative completed match üçün sabit canonical schema, match/finalization identity, dörd unikal seat/user, team/winner/scores və HMAC attest/verify seam verir. Bu signer HTTP client endpoint-i deyil, authority daxilində çağırılmaq üçündür.

`scripts/local-reward-ledger.ts` real lokal SQLite-də `BEGIN IMMEDIATE`, match üzrə unique canonical result və `(match,user)` unique receipt istifadə edir. Dörd receipt bir transaction-da yazılır. Eyni nəticə idempotentdir; ziddiyyətli ikinci nəticə rədd edilir. İlkin yazılış, simulated mid-transaction fault/rollback, timeout-dan sonra təkrar, səkkiz concurrent Promise sorğusu, saxta/digər key ilə imza, səhv account/expired local session receipt sorğusu və DB connection close/reopen yoxlanılıb.

Mövcud SQL seed siyasəti: qalib completion 15 XP, digər completion 10 XP; online Coin qaydası disabled olduğundan 0 Coin. 10+15 əlavə bonus kimi verilməyib. Level helper yalnız verilmiş authoritative threshold cədvəlindən hesablayır; test 0/100/200/300/400 sərhədlərini yoxlayır. Bu policy-v1 fixture canlı konfiqurasiya deyil.

**BLOCKED — həqiqi oyun hesabının persistence-i.** DO finalizations outbox → trusted signer/writer → backend profile/ledger bridge hələ yoxdur. Lokal ledger provider auth-u həyata keçirmir; receipt session-u trusted caller-dən gəlməlidir. Process-crash/power-loss sınağı deyil, real SQLite üzərində fault injection və reopen sınağıdır. Client SaveGame və real Supabase profili bu təməllə əvəz edilməyib; heç bir canlı XP/Coin dəyişməyib.

## 10. Frontend və DominoQA

**PASS — Azərbaycan dilində bounded recovery feedback və təmiz lifecycle.** Bağlantı itkisi, cəhd sayı, snapshot gözləməsi, bərpa, session expiry və matç/host unavailable vəziyyətləri göstərilir. Uğur yalnız yeni epoch və uyğun snapshot-dan sonra göstərilir. Terminal failure pending travel/overlay-ni bağlayır və menyunu açır. Banner noninteractive-dir, controller world-u ilə silinir; premium café/material/camera/furniture yenidən dizayn edilməyib.

DominoQA read-only multiplayer bölməsi connection ID, epoch, room/match ID, seat, authoritative revision, son tətbiq edilmiş snapshot, snapshot readiness, pending action, attempts, remaining timeout, canonical transport error, Worker mode və reward-blocked vəziyyətini göstərir. Token, encryption key, private seed, dəqiq əl və balans dəyişdirmə əməliyyatı yoxdur.

Diaqnostika testinin təkrar oxumaqla score/action state-i dəyişmədiyi yoxlanılıb. Fiziki Android UI və bütün recovery banner-lərinin ayrıca screenshot matrisi **NOT TESTED**; real NullRHI fixture state/widget/model yoxlaması rendered screenshot kimi göstərilmir.

## 11. Dörd prosesli UDP E2E və mənfi sınaqlar

**PASS — son gameplay qaçışı:** `Saved/Master7/Reconnect-54e51e084ab04aa0bc6302544eab001b/summary.json`.

Transport: real encrypted UDP `127.0.0.1:19877`; seed 600001; bir listen host + üç ayrıca client; ilkin 28 daşın unikal ownership-i; normal target 3; son nəticə 3:0. Server əlləri/score/winner fixture tərəfindən nəticə yaratmaq üçün yazılmayıb; driver öz controller RPC-lərindən istifadə edir.

- 9 əl, 32 təsdiqlənmiş pass, 946 per-process state observation.
- 217 ortaq aktiv-turn vəziyyətində 28 daşın conservation/unikal ownership-i dörd real replica arasında müqayisə olunub.
- Altı actual transport disconnect və eyni prosesin recovery-si: BeforeFirstMove, OwnTurn, OtherTurn, AfterTilePlacement, HandCompletion, AfterMatchCompletion.
- Epoch 1 → 2 → 3 → 4 → 5 → 6 → 7; hər dəfə yeni connection ID və eyni server match ID/seat.
- Hər dövrdə host connected count-un 3-ə düşməsini və sonra 4-ə qayıtmasını müşahidə edib. Recovered non-host replica-da other private tiles = 0.
- Bütün hand-result və final signature-lar uyğun gəlib; dörd result widget və dörd overlay-free, room-metadata-cleared menu return təsdiqlənib.

Sübutlar: `cycle1-seat2.json` … `cycle6-seat2.json`, `interrupted-seat2-cycle*.json`, `states0.jsonl` … `states3.jsonl`, `observed*.json`, `completed*.json`, `hand*-seat*.json`, `return*.json`, `process0.log` … `process3.log`.

**PASS — host departure/deadline/timeout:** `Saved/Master7/HostLoss-OwnTurn-391050ed861247828e8cce38be15194a/summary.json`. Bir non-host öz növbəsində intentional leave etdi; bot əvəzləməsi olmadı, mövcud deadline gedişi/keçidi irəlilətdi. Sonra host ayrıldı; qalan client-lər bounded recovery-dən sonra `RECONNECT_TIMEOUT`, zero remaining time, epoch/key/room cleanup, overlay=false və dörd işlək menyu ilə tamamlandı. `recovered2.json` / `recovered3.json` bunları qeydə alır. Host migration iddiası yoxdur.

**PASS — real yanlış proof:** `Saved/Master7/InvalidProof-a7579af807c4439daa7eee9dca7601da/summary.json`. Dörd real prosesdə seat 2 ilk move-dan əvvəl ayrıldı, yeni encrypted candidate bağlantısından yanlış imza RPC-si göndərdi; serverdə humans=3 qaldı, yeni seat ownership verilmədi, client təmiz menyuya qayıtdı.

**PASS — unit/pure security scenarios:** invalid session/room/match, challenge expiry, reservation expiry, replay, iki candidate, aktiv owner, yanlış key, köhnə epoch/connection/action, duplicate sequence və snapshot ordering. Bunlar real UDP process sınağı ilə qarışdırılmır.

**NOT TESTED — ayrıca real UDP prosesində** host işləyərkən 90 saniyəni keçmiş reservation-a qayıtma, iki zərərli client-in eyni seat-i eyni anda reclaim etməsi, stolen private seed, tam packet blackhole və Internet/NAT fasiləsi. Müsbət transport interruption engine failure injection ilə həqiqi UDP socket-i bağlayır; fiziki router/adapter söndürülməsi deyil.

## 12. Unreal testləri və build

**PASS — `DominonlineEditor Win64 Development`.** Son build: `Saved/Master7/build-last.log`. Əvvəlki acceptance və epoch-barrier build logları da saxlanılıb. Android target build/cook/package işlədilməyib.

**PASS — 131/131:** `Saved/Master7/Regression-869f04189ae44be7a21a7d2af67df1a8/index.json`. 128 əvvəlki seçilmiş lokal test + üç M7 reconnect testi. `tests.txt` dəqiq selection-u saxlayır. Suite GAME-003/Initial13, full-match simulation, replicated hands, menu recovery, existing transport/Worker contract codecs, rewards, board orientation və P0 actor/placement tests-i əhatə edir. `-Phase9Matches=25` istifadə edilib; bu simulyasiyalar real UDP matçı kimi sayılmır.

Yeni testlər: `Dominonline.Master7.Reconnect.OwnershipSecurity`, `.SnapshotIntegrityPrivacy`, `.ClientProofBinding`. Sonuncu köhnə snapshot-un recovery-ni bitirməsinə qarşı reqressiyanı da yoxlayır.

İlkin 129/131 dil-asılı **FAIL** sübutu `Saved/Master7/Regression/index.json`-da saxlanılıb; zəiflədilmiş test və ya gameplay qaydası dəyişikliyi ilə gizlədilməyib. Engine Experimental Toolset Python startup xətaları və istifadə olunmayan platformaların SDK warning-ləri loglarda görünə bilər; lokal automation test nəticələri ayrıca JSON-dan götürülüb.

**PASS — ayrıca rendered PIE P0 acceptance, 1/1.** `Saved/Master7/P0-PIE/index.json` və `p0-pie.log`; Windows Editor D3D11, Azərbaycan dili, real Slate mouse down/move/capture/up. 0|0, 1|5, 2|6, 3|3 və 6|6 hər iki board end-də; free-drag/endpoint/placement üçün **30 yeni screenshot** `Saved/Master7/P0-PIE-Images/` daxilindədir. Endpoint switching, authoritative release, illegal release və capture-loss cancel yoxlanıldı. Beş təmsilçi screenshot ayrıca vizual baxışdan keçirildi: 0|0 blank üzü gözləniləndir, nonzero pip-lər görünür, preview miqyası normaldır. Bütün 30 şəkil çəkilib; hamısının ayrıca əl ilə vizual baxışı iddia edilmir. Əvvəlki P0 screenshot-ları dəyişməyib. Bu Windows mouse/renderer sübutudur; Android və ayrıca şəbəkəli rendered match deyil.

## 13. Backend testləri

**PASS — TypeScript check və son 90/90 suite.** `backend-check-acceptance.log`, `backend-acceptance-1.log`, `backend-acceptance-2.log`, `backend-acceptance-3.log`, `backend-acceptance-serial.log`.

İlk acceptance `npm.cmd test` yeni izolə output-da native C++ differential runner-i yenidən build etdi; sonrakı qaçışlar eyni yeni runner-dən istifadə etdi. Dəst 32 dealer tapes, 1512 native placement scenario, scoring/timeout müqayisələri, real local SQLite/DO, signed JWT gateway, WebSocket fencing/privacy və M7 lifecycle/result/reward testlərini əhatə edir. 90 rəqəmi top-level test sayıdır, 1512 ayrıca Unreal automation testi demək deyil.

`master7-forward.test.ts` real workerd/DO üzərindən 300 erkən 503 rejection cavabının tam body-si ilə tamamlanmasını yoxlayır. `master7-lifecycle.test.ts` diaqnostikanın oxumanı erkən başlatmadığını və real body error-u catch/suppress etmədiyini yoxlayır. Native result testlərinin fixture near-completion state-i full gameplay E2E kimi sayılmır.

**NOT TESTED — production infrastructure / real provider / production database.**

## 14. Android hazırlığı

**NOT TESTED — real cihaz, mobil renderer və fiziki touch.** Android APK/AAB/OBB build, cook, package, sign və install edilməyib.

[MASTER_7_0_ANDROID_TEST_PLAN.md](MASTER_7_0_ANDROID_TEST_PLAN.md) iki cihaz sinfi, 720×1280/1280×720, cutout/safe-area, beş pip nümunəsi və iki board end, touch release/cancel, Wi-Fi kəsilməsi, background/resume/process death, socket permissions, mobile materials, yaddaş/frame-time/termal ölçü, eyni nəticə və resource cleanup üçün konkret 14 addım verir. Sonrakı packaging mərhələsi ayrıca icazə tələb edir.

Mövcud touch/camera və mobile presentation kodu saxlanılıb; Windows responsive/unit testləri cihaz PASS-i deyil. Proses yaddaşındakı reconnect key səbəbindən Android OS prosesinin öldürülməsindən sonra eyni seat recovery-si **BLOCKED**. Manifest/SDK/mobile OpenSSL və real performance fərziyyələri cihaz mərhələsində yoxlanmalıdır.

## 15. Qalan maneələr

- **BLOCKED:** independently verified provider/session → UDP admission və fərdi participant transport keys.
- **BLOCKED:** Cloudflare room/seat/actions → mövcud 3D presentation üçün vahid authority adapter və real dörd-native-client tam matç.
- **BLOCKED:** authoritative finalization → trusted transactional profile/reward writer; real account XP/Coin persistence.
- **BLOCKED:** host migration və proses-death recovery; bunlar client connection continuity-dən fərqli işdir.
- **UNRESOLVED:** bütün tarixi ECONNRESET hadisələrinin universal izahı və daha uzun/dəyişən platformalı soak.
- **NOT TESTED:** real Internet/NAT, provider revocation, Android device/render/touch/background/performance və production infrastructure.

## 16. Production verdict və qoruma sərhədi

**NO-GO — BLOCKED.** Lokal P0 reconnect uğuru bu maneələri aradan qaldırmır.

Git stage/commit/reset və başqa destructive Git əməliyyatı aparılmayıb. Əvvəlki dirty/untracked source backup-ları saxlanılıb. Cloudflare deploy, production Supabase mutation, production secrets access/change, public hosting publication və Android packaging yoxdur. Game/Worker fixture-ləri loopback üzərindədir. Lokal testlər əvvəlcədən mövcud izolə in-memory pilot bindings istifadə edir; production config aktivləşdirilməyib.

`Saved/Master7/protected-config-checks.json`: DefaultAccount/Engine/Game/Editor, Supabase config, wrangler main və pilot-local konfiqurasiyalarının SHA-256-ları MASTER 6 baseline ilə eynidir. `p0-source-preservation.json`: production drag/placement/gesture mənbələri tapşırığın əvvəlindən dəyişməyib. P0 testində yalnız yeni evidence-output seçimi əlavə edilib; əvvəlki screenshot faylları əvəz edilmir.

## 17. Dəqiq təkrar əmrləri və MASTER 8.0

Layihə kökündə Windows build:

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat' DominonlineEditor Win64 Development '-Project=C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=2
```

Unreal workflow-larını ardıcıl işlədin; bu kompüterdə əlavə beşinci Editor process-i yaddaş limitinə çata bilər:

```powershell
& './tools/validate_master7_regressions.ps1'
& './tools/validate_master7_loopback.ps1'
& './tools/validate_master7_host_loss.ps1' -Scenario OwnTurn
& './tools/validate_master7_invalid_proof.ps1'
```

`Backend/CloudflareMultiplayerPoC` daxilində:

```powershell
npm.cmd run check
npm.cmd test
node --import tsx --test test/*.test.ts
node --import tsx --test --test-concurrency=1 test/*.test.ts
node --import tsx scripts/master7-local-worker.ts
node --import tsx scripts/master7-reset-probe.ts
```

Socket trace üçün `DOMINONLINE_LIFECYCLE_TRACE`-i yeni lokal JSONL yoluna təyin edin. Native runner-in əvvəlki output-unu qorumaq üçün `DOMINONLINE_NATIVE_TEST_OUTPUT`-i əvvəlcədən mövcud olmayan yeni lokal qovluğa təyin edin; native build script mövcud override qovluğunu əvəz etmir.

Rendered P0 üçün Editor-i `-game/-NullRHI` olmadan `-d3d11 -DominoDragPIE -culture=az` ilə başladın; `-ExecCmds="Automation RunTests ^Dominonline.P0.DragPreview.PIE$"`, `-TestExit="Automation Test Queue Empty"`, `-ReportExportPath=".../Saved/Master7/P0-PIE"`, `-DominoDragEvidenceRoot=".../Saved/Master7/P0-PIE-Images"` və `-abslog=".../Saved/Master7/p0-pie.log"` verin. Bu fixture real Slate mouse capture/down/move/up hadisələri göndərir və desktop cursor-u idarə edir.

MASTER 8.0 prioritetləri:

1. UDP admission üçün provayder tərəfindən təsdiqlənmiş identity/session və fərdi encryption materialı; revocation və malicious peer sınaqları.
2. Worker-in tək authority olduğu açıq transport mode altında menu/lobby/action və 3D presentation adapter; dörd real native client ilə tam match/result E2E.
3. DO finalization outbox-dan trusted transactional reward writer-ə izolə inteqrasiya; real account/session isolation, process-crash persistence və replay/conflict testləri.
4. ECONNRESET üçün uzun soak və upstream runtime/packet sübutu; fixture fix-in sərhədindən kənar hadisələri ayrıca bağlamaq.
5. Ayrı packaging icazəsindən sonra Android real cihaz matrisi, background/resume, render/touch/performance; yalnız sonra production readiness qərarı.
