# Phase 5.3 — autentifikasiya və əməliyyat hazırlığı

15 oktyabr 2026. **Qərar: NO-GO.** Deployed Worker dəyişdirilməyib, `PILOT_ENABLED=false` saxlanılıb. Real Android JWT-sinə icazəli çıxış olmadığı üçün real sessiya yoxlaması **BLOCKED**-dir; sintetik testlər real sessiya sübutu sayılmır.

## PASS / FAIL / BLOCKED

- **PASS — baseline:** `dominonline-secure-pilot`, hesab `2626ba6ac36db4e82f6338fb8b4b56d3`, aktiv versiya **`0b9b7a8f-fbf2-4061-b519-78efcf782d36`**, trafik 100%. Son GET yoxlaması **15:46:33 UTC / 19:46:33 Bakı**. Hər iki mövcud SQLite namespace-ində 0 obyekt; migration tag `v2-pilot-guard`. Yeni versiya/resurs/secret yaradılmayıb.
- **PASS — JWT kodu və public konfiqurasiya:** rəsmi discovery issuer/JWKS uyğunluğu, ES256/P-256 açar import-u və əvvəl qeydə alınmış kid təsdiqləndi. Signature, issuer, audience, role, expiry/nbf və kid mənfi testləri keçir.
- **BLOCKED — real JWT və hesab sahibliyi:** istifadəçi uğurlu girişi **Android cihazında** etdiyini bildirdi. Mövcud tətbiqdə access token üçün icazəli export/pipe yoxdur. Heç bir real token oxunmadı, göstərilmədi və saxlanmadı. Dörd hesabın real sessiyası və allowlist xaricində real signed hesab sınağı hələ yoxdur.
- **PASS — allowlist dizaynı / BLOCKED — real dörd istifadəçi:** ilkin approved faylın hash-i eynidir; yalnız 4 unikal UUID. Hər HTTP/upgrade öz JWT `sub`-u ilə autentifikasiya olunur, xarici `x-user` identity kimi etibar edilmir. Deaktiv rejimdə heç bir istifadəçi gameplay-ə daxil ola bilmir. Gələcək aktiv rejimin real beşinci hesabla mənfi sınağı tamamlanmayıb.
- **PASS — disabled ingress/bypass:** 26 HTTP + 3 real WSS yoxlaması keçdi; health 200, protected yollar 503 `pilot_disabled`, internal/test/config yolları 404. Açılan socket, private məlumat və gözlənilməz server error yoxdur.
- **FAIL — gələcək pilot üçün private ingress:** production `workers.dev` URL-i anonim sorğunu Worker-ə çatdırır; test edilən yollar üçün Access/private admission məcburiyyəti müşahidə edilmədi. JWT/allowlist gameplay-i qoruyur, public request/quota xərclərini bağlamır. Heç bir Access/WAF ayarı dəyişdirilmədi.
- **PASS — məlum alternate URL inventarı:** 3 versiyanın hamısında `has_preview=false`; hər version URL-də `/health` 404. Ayrı modern Previews siyahısı boşdur, custom domain yoxdur, hesabda 0 zone və 0 zone Worker route görünür. `previews_enabled=true` metadata-sı ayrıca qalır; gələcək versiya/preview avtomatik təhlükəsiz sayılmamalıdır.
- **PASS — aggregate metrics yolu / BLOCKED — əməliyyat sahibi və faktiki quota:** Worker/DO/SQLite read-only query-ləri işləyir; real plan/remaining billing quota oxunmadı, operatorun monitorinq ekranı və stop məsuliyyəti təsdiqlənməyib.
- **PASS — rollback baseline/prosedur / BLOCKED — canlı rehearsal:** yeni təhlükəsiz baseline saxlanılır; 21 lokal preserve/timeout/alarm regression-u keçir. Bu mərhələdə secret update, code rollback və production alarm trigger edilməyib.
- **BLOCKED — tam dörd oyunçulu real-network harness:** mövcud probe ölçmə/setup vasitəsidir, tam manual gameplay/negative-move/reconnect validator-u deyil.
- **PASS — lokal paket:** 81/81 mövcud test, TypeScript və production build guard; əlavə stdin verifier-in 8/8 sintetik case-i və PowerShell invalid-input sızma yoxlaması keçdi.

