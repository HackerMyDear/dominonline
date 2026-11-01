# Phase 5 — operator üçün icra edilməmiş prosedurlar

Bu sənəddəki cloud yazı əmrləri **bu mərhələdə icra edilməyib** və cari icazəyə daxil deyil. Hazırda `PILOT_ENABLED=false` saxlanılır. Hazırlıq qərarı NO-GO-dur; [PHASE5_READINESS.md](PHASE5_READINESS.md) bloklayıcıları tətbiq olunur.

## Gameplay açmadan real sessiya yoxlaması

Hər tester öz cihazında öz mövcud legitim Supabase sessiyasından istifadə etməlidir. Tokeni chat, fayl, shell literalı, clipboard history, terminal transcript və log-a ötürməyin. Agent sizdən tokeni chat-a göndərməyi istəmir. Dörd tester bir tokeni paylaşmamalıdır.

Backend qovluğunda lokal hazırlanmış vasitə:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .verification/phase5-verify-session.ps1
```

ExecutionPolicy seçimi yalnız həmin lokal PowerShell prosesinə aiddir; daimi sistem ayarı dəyişdirilmir. Maskalı prompt-a öz sessiyanızı lokal daxil edin. Wrapper tokeni stdin-ə ötürür; fayla və komanda arqumentinə yazmır. Node helper məhz mövcud `SupabaseTokenVerifier.ts`-i real layihənin rəsmi JWKS/Auth endpoint-i ilə işlədir, lokal dörd UUID-ni yoxlayır. Output yalnız approvedSlot ordinalı, alqoritm və boolean nəticələrdir; token, subject UUID, email və private key yoxdur. Process bitəndə cleartext-in RAM-dan fiziki silinməsinə zəmanət iddia edilmir.

Bu yoxlama cloud-da heç nə deploy etmir, gameplay flag-i açmır və match/ticket endpoint-lərinə müraciət etmir. ES256 JWKS GET-dir; mümkün HS256 sessiyası üçün yalnız Auth `/user` GET-dir. `verified=true`, ES256/current kid uyğunluğu və dörd fərqli slot tələb olunur. `matchesRecordedCurrentES256=false` olduqda təxmin etməyin: cari Dashboard key statusunu operator yoxlasın.

**Məhdudiyyət:** bu, real sessiya → eyni lokal verifier → rəsmi Supabase yoxlamasıdır; deployed Worker auth/membership/ticket yolu üçün uçdan uca test deyil. Deployed Worker `false` ikən auth-dan əvvəl 503 verir. Real deployed auth testi üçün flag açılmayacaq; həmin test gələcək ayrıca icazəli pilot mərhələsinə qalır.

## İcradan əvvəl monitorinq

Faktiki Free/Paid planı və account-wide qalıq usage Dashboard-dan təsdiqləyin. Free hədlər: Worker 100k request/gün, HTTP CPU 10 ms, memory 128 MB; DO 100k request/gün və 13k GB-s/gün; SQLite 5M row read/gün, 100k row write/gün, 5 GB account və 1 GB/object. Gündəlik quota UTC 00:00, Bakı vaxtı 04:00-da yenilənir. Mənbələr: [Workers limits](https://developers.cloudflare.com/workers/platform/limits/), [DO pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/), [DO limits](https://developers.cloudflare.com/durable-objects/platform/limits/).

Operator ilk run-dan əvvəl, 5-ci və 15-ci dəqiqədə, sonra alarm/retention tail üçün aggregate delta qeyd etməlidir. Application ping WS protocol ping deyil və Guard çağırışları ayrıca ölçülür. 20:1 yalnız incoming WS billing modelinə aiddir; raw invocation metric sayını avtomatik billing request-i kimi təqdim etməyin.

İlk 15 dəqiqəlik run üçün **təklif olunan**, avtomatik quraşdırılmamış warn/stop hədləri:

- Worker request: 1,000 / 2,000.
- DO billable-ekvivalent proqnozu: 8,000 / 12,000; raw çağırışlar ayrıca saxlanır.
- SQL row write: 10,000 / 15,000; row read: 0.75M / 1M.
- DO duration: 350 / 500 GB-s; storage artımı: 10 / 25 MB.
- Free HTTP CPU p99: 7 / 9 ms və istənilən CPU-limit error-da dayandırma. Deaktiv-path CPU ölçməsi active ES256 yolunun sübutu deyil.
- Gündəlik account-wide hər quota üçün 50%-də xəbərdarlıq, 80%-də operator stop: Worker/DO request 50k/80k, SQL write 50k/80k, SQL read 2.5M/4M, duration 6,500/10,400 GB-s. Storage üçün account 2.5/4 GB, object 0.5/0.8 GB.
- Private-hand/token sızması, unauthorized success, iki işlək logical lease, təkrar nəticə/finalization və state/version pozulması: dərhal stop. Təkrarlanan gözlənilməz 5xx və ya 5 dəqiqədə >1% (ən azı 50 sample) araşdırma/stop; məqsədli `503 pilot_disabled` bu error rate-ə daxil edilmir.

Worker requests/runtime errors/CPU/subrequests üçün mövcud aggregate GraphQL/Dashboard; hər iki DO namespace üçün requests/duration/alarms/storage/SQLite rows; client üçün RTT/reconnect/401/403/429/private-hand isolation izlənməlidir. Guard active-match/lease/receipt ceiling üçün hazır export olmayan sayğaclar PASS kimi işarələnməməlidir. Raw credential/header/body logging açmayın; alert billing hard cap deyil. Yeni ödənişli monitorinq və alert konfiqurasiyası edilməyib.

## Təhlükəsiz rollback planı — yalnız gələcək ayrıca icazədən sonra

1. Operator tester-lərin yeni gedişlərini/reconnect dövrünü dayandırsın. `wrangler whoami` və pinned account/Worker adını yoxlasın.
2. Immediate ingress disable əmri, yalnız gələcək icazə daxilində:

```powershell
'false' | node node_modules/wrangler/bin/wrangler.js secret put PILOT_ENABLED --config wrangler.pilot.local.jsonc
```

3. Real token istifadə etmədən `node .verification/phase5-live-check.cjs` işlədilsin: `/health` 200, create/join/ticket/action/snapshot 503 `pilot_disabled`, WSS 503 və 101 yoxdur. `/health` təkbaşına deaktiv statusun sübutu deyil. Mövcud socket-lərin növbəti mesaj və ticket expiry/close davranışı ayrıca müşahidə edilməlidir; TCP-nin dərhal bağlandığı fərz edilməsin.
4. **Phase 5.1 lokal düzəlişi:** [PHASE51_ROLLBACK_FIX.md](PHASE51_ROLLBACK_FIX.md) deaktiv SQL/attachment yazılarını bloklayır; alarm yalnız metadata-da park edilir. Bu kod hələ deploy olunmayıb, hazırkı cloud versiyasında əvvəlki qüsur qalır. Əvvəl ayrıca icazəli deaktiv deploy və yeni disabled-response yoxlaması lazımdır. Namespace/storage silməyin, production alarm-ını manual trigger etməyin.
5. Kod rollback-i də lazımdırsa `versions list` və remote migration metadata ilə eyni SQLite lifecycle/schema uyğunluğunu yoxlayın. Köhnə `1e7f01bf-4cc5-454e-933b-de405b4f8382` versiyasında data-preservation qüsuru var: düzəliş deploy edildikdən sonra onu təhlükəsiz data-preserving rollback hədəfi saymayın. Gələcək ayrıca icazəli Phase 5.1 deaktiv deploy-un **yeni, yoxlanmış versiya ID-sini** qeyd edin; yalnız həmin düzəlişi saxlayan uyğun versiyanı seçin. Bu mərhələdə rollback əmri icra edilməyib.

6. Rollback-dən sonra literal false-ı yenidən tətbiq edin və disabled checks-i təkrarlayın. Allowlist/IP key binding-lərinin qorunduğunu metadata ilə yoxlayın; secret dəyərlərini ekrana çıxarmayın. Pilot bağlı qalsın.
7. Namespace ID-ləri, migrations `v1`/`v2-pilot-guard`, SQLite cədvəlləri və match data saxlanmalıdır. `delete`, `deleteAll`, destructive SQL, migration reversal, Supabase edit və billing dəyişikliyi prosedura daxil deyil. Cloudflare kod rollback-i storage snapshot restore deyil və lifecycle dəyişməsi rollback-i bloklaya bilər. [Rəsmi rollback məhdudiyyətləri](https://developers.cloudflare.com/workers/versions-and-deployments/rollbacks/).

## Phase 5.1 pause və gələcək resume qaydası

`false`, missing/yanlış enable dəyəri və ya etibarsız pilot policy zamanı constructor SQL yaratmır/migrate etmir; alarm, timeout/cleanup və WebSocket callback-i match/Guard qeydlərinə yazmır. Socket transport-u bağlana bilər. Disabled HTTP/upgrade cavabları əvvəlki kimi qalır.

İlk deaktiv alarm və ya Match WebSocket callback-i həmin obyektin yalnız alarm timestamp-ini `2100-01-01T00:00:00.000Z` (`PAUSED_ALARM`) dəyərinə park edir. Bu rezerv metadata pause marker-idir; SQL/KV pause qeydi, periodik polling və gündəlik cleanup yoxdur. Təkrar callback eyni timestamp-i saxlayır. Constructor marker-i alarm handler-i başlamazdan əvvəl oxuyur; bu, handler daxilində `getAlarm()`-ın null qaytarması və eviction/restart üçün lazımdır. Rezerv tarix normal işləmə tarixi kimi istifadə edilməməlidir.

Gələcək ayrıca icazəli activation özü park edilmiş matçı avtomatik oynatmır. Etibarlı JWT-si olan mövcud üzv əvvəl HTTP snapshot alsın; paused match həmin private DO sorğusunda bir dəfə resume olur. `stateVersion` və public timer event-i bir dəfə artır; sonra fresh ticket və snapshot əsasında davam edilir. Köhnə `expectedVersion` ilə action 409 ala bilər. Park edilmiş socket HTTP resume-dan əvvəl istifadə edilərsə `resume_required` ilə bağlanır.

Resume dəqiq qalan saniyələri bərpa etmir: playing üçün legal move/əl sayına görə tam **5/15/30 saniyə**, round review üçün **30 saniyə**, extension vote üçün **15 saniyə** verir. Əl, board, növbə, hesab və finalization dəyişmir; overdue action/PASS/auto-move/backfill icra edilmir. Match retention ən azı resume-dan 2 saat olur və əvvəlki daha uzun retention qısalmır. Resume state/event/alarm eyni storage transaction-ındadır. İlk enabled private Guard sorğusu reservation retention-ını da ən azı 2 saat edir; active cap saxlanır. JWT/ticket/auth lease uzadılmır: expired connection və köhnə rate windows yalnız enabled rejimdə normal qaydada təmizlənir. Operator freeze müddətindən sonra fresh JWT/ticket tələbini nəzərə alsın.

Pause başlanğıcı ayrıca match qeydinə yazılmır. Flag qısa müddət false olub **heç bir DO callback-i deaktiv vəziyyəti müşahidə etmədən** yenidən true olarsa, park marker-i yaranmır və mövcud wall-clock timer qalır. Bu, dəqiq clock-freeze sistemi deyil; false ikən heç bir gameplay/retention yazısı olmaması və müşahidə edilmiş pause-dan sonra catch-up fırtınasının olmaması zəmanətidir. Production enable/disable eyni Worker versiyasının `env.PILOT_ENABLED` binding-inə əsaslanır; artıq başlamış köhnə versiya əməliyyatını retroaktiv ləğv etmir. Cloudflare rollout/disabled-response yoxlaması yenə tələb olunur.

## Gələcək real-network qəbul matrisi

Yalnız ayrıca activation icazəsindən sonra, bir matçda dörd ayrı hesab və ayrı client-lər:

1. Hər biri real JWT ilə auth olur; seat 0–3 unikaldır; ready/start hüququ düzgün owner-ə aiddir. Eyni UUID-ni müxtəlif header-lə dörd oyuncu kimi təqdim etməyin.
2. Hər snapshot yalnız sahibin private hand-ini göstərsin; rəqiblər üçün yalnız say/public state. Evidence-ə raw hands yazılmasın; client yalnız isolation boolean/count çıxarsın.
3. Qanuni tile/side qəbul, wrong turn, olmayan daş, səhv açılış/side, stale version və qanuni gediş olan PASS rədd. Eyni move ID duplicate-i bir dəfə təsir etsin; dəyişmiş payload eyni ID ilə rədd edilsin.
4. Qanuni gediş olmayanda PASS; 4+ daş üçün 15s, 1–3 daş üçün 30s, gediş yoxdursa 5s timeout; duplicate alarm bir turn-dən çox irəlilətməsin. Tie-carry qadağan lock/alternativ ssenarisi ayrıca yoxlansın.
5. Normal/locked scoring, tie carry, 101 set həddi, rəqib 0 ikən iki match win və target=3 matç sonu yoxlansın. **101 bütün matçın sonu deyil, set həddidir.** Extension/continue mərhələləri yoxlanmalıdır.
6. Graceful və qəfil disconnect, 5/20s offline, başqa şəbəkəyə keçid; fresh ticket və etibarlı JWT ilə eyni state/version-a qayıdış. Local restart testi keçib; client reconnect server eviction/restart persistence-in tam sübutu deyil. Production restart/deploy/fault injection ayrıca icazəsiz edilməsin.
7. Beşinci, allowlist xaricində valid signed hesab 403; missing/expired/tampered token 401; active match cap 429. Fifth-user tokeni yalnız mənfi test üçündür, allowlist-ə əlavə edilməsin.
8. Same-match ikinci session yenisini qəbul edib köhnəni fence edir; köhnə socket action/snapshot edə bilməsin. Cross-match ikinci lease 429 local testdə sübut edilib; bir matçlı pilotda ikinci match cap-i əvvəl işləyə bilər. Eyni ticket replay-də yalnız bir 101; limits/backoff və JWT expiry yoxlansın.

Mövcud `pilot-probe.mjs` setup və ping/RTT vasitəsidir; tam manual gediş validator-u deyil. Qanuni/qanunsuz action matrisi üçün ayrıca təhlükəsiz harness/client hazır olmalıdır. Dörd backend client testini Unreal/Android oyun inteqrasiyası ilə eyniləşdirməyin.
