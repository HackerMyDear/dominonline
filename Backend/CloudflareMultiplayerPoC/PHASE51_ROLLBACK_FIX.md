# Phase 5.1 — deaktiv rollback zamanı məlumatın qorunması

15 oktyabr 2026. **Lokal düzəliş PASS; cloud-a deploy edilməyib. `PILOT_ENABLED=false` saxlanılıb.** Ayrı icazəli yeni deaktiv deploy tövsiyə edilir. Bu hesabat canlı pilot üçün GO deyil.

## Kök səbəb və mutation inventarı

Worker-in `fetch` girişindəki `policy()` yalnız həmin HTTP yolunu qoruyurdu. DO alarm-ları yeni HTTP/JWT yoxlaması olmadan oyanır: `MatchDurableObject.alarm()` birbaşa `onDeadline()`, event/finalization yazıları və expired terminal match üçün `deleteAll()` çağırırdı. `PilotGuard.alarm()` da `clean()` ilə expired limit/reservation/connection qeydlərini silirdi. Constructor schema initialization da false rejimində işləyə bilirdi. WebSocket close/error `release()` vasitəsilə Guard disconnect çağırırdı və deaktiv Guard-dan xəta alırdı. Problem flag-in olmaması deyil, background/lifecycle yollarında onun yoxlanmaması idi.

Yoxlanmış persistent yazı yolları:

- **Worker:** birbaşa storage yoxdur; preauth/auth-failure/HTTP/join/ticket/upgrade/reserve/cancel/action və Match/Guard RPC-ləri var. Bütün ictimai match yollarında policy/JWT/allowlist qalır. `scheduled`, `setTimeout` və `setInterval` production handler-i yoxdur.
- **MATCHES constructor/create:** SQL cədvəlləri, schema compatibility ALTER və quota initializer; state insert və alarm. Constructor/schema yazıları yalnız etibarlı enabled policy ilə mümkündür.
- **MATCHES mutation:** state, idempotency requests/quota, events/prune və finalization; transaction daxilində authorization/expiry/session fence qalır. Ticket issuance/consumption, session insert, WebSocket accept/serialized attachment yazıları ayrıca yoxlanıb; async hash/admission-dan sonra policy yenidən yoxlanır.
- **MATCHES background:** WebSocket message counters/attachment, close/error lease release, timeout/event/finalization, retention deleteAll və alarm scheduling. Deaktiv vəziyyətdə gameplay/SQL/attachment/Guard release yazıları bloklanır; yalnız alarm timestamp-i park edilə bilər.
- **PILOT_GUARD:** constructor DDL, `clean()`, budget upsert, reserve/cancel/finish, connect/disconnect, alarm və enabled resume retention update. Policy həm entry-də, həm JSON/alarm await-dən sonra, həm synchronous mutation transaction-ında yoxlanır. `clean()` və `budgets()` özləri də policy ilə qorunur.

Wrangler-in hər iki binding-i eyni script-in sinfinə bağlıdır; ayrıca `script_name`, ikinci enable flag-i və ya bypass yoxdur. Worker/MATCHES/PILOT_GUARD eyni versiyanın `env.PILOT_ENABLED` policy-sindən istifadə edir. Bu, rollout boyunca artıq başlamış köhnə versiya işinin atomik, retroaktiv ləğvi demək deyil. Yeni cloud versiyası və disabled-response yoxlaması ayrıca tələb olunur.

## Əvvəl və sonra

Əvvəl false rejimində alarm növbəni/statusu/version-u dəyişə, expired abandoned/completed state-i və Guard qeydlərini silə bilirdi. İndi false/missing/yanlış enable və ya invalid policy zamanı həmin qeydlər və serialized attachment dəyişmir. Disabled HTTP/WebSocket admission cavabları qorunur; transport close data silinməsi deyil. Yeni authentication bypass və public debug/resume endpoint-i yoxdur.