## JWT yoxlamasının dəqiq sərhədi

`src/auth/SupabaseTokenVerifier.ts` üçün real public ünvanlar:

- Issuer: `https://cgrwidizrbruqaturueb.supabase.co/auth/v1`
- Audience və role: `authenticated`
- JWKS: `https://cgrwidizrbruqaturueb.supabase.co/auth/v1/.well-known/jwks.json`
- Public JWKS-də ES256 kid: `34eef361-356e-42a0-b73a-25bfa956bce0`; EC/P-256 import PASS.

Public JWKS açarın Current/Previous statusunu vermir. Current ES256 / Previous HS256 məlumatı istifadəçinin əvvəlki Dashboard təsdiqidir; bu mərhələdə yeni private Dashboard sessiyası oxunmadı. [Supabase JWT](https://supabase.com/docs/guides/auth/jwts).

Asymmetric yol yalnız layihənin rəsmi JWKS-i, ES256/RS256 və qeyri-boş uyğun kid qəbul edir; token-in `jku`/`x5u` ünvanına etibar etmir. İmza, dəqiq issuer/audience/role, UUID subject, expiry və nbf yoxlanır. JWKS xətası legacy fallback açmır. Əvvəlki HS256 yalnız Supabase Auth `/user` qəbul etdikdə keçə bilər. Real HS256/ES256 sessiyası bu mərhələdə sınaqdan keçirilməyib.

ES256 yolu offline signature/claim yoxlamasıdır; hər sorğuda `auth.sessions` revocation read-i etmir. Buna görə logout-dan dərhal sonra tokenin bütün istifadəsinin dayandığı zəmanəti verilmir; expiry və emergency flag əsas sərhədlərdir. Sessiya revocation tələbi ayrıca qərarlaşdırılmalıdır. [Supabase sessions](https://supabase.com/docs/guides/auth/sessions).

## Android sessiyası: harada saxlanır və niyə real test bloklanır

Mənbə yoxlaması, **Unreal fayllarına dəyişiklik etmədən**:

1. `../../Source/Dominonline/DominonlineAccountTypes.h:45` — `FDominonlineSession.AccessToken` və `RefreshToken` private runtime session məlumatıdır; Blueprint/UI/reflection üçün açılmayıb.
2. `../../Source/Dominonline/DominonlineAccountTypes.cpp:113` — Auth cavabından `access_token`/`refresh_token` RAM-a parse edilir. `DominonlineAccountSubsystem.h:75` həmin Session-u private saxlayır.
3. `../../Source/Dominonline/DominonlineAccountSubsystem.cpp:328` — `AcceptSession()` yalnız **refresh tokeni** `Store->Save()`-ə ötürür. Access token ayrıca fayla persist edilmir. Restore normal refresh axını ilə yeni token alır; diskdəki subject/access tokenə etibar etmir.
4. `../../Source/Dominonline/DominonlineAccountServices.cpp:152` — Windows-da refresh token `Saved/Accounts/Session.dpapi` ilə current-user DPAPI altında qorunur. Bu Windows slotu istifadəçinin Android sessiyası deyil və oxunmadı.
5. `../../Source/Dominonline/DominonlineAccount_Android.xml:6` — Android-də refresh token `DominonlineAccount` private SharedPreferences `data`/`iv` sahələrində AES-GCM şifrələnir; açar `AndroidKeyStore`-dakı `DominonlineAccountSessionV1` alias-ıdır. Plaintext access token yenə tətbiq prosesinin RAM-ındadır. Faktiki telefon preferences/Keystore/RAM/clipboard/logcat oxunmadı.

Beləliklə, Windows PowerShell-in hazırkı Android access tokenini sadəcə session faylından oxuması üçün yol yoxdur. Mövcud source tokeni xaricə ötürən developer bridge təqdim etmir. Root/debugger injection, RAM dump, TLS interception, logcat token axtarışı və auth bypass tətbiq edilmədi.

Refresh tokeni access token kimi yoxlamaq olmaz. `/auth/v1/token?grant_type=refresh_token` sessiyanı rotate edə bilər; bu read-only yoxlama deyil. İstifadəçinin Supabase production dəyişməmə və sessiyanı qoruma məhdudiyyətinə görə çağırılmadı. [Rəsmi refresh davranışı](https://supabase.com/docs/guides/auth/sessions).

### Hazırlanmış təhlükəsiz lokal receiver

Backend daxilində:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .verification/phase53-2026-10-15T15-19-21-168Z/verify-session.ps1
```

Bu yalnız **artıq legitim şəkildə əldə edilmiş** tokeni lokal maskalı prompt-dan qəbul edir. Android-dən token çıxarmır. Gələcək ayrıca icazəli proses/USB sender üçün `-TokenFromStdin` rejimi də hazırdır; receiver-i təkbaşına işə salmaq Android sessiyasını əldə etmir.

Receiver tokeni child Node prosesinin stdin-inə RAM-da ötürür; token command argument, environment, clipboard, terminal echo və fayla yazılmır. Child stdout yalnız whitelist edilmiş boolean/ordinal JSON sahələri ilə yenidən qurulur; stderr göstərilmir. Child `NODE_OPTIONS` preload-u təmizlənir. Node helper production `verifyToken()`-dan istifadə edir və yalnız official JWKS GET edir; login/refresh/Worker çağırışı yoxdur. Managed RAM sətirlərinin fiziki sıfırlanmasına zəmanət iddia edilmir.

Uğurlu real yoxlamanın təhlükəsiz nəticəsi yalnız approvedSlot 1–4, ES256/kid uyğunluğu və claim/signature booleans olmalıdır. Əlavə tampered/malformed yoxlaması və eyni signed token üçün expiry-clock modeli var; sonuncu real expired production token sınağı kimi təqdim edilməməlidir. Allowlist xaricində valid subject `allowlisted=false`, slot 0 və exit 2 verir.

**Ayrıca təsdiq tələb edən növbəti seçimlər:**

- Mövcud Android access tokenini RAM-dan yalnız lokal USB/stdin körpüsünə verən müvəqqəti, public endpoint yaratmayan developer diagnostic hazırlamaq və həmin build-i cihazda işlətmək. Bu tətbiq dəyişikliyi/Android build tələb etdiyindən **hazırkı qadağa altında icra edilə bilməz**.
- Alternativ ayrıca normal login/refresh sessiyası yaratmaq barədə dar Supabase Auth icazəsi. Bu mövcud Android sessiyasını passiv oxumaq deyil, Auth session vəziyyətini dəyişə bilər. Hazırkı tapşırıq bunu icazələndirmir; heç bir credential soruşulmadı və belə əməliyyat hazırlanıb avtomatik icra edilmədi.

Hazırda **real JWT test statusu: BLOCKED**, real token sayı 0. Tokeni chat-a, log-a, screenshot-a, fayla və ya shell literalına göndərmək tələb olunmur.

## Ingress və preview nəticələri

Production URL: `https://dominonline-secure-pilot.poslandika.workers.dev`. Public API `/health`, `/matches`, `/matches/:id/{action,ticket,snapshot,ws}` yollarıdır. Policy auth/RPC-dən əvvəl gəlir; WS ayrıca bearer, membership, qısaömürlü birdəfəlik header ticket, session/lease və expiry tələb edir. Query credentials rədd edilir. Private Guard/Match control yollarına public dispatch yoxdur; dev/test fixture import-u production build-də rədd edilir.

Üç version URL yoxlandı:

- `0b9b7a8f-dominonline-secure-pilot.poslandika.workers.dev`
- `1e7f01bf-dominonline-secure-pilot.poslandika.workers.dev`
- `2f3cf4ee-dominonline-secure-pilot.poslandika.workers.dev`

Hamısında `has_preview=false`, `/health` 404; alias annotation yoxdur. Ayrı modern Previews API boşdur. Hazırkı Worker DO sinfi implement etdiyi üçün bu nəticə rəsmi Version URL məhdudiyyəti ilə uyğundur. `previews_enabled=true` təkbaşına işlək URL sübutu deyil. Gələcək yeni preview-lər üçün yenidən metadata/anonymous probe/ingress review lazımdır. [Version URLs](https://developers.cloudflare.com/workers/versions-and-deployments/version-urls/).

Custom Domains API boşdur; hesabın zone siyahısı da 0-dır, buna görə hazırda zone Worker route-u yoxdur. Bu nəticə gələcək başqa hesab/domain/proxy üçün zəmanət deyil. Anonim production sorğularının Worker-ə çatması public quota/cost exposure yaradır; private ingress barədə operator qərarı və ayrıca dəyişiklik icazəsi qalır.

## Quota, monitorinq və 15 dəqiqəlik istifadə

Read-only GraphQL schema ilə dəqiq sahələr təsdiqləndi və işlək sorğu `.verification/phase53-2026-10-15T15-19-21-168Z/metrics-query.cjs`-də saxlanıldı:

- Worker: `workersInvocationsAdaptive`, `sum.requests/errors/subrequests`, `dimensions.scriptVersion/status`, CPU quantiles **mikrosaniyə**.
- DO request/status: `durableObjectsInvocationsAdaptiveGroups`.
- DO duration və SQLite rows: `durableObjectsPeriodicGroups.sum.duration` **GB-s**, `activeTime/cpuTime` mikrosaniyə, `rowsRead/rowsWritten` və CPU/memory/internal error sayğacları.
- SQLite storage: `durableObjectsSqlStorageGroups.max.storedBytes`, namespace üzrə.

UTC 00:00–**15:44:56** pəncərəsində yeni baseline üçün dataset **58 request, 0 runtime error, 0 subrequest**, CPU p50 **0.387ms**, p99 **1.465ms** göstərdi. Köhnə versiyalarla birlikdə 167 request/0 error görünür. Bunlar adaptive/gecikən analytics-dir; billing dəftəri və bütün sorğuların trace-i deyil. Deaktiv CPU nəticəsi aktiv ES256+DO yolunun Free CPU limitinə uyğunluğunu sübut etmir. DO/SQLite sorğuları uğurlu, nəticələr boşdur; 0 obyekt snapshot-ı ilə uyğundur, tam account quota qalığının sübutu deyil. [DO metrics](https://developers.cloudflare.com/durable-objects/observability/metrics-and-analytics/).

Subscriptions oxuması mümkün olmadığından faktiki Workers Free/Paid planı və qalan billing quota **BLOCKED** qalır. Yeni scope/login, billing ayarı və raw logging açılmadı. Aralıq OAuth 401-i standart mövcud Wrangler `whoami` sessiya yoxlamasından sonra aradan qalxdı; schema-dan sonra yekun metrics query-ləri keçdi.

İlkin **4 hesab / 1 matç / 15 dəqiqə** üçün planlama fərziyyəsi: hər client 2s application ping, cəmi 6 gameplay message/dəqiqə. `4×15×30 + 15×6 = 1,890` incoming WS message; hər birinə iki Guard çağırışı gəlir.

- Worker: təxminən **80–200 request**.
- DO: ehtiyatla **4,000–6,000 billable request ekvivalenti**. Incoming WS üçün 20:1 güzəşt ayrıca Guard fetch-lərinə tətbiq edilmir; raw metrics billing ilə eyni say deyil.
- SQLite: təxminən **4,500–8,000 row write**, **0.2–0.6 milyon row read**; ölçülmüş yük testi deyil.
- Duration: iki obyekt tam 900s aktiv qalsa `2×900×0.128 ≈ 230.4 GB-s`; **231 GB-s** planlama ehtiyatı, əlavə tail/başqa obyektlər ayrıca. Storage artımı üçün operator hədəfi <10MB-dir.

Free quota daxilində əlavə platform xərci $0 ola bilər; actual plan/remaining quota və public trafik məlum olmadan buna zəmanət yoxdur. Paid planın daxil edilmiş allowance-ları və ödənişi ayrıca yoxlanmalıdır. Public endpoint-ə kənar trafik bu 15 dəqiqəlik modelə daxil deyil, allowlist ümumi billing hard cap deyil. [DO pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/).

İstinad Free hədləri: Worker 100k request/gün və 10ms HTTP CPU; DO 100k request/gün, 13k GB-s/gün; SQLite 5M read/gün, 100k write/gün, 5GB account/1GB object. Bunlar hesabın təsdiqlənmiş planı kimi təqdim edilmir. [Workers limits](https://developers.cloudflare.com/workers/platform/limits/), [DO limits](https://developers.cloudflare.com/durable-objects/platform/limits/).

Təklif olunan **warn / stop** hədləri, avtomatik quraşdırılmayıb: Worker 1k/2k; DO 8k/12k billable-ekvivalent; SQL write 10k/15k, read 0.75M/1M; duration 350/500GB-s; storage artımı 10/25MB; Free HTTP CPU p99 7/9ms. Account-wide gündəlik hər quota üçün 50% warn, 80% stop. Operator 0/5/15-ci dəqiqə və tail snapshot-larını saxlamalıdır. >1% gözlənilməz error (5 dəqiqə, ≥50 sample), istənilən private leak/unauthorized success/state pozulması və CPU-limit error stop tələb edir; məqsədli 503/negative 401/403/429 runtime error deyil.

Alarm davranışı lokal testlə qorunur: false zamanı yalnız park timestamp metadata-sı yazılır, domain state yox. `setAlarm()` bir row write yarada bilər; kiçik metadata yazısını gameplay mutation kimi səhv təsnif etməyin. 0 production obyektində alarm trigger edilmədi; cron siyahısı boşdur. Operator üçün Guard active-match/lease kimi business sayğacları hazır public aggregate export deyil və bu mərhələdə əlavə edilmədi.

## Emergency disable və rollback

**PASS — sənədləşdirilmiş prosedur; canlı rehearsal edilməyib.** Safe baseline **`0b9b7a8f-fbf2-4061-b519-78efcf782d36`** və Phase 5.2 JSON sübutu saxlanılır. Köhnə `1e7f01bf-...` / `2f3cf4ee-...` hədəfləri qadağan edilməlidir. Əvvəlki Phase 5 runbook-un “fix deploy olunmayıb” cümləsi tarixi/stale-dir; cari cloud vəziyyəti üçün Phase 5.2 deployment hesabatı və bu bölmə əsasdır.

Yalnız gələcək ayrıca emergency-change icazəsi ilə, target/account təsdiqindən sonra:

```powershell
'false' | node node_modules/wrangler/bin/wrangler.js secret put PILOT_ENABLED --config wrangler.pilot.local.jsonc
```

Sonra disabled HTTP/WSS yoxlamaları təkrarlanır; `/health` təkbaşına sübut deyil. SQL/namespace/migration/alarm cleanup edilmir. Mövcud socket transport-u bağlana bilər; false kod yolları persistent match/Guard qeydlərini dəyişmir. Pause marker-i müşahidə olunan callback-də yaranır, dəqiq qalan timer saniyələri saxlanmır.

Kod rollback-i ayrıca lazım olarsa və ayrıca icazə verilərsə, yalnız uyğun lifecycle/secret metadata yoxlamasından sonra:

```powershell
node node_modules/wrangler/bin/wrangler.js rollback 0b9b7a8f-fbf2-4061-b519-78efcf782d36 --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot --durable-objects-code-update-mode immediate --message "Restore verified disabled Phase5.1 rollback fix"
```

Bu əmrlər **icra edilməyib**. Argumentless rollback, `--yes`, destructive SQL, migration reversal, namespace silinməsi yoxdur. Secret restore xəbərdarlığında dayanın. Rollback storage snapshot restore deyil. [Cloudflare rollback](https://developers.cloudflare.com/workers/versions-and-deployments/rollbacks/).

## Real-network harness və qalan dəqiq bloklayıcılar

`scripts/pilot-probe.mjs` target HTTPS/explicit `--allow-remote`, redirect refusal, JWT process environment və ticket header istifadə edir; JWT/private hand output etmir. Create/join/seat/ready/start, ping RTT və event-gap ölçür. Mövcud native/engine/gateway testləri scoring/PASS/timeout/private hand/session fencing məntiqini örtür, real şəbəkə icrası deyil.

Probe tam gameplay client-i deyil: əl əsasında qanuni/qanunsuz move seçimi, 101 set acceptance və avtomatik reconnect/backoff matrisi yoxdur. `--samples` maksimum 60 və interval 2s-dir: bir invocation təxminən 2 dəqiqədir, bütöv 15 dəqiqəlik dörd-client run özü hazır deyil. Standart browser WebSocket custom Authorization/ticket header verə bilməz; Node client/uyğun adapter lazımdır. Bu mərhələdə probe real tokenlə/remote gameplay-ə qarşı işlədilmədi.

**GO üçün qalanlar:**

1. Cari qadağaları pozmayan və ayrıca icazələndirilmiş real token ötürmə yolunu seçmək; dörd ayrı hesab üçün official-JWKS/claim və approvedSlot 1–4 nəticələrini əldə etmək. Android bridge/build və ya Auth session dəyişməsi tələb olunarsa yeni dar icazə lazımdır.
2. Deployed auth/ticket/membership və real outside-allowlist/expired/tampered account testləri yalnız gələcək ayrıca pilot icazəsi ilə edilə bilər; disabled flag müvəqqəti açılmayacaq.
3. Production private ingress/Access yolu və Node WSS client-inin həmin girişlə işi qərarlaşdırılmalı, ayrıca icazə ilə hazırlanmalıdır; gələcək preview-lər də əhatə olunmalıdır.
4. Actual plan/remaining quota, operator, monitorinq ekranları, 15 dəqiqəlik pəncərə və warn/stop məsuliyyəti təsdiqlənməlidir. Hazır read-only metrics script-i bu əməliyyat təsdiqinin əvəzi deyil.
5. Tam dörd-client gameplay/negative/reconnect harness-i və real-network qəbul planı seçilməli; iki ISP/iki mobil şəbəkə, privacy, PASS/timeouts, scoring, persistence və fifth-user/session-fence matrisi icra olunmalıdır.

## Sübutlar və dəyişiklik sərhədi

Sübut qovluğu: `.verification/phase53-2026-10-15T15-19-21-168Z/`. Əsas fayllar: `inventory.json`, `previews.json`, `zones-routes.json`, `final-cloud.json`, `supabase-public.json`, `disabled-worker.json`, `usage.json`, `metric-fields.json`, `verifier-fixture-results.json`; təhlükəsiz receiver `verify-session.ps1` / `verify-session.ts`.

Yalnız bu yeni hesabat və lokal ignored yoxlama vasitələri əlavə edildi. Mövcud production source/config, Unreal source/assets, Supabase production, Cloudflare version/settings/secrets/billing və Git stage/commit dəyişdirilmədi. Login/session bypass və private browser/telefon yaddaşı oxuması olmadı; Android APK/AAB/OBB hazırlanmadı. Real token/password/refresh token terminala, fayla və söhbətə çıxarılmadı.

**Yekun: real JWT və əməliyyat bloklayıcıları qalır; NO-GO, `PILOT_ENABLED=false`.**