Yalnız alarm metadata-sı `PAUSED_ALARM = 2100-01-01T00:00:00.000Z` ilə park edilir. Bu rezerv gələcək timestamp pause marker-i kimi eviction/restart-dan keçir; SQL/KV pause qeydi və polling yoxdur. Təkrar deaktiv alarm eyni marker-i saxlayır. Constructor onu handler başlamazdan əvvəl oxuyur, çünki işləyən alarm daxilində `getAlarm()` null ola bilər. Yerli workerd-də həqiqi scheduled alarm və consumed-alarm/retry modeli sınaqdan keçib. Platform davranışı: [Cloudflare Alarms API](https://developers.cloudflare.com/durable-objects/api/alarms/).

Yalnız gələcək ayrıca icazəli enable-dan sonra mövcud üzvün etibarlı HTTP sorğusu park edilmiş matçı bir dəfə resume edir. Timer-lər qalan saniyəni deyil, tam yeni intervalı alır: playing üçün legal move/əl sayına görə **5/15/30s**, review **30s**, vote **15s**. `stateVersion` +1 və bir timer event-i yazılır; board, əl, növbə, hesab və finalization eyni qalır. State/event/alarm bir Match storage transaction-ındadır. Keçmiş müddət üçün action/PASS/auto-move backfill-i yoxdur; təkrar erkən alarm timeout fırtınası yaratmır.

Match retention ən azı resume-dan 2 saat olur; daha uzun mövcud retention qısalmır. Enabled private Guard `resume` əməliyyatı əvvəl mövcud active reservation-ın retention-ını uzadır, active cap-i boşaltmır və yeni reservation yaratmır. Guard özü də park edilibsə ilk enabled control sorğusu mövcud reservation-ları qoruyur. Guard uğurlu olub sonrakı Match transaction-ı alınmasa reservation daha uzun qala bilər; bu, cap baxımından konservativ davranışdır, iki DO arasında distributed transaction iddiası yoxdur.

JWT/ticket/session/connection auth expiry uzadılmır. Expired lease və köhnə rate windows yalnız enabled rejimdə adi wall-clock qaydası ilə təmizlənir. Resume üçün əvvəl snapshot, sonra fresh ticket alınmalıdır; köhnə expectedVersion 409 ala bilər. HTTP resume-dan əvvəl park edilmiş socket `resume_required` ilə bağlanır. Expected auth/membership xətaları concurrency callback-i normal bitirdikdən sonra HTTP handler-ə ötürülür; 403/401 DO reset-i yaratmır.

## Dəyişdirilmiş və əlavə edilmiş fayllar

Backend qovluğuna nisbətən:

1. `src/pilot/policy.ts` — shared fail-closed background policy, alarm park helper və outgoing Guard policy gate.
2. `src/pilot/PilotGuard.ts` — constructor/alarm/cleanup/budget guard-ları, parked lifecycle və conservative private reservation resume.
3. `src/match/MatchDurableObject.ts` — constructor, HTTP async admission, WS/background guard-ları, alarm park və authenticated one-time resume.
4. `src/match/MatchEngine.ts` — yalnız timer-ləri yenidən quran deterministic `resumeTimers()`.
5. `test/disabled-state-worker.ts` — yeni, yalnız lokal fixture; SQL snapshot, alarm/socket/lifecycle sınaqları.
6. `test/disabled-state.test.ts` — yeni 21 regression testi.
7. `PHASE5_READINESS.md` — tarixi FAIL/cloud vəziyyətini saxlayan Phase 5.1 keçidi.
8. `PHASE5_OPERATOR_RUNBOOK.md` — precise pause/resume və təhlükəsiz yeni rollback hədəfi qaydası.
9. `MANUAL_PILOT_DEPLOYMENT.md` — köhnə qüsurlu versiyaya rollback əvəzinə Phase 5.1 düzəlişini saxlayan yeni yoxlanmış versiya tələbi.
10. `PHASE51_ROLLBACK_FIX.md` — bu hesabat.

Ignored `.verification/` daxilində integrity baseline, lokal SQLite test state-ləri/native test çıxışları və sanitized Wrangler log-u; `.pilot-dist/` daxilində yalnız dry-run bundle var. Bunlar production-a göndərilməyib. Mövcud investigation fixture-ləri silinməyib/overwrite edilməyib.

## Yekun yoxlamalar

- **PASS — `npm.cmd test`: 81/81**, 0 failed/skipped. Mövcud 60 test + yeni 21 test. Native differential pretest yalnız lokal test harness-i kompilyasiya etdi; Unreal oyun build-i və Android packaging aparılmadı.
- **PASS — yeni regression əhatəsi:** disabled Match/Guard alarm, expired abandoned/completed və aktiv matç, turn/review/vote deadline, təkrar alarm, close/error/message attachment qorunması, fresh disabled/invalid-policy constructor, eviction/restart, həqiqi alarm wake-up, disable → overdue wait model → enable, consumed alarm/retry, storm olmaması, resume auth/membership, Guard retention uyğunluğu və missing reservation-da fail-closed qorunma.
- **PASS — mövcud təhlükəsizlik testləri:** JWT issuer/audience/role/expiry/kid/signature/JWKS, HS256 Auth-only legacy, allowlist, rate limit, ticket replay, private hand və session fencing.
- **PASS — `npm.cmd run check`: `tsc --noEmit`.**
- **PASS — production build guard:** `src/worker.ts`, `testImports=0`, esbuild bundle **99,272 byte**. Test fixture/bypass production graph-a daxil deyil.
- **PASS — Wrangler 4.151.0 `deploy --dry-run --config wrangler.pilot.local.jsonc --outdir .pilot-dist`: exit 0**, bundle **101.88 KiB / gzip 24.12 KiB**, `--dry-run: exiting now`. Bu upload/deployment deyil.
- **PASS — konfiqurasiya qorunması:** lokal secret source-da literal false; production vars-da enable yoxdur və absent default fail-closed-dur. Wrangler/public Supabase/secret-allowlist fayllarının baseline hash-ləri dəyişməyib; migrations `v1`/`v2-pilot-guard` və SQLite sinifləri eynidir. Yeni migration yoxdur.
- **PASS — scope:** 926 fayllıq baseline müqayisəsində mövcud source/test/config fayllarından yalnız yuxarıdakı dörd backend source dəyişib. Unreal `Source/Config/Content` və Supabase fayllarında hash dəyişikliyi yoxdur. Mövcud dirty/untracked məzmun silinməyib; stage/commit edilməyib.

İntermediate qaçışlarda Windows Miniflare transport `ECONNRESET` və resume callback-dən atılan expected `not_member` xətası aşkarlandı. Harness direct local Worker routing, tam response drain və `Connection: close` ilə düzəldildi; production-da expected resume xətası düzgün 401/403 cavabına çevrildi. Son ayrıca 21/21 və tam 81/81 qaçış uğurludur; assertion retry/skip əlavə edilməyib.

## Qalan məhdudiyyətlər və qərar

1. **Cloud-da düzəliş yoxdur.** Cari Phase 4 versiyasına data-preservation zəmanəti verilmir. Ayrı açıq icazə ilə yeni **deaktiv** deploy, yeni versiya ID-sinin qeydi və actual endpoint-də disabled yoxlamaları tövsiyə edilir. Köhnə qüsurlu versiyaya rollback etməyin.
2. Pause yalnız ilk disabled alarm/WS callback-ində müşahidə olunur. Heç bir DO hadisəsi false-u görmədən qısa disable → enable olarsa köhnə wall-clock timer qalır. Dəqiq pause duration/qalan saniyə bərpası iddia edilmir. Rezerv 2100 timestamp-i əməliyyat deadline-ı kimi istifadə edilməməlidir.
3. Guard pause-u müşahidə etmədən reservation artıq bitib/silinibsə active match resume 404 ilə dayanır; matç SQL qeydləri və park marker-i saxlanır. Avtomatik reservation recreation/cap bypass yoxdur. Belə bərpa ayrıca operator qərarı tələb edir.
4. Canlı rollout, real JWT uçdan uca testi, dörd istifadəçi real şəbəkə testi və Phase 5-in digər ingress/monitoring/quota bloklayıcıları bu lokal düzəlişlə həll olunmuş sayılmır. Flag açılmayıb, real token istifadə edilməyib.

**Nəticə:** rollback data-preservation qüsuru lokal kodda və regression əhatəsində həll olunub. Növbəti addım üçün **yeni deaktiv deployment tövsiyə edilir; bu tapşırıqda deploy edilməyib. Canlı pilot NO-GO qalır.**
