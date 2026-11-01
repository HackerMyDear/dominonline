# DOMINONLINE — Phase 3: təhlükəsiz pilot hazırlığı

Tarix: 15 oktyabr 2026. İş mövcud prototip üzərində tamamlandı; backend yenidən yaradılmadı. **Deploy və canlı infrastruktur dəyişiklikləri edilməyib.** Billing, paid resource, Supabase cədvəl/Auth settings, Unreal C++/UI/assets/localization/branding/networking, Android build və Git staging/commit dəyişdirilməyib. Əvvəldən mövcud dirty/untracked fayllar saxlanılıb.

## Başlanğıc vəziyyətinin yoxlanması

`PHASE2_RESULTS.json` və kod oxundu. Hesabatdakı 18 Unreal `.cpp` hash-i cari fayllarla eyni idi. İlkin suite yenidən icra edildi: **35/35 keçdi**. Phase 2-nin 1,586 uyğun rule müqayisəsi və bir gözlənilən timeout fərqi həmin native suite-də saxlanılır. Phase 2 lokal 200-client ölçməsi tarixi evidence-dir; Phase 3 onu internet ölçməsi kimi təqdim etmir və yeni qapalı pilot konfiqurasiyasında 200 account-a giriş vermir.

## Tətbiq edilmiş təhlükəsizlik nəzarətləri

**Server allowlist:** `src/pilot/policy.ts` yalnız explicit UUID JSON array qəbul edir, maksimum dörd unikal lowercase UUID; wildcard və malformed/duplicate list rədd edilir. Allowlist boşdursa bütün istifadəçilər rədd edilir. `PILOT_ENABLED` literal `true` olmadıqda sistem deaktivdir; missing config və placeholder IP key fail-closed işləyir. HTTP create/join/action/ticket/snapshot/upgrade-dən əvvəl verified JWT subject yoxlanır. DO action və WS handler-də allowlist yenidən yoxlanır; yalnız gələn header/body UUID-sinə etibar edilmir.

İstifadəçinin ayrıca icazə verdiyi dörd UUID **`config/pilot-authorized.local.json`**-a yazılıb. Source kodda və production bundle-da sabit deyil; fayl Git ignore olunur. Şablon `config/pilot-authorized.example.json` boş və deaktivdir. Dörd ID-nin config parser və yerli imzalanmış token-lə production gateway admission testləri keçir. Bu token-lər test açarları ilə yaradılıb; hosted Supabase hesablarının həqiqi authentication sübutu deyil.

**JWT:** ES256/RS256 `jose` ilə həmin trusted layihənin public JWKS-i, fixed issuer və `authenticated` audience üzrə yoxlanır; role, UUID subject, numeric safe `exp`, `nbf` və request tamamlananda expiry yoxlanır. HS256 sadəcə decode ilə qəbul edilmir: Supabase `/auth/v1/user` cavabı və subject uyğunluğu tələb edilir. HTTPS config query/hash/credentials qəbul etmir; network/429/5xx 503 olur. Signing/service-role secret yoxdur. Yanaşma cari [Supabase JWT guidance](https://supabase.com/docs/guides/auth/jwts) və [signing keys](https://supabase.com/docs/guides/auth/signing-keys) ilə tutuşdurulub; canlı layihədə signing mode və real token testləri yerinə yetirilməyib.

**Persistent limiter və global cap:** yeni SQLite `PilotGuard` DO `pilot-v1` adlı tək private coordinator-dur. Global match reservation, rate counters və account connection lease-ləri SQL transaction-da saxlanır. Restart, Worker isolate dəyişməsi və disconnect bu budget-i sıfırlamır. Public Worker guard control endpoint-i açmır. Match yaratmaqdan əvvəl atomic reservation alınır; unknown match ID Guard tərəfindən rədd olunur və yeni Match DO yaratmır. Transport failure-dən sonra ambiguous reservation TTL-yə qədər konservativ saxlanır.

### Dəqiq limitlər

Bunlar serverdə fixed time windows-dur; rolling window deyil. Sərhəddə iki qonşu window-un burst-u mümkündür. Limit rəddi 429; gateway `Retry-After` verir. WS rate limit 4008 ilə bağlanır.

- Match creation: account-a **2/10 dəqiqə**, **6/gün**; bütün pilot üzrə **12/gün**. Active cap-a görə rədd edilmiş creation cəhdi də budget-i sərf edir.
- Join cəhdləri: account-a **6/dəqiqə**, **12/10 dəqiqə**; wrong version/unknown match cəhdi də sayılır.
- Authentication-dən əvvəl: secret HMAC ilə IP 64 fixed bucket-dən birinə çevrilir; raw IP saxlanmır. **120 request/dəqiqə/bucket**, **600/dəqiqə/global**. Yeni attacker IP hər dəfə yeni SQL row yaratmır.
- Authentication failure: **10/dəqiqə/bucket**, **40/dəqiqə/global**; dolduqda preauth bloklanır. Shared NAT/bucket collisions və global failure cap legitimate istifadəçiləri müvəqqəti bloklaya bilər.
- Authorized HTTP: account-a **60/dəqiqə**. Ticket issuance: **6/dəqiqə**, **30/saat**. Ticket yalnız bir outstanding/user/match və 60 saniyəlikdir.
- WebSocket upgrade cəhdləri: account-a **6/dəqiqə**, **20/saat**, invalid ticket də sayılır. DO connection reservation-da da həmin hədlər var. Yeni reconnect əvvəlki counters-i silmir.
- Gameplay/application WS message və HTTP action: account-a **8/saniyə**, **120/dəqiqə**. `get_snapshot` və `ping` də sayılır. Hibernation auto-pong yolu limitsiz bypass kimi qalmır; handler `ping/pong` işləyir.
- Match players maksimum **4**; production allowlist özü də maksimum dörd hesabdır.
- Default active pilot match maksimum **1**, parser yalnız 1 və 2-ni qəbul edir; istifadəçi dörd-player pilot konfiqurasiyasında 1 saxlanılıb.
- Account-a bütün pilot matçları üzrə **1 active authenticated connection lease**. Başqa matça parallel connection rədd olunur. Eyni matçda fresh JWT+ticket köhnə lease/session-u əvəz edib köhnə socket-i bağlayır. Upgrade axını Match DO concurrency gate ilə serialize edilir; köhnə close callback yeni lease-i silə bilmir.
- Message **4,096 UTF-8 byte**. Binary message rədd edilir. Receipt ceiling **4,096/match**, event retention təxminən **256**. Receipt sayğacı ayrıca quota row ilə eyni transaction-da yenilənir; hər əməl üçün bütün request history-ni COUNT etməkdən yaranan read amplification aradan qaldırılıb. Duplicate receipt cap dolduqda da öz əvvəlki ack-ini ala bilir.
- Waiting/playing match yaradıldıqdan **2 saat** sonra abandoned; abandoned **1 saat** sonra silinir; completed **7 gün** saxlanır. Terminal state active reservation-ı azad edir; match ID/creator budget-i hesab dəyişməklə reset edilmir. Guard stale records-i request və coarse alarm ilə təmizləyir. Socket expiry JWT/ticket-auth/match expiry minimumudur və alarm schedule-a daxil edilir.

**Session race və private məlumat:** expiry və SQL session fence mutasiya transaction-ında, global lease WS message-dən əvvəl yoxlanır. Same-match replacement-dən sonra köhnə connection snapshot/action ala bilməz. Yeni əl hər recipient-ə yalnız private snapshot-da gedir; public event-də digər əllər, account IDs və JWT claims yoxdur. One-use ticket yalnız verified account-a aiddir. WSS credentials URL-də deyil: **Authorization + X-WebSocket-Ticket header** tələb olunur; query credentials rədd edilir.

Production tətbiqində raw diagnostic logging çıxarıldı; config `observability.enabled=false` saxlayır. App JWT, ticket, header, private hand və exception object-i loglamır. Platform/operator sonradan raw tail/request logging açsa risk yenidən yaranar; bunu tətbiq kodu tam idarə edə bilmir. Ticket response və öz hand snapshot-u authenticated sahibinə intentional verilən private məlumatdır, ictimai sızma deyil.

**Test bypass sərhədi:** production yalnız `src/worker.ts`-dir; `AUTH_BYPASS`, `x-test-user`, `LOCAL_DIAGNOSTICS` giriş vermir. `pilot:check` config/bundle graph test import-larını və bypass marker-lərini rədd edir. Adi `wrangler.test.jsonc` build/deploy bloklanır; local wrapper yalnız loopback `dev --local` açır. Test fault/clock/inspect endpoint-ləri in-process test entrypoint-lərindədir, production bundle-da yoxdur. Admin-in bilərəkdən guard/config/source dəyişməsini bu nəzarət dayandıra bilməz; normal konfiqurasiya səhvləri üçün qoruma əlavə olunub.

## Faktiki yoxlama nəticələri

**Yekun: 57 test, 57 pass, 0 fail, 0 skipped.** Əvvəlki 35 regression group saxlanılıb; Phase 3-də 22 əlavə group var. TypeScript `npm run check`, native C++ domain build və `npm run pilot:check` keçir. Production bundle-a test import sayı **0**. Machine-readable nəticə və source preservation hash-ləri `PHASE3_RESULTS.json`-dadır.

Yeni testlər authorized config UUID-ləri, empty/wildcard/malformed config, disabled pilot, valid signed unauthorized account-un bütün endpoint-lərdə rəddi, atomic match cap, unknown ID guard, create/join/Auth/HTTP/ticket/upgrade/reconnect/gameplay limits və saat/dəqiqə sərhədlərini yoxlayır. Rate/lease tarixçəsi tam local runtime restart-dan sonra qalır. SQL rollback quota/state/receipt/event/alarm uyğunluğunu saxlayır. Receipt ceiling və abandoned cleanup yoxlanır.

**Controlled local integration:** həqiqi production gateway + actual Match DO + SQLite Guard ilə dörd yerli ES256 identity join/seat/ready/start edir, 28 unikal daş dörd private əl kimi paylanır, məcburi açılış WS üzərindən tətbiq edilir və dörd public event gəlir. Reconnect, old lease fence və parallel ticket replay yoxlanır; bir ticket üzrə yalnız bir 101 qəbul edilir. Müxtəlif account snapshot-ları və event-ləri JWT/private claim/IP key/other-hand sızması üçün assertion-lardan keçir.

Lokal network probe ayrıca HTTP/WS loopback üzərində işlədildi; output JWT/claim/ticket saxlamadı. Probe real internetdə işlədilməyib. Köhnə TCP socket lokal testdə CLOSING qala bilər; test active server sockets/lease fence və köhnə snapshot rəddini yoxlayır, sonra lokal client transport-u bağlayır. Fiziki remote handshake/drain müddəti barədə iddia yoxdur.

Bir aralıq tam icrada expired bulk SQLite cleanup-u test HTTP idarəetmə cavabı gözləyərkən `ECONNRESET` ilə kəsildi; ayrıca təkrar sınaq keçdi. Harness yalnız bu konkret reset-i qəbul edir və sonra state=null, tables=0 olduğunu ayrıca tələb edir. Digər xətalar və silinməmiş state testdən keçmir. Bu test-control müşahidəsi remote Cloudflare cleanup/eviction davranışını təsdiqləmir.

Miniflare 4.20260730.0/workerd July runtime istifadə edilir; Cloudflare live runtime, hibernation/billed duration, real JWT, Azerbaijan WAN və Android app suspension testləri aparılmayıb. Phase 2 200-client rəqəmi yenidən live test adı ilə istifadə edilmir. Pure-engine 50-state test suite-də hələ var; bu 200 yeni production account/WS pilot testi deyil.

Paket auditində əvvəlcə **3 high development dependency warning** vardı: pinned Miniflare-in `undici`/`sharp` dependency-ləri. Targeted overrides `undici 7.29.1`, `sharp 0.35.5` ilə yeniləndi; Miniflare/workerd/Unreal qayda mənbələri saxlanıldı və suite yenidən keçdi. `ws 8.21.0` və patched `undici` standalone probe üçün direct dev dependency-dir. **`npm audit` və `npm audit --omit=dev`: 0 known vulnerabilities.** Bu platform/Node runtime və naməlum CVE-lər üçün tam security audit zəmanəti deyil.

## Tie-carry bug-u və qaydaların qorunması

`FDominoAutoMoveRules::Execute` board-legal variant seçir; `ADominoGameMode::ResolveMoveTimeout` yalnız sonra `FDominoImmediateLockRules::Evaluate` ilə həmin variantı rədd edə bilir. `HandleTurnTimeout` həmin uğursuzluqdan sonra alternativ seçmir. Mövcud deterministic fixture bunun timeout-da növbəni dayandıra bildiyini təsdiqləyir.

Cloudflare `onDeadline` carry gate-dən keçən variantlardan seçmə davranışını saxlayır. `src/match/MatchEngine.ts` və `DominoRules.ts` Phase 3-də dəyişməyib; başlanğıc hash-ləri ilə eynidir. **Unreal düzəlişi edilməyib.** Ayrı təsdiqdən sonra Unreal helper-in seçim siyahısı carry gate-dən əvvəl süzülməli, məcburi opening/auto-PASS/normal turn və timer rearm regression-ları tam Unreal runtime-da işlədilməlidir. Yeni faza/renderer/connection parity sübutu yoxdur.

## Qalan zəifliklər və maneələr

1. Canlı Supabase signing mode, dörd hesabın legitim JWT-si və real project issuer/key rotation yoxlanmayıb. Config-də public URL/key placeholder-ları manual doğru doldurulmalıdır. Real UUID-lərlə local signed claims testləri real Auth kimi təqdim edilmir.
2. App limiter billing hard cap/DDoS qoruması deyil. Rədd olunan trafik də Worker/Guard request və SQL read yaradır. Fixed IP buckets və global auth failure quota availability-ə qarşı istifadə edilə bilər. Private ingress/edge siyasəti və operator quota müşahidəsi canlı pilotdan əvvəl hazırlanmalıdır.
3. JWT revocation/ban dərhal tətbiq olunmur; asymmetric session expiry-yə qədər etibar edilir. Allowlist/kill-switch secret dəyişikliyi canlı config rollout tələb edir. Existing idle sockets-in bütün edge-lərdə dərhal bağlandığı sübut edilməyib; tester client-ləri dayandırın və fresh requests-də rəddi yoxlayın.
4. Guard və Match arasında iki ayrı DO transaction-ı atomik deyil. Reservation/lease yaradılıb sonrakı addımın crash etməsi slot-u TTL-yə qədər saxlayır; cap aşılmasından üstün konservativ availability itkisi seçilib. Terminal state commit-dən sonra Guard update failure active slot-u TTL-yə qədər saxlaya bilər. Remote crash/recovery drill yoxdur.
5. Same-match replacement-də authenticated lease bir olsa da TCP closing transport müvəqqəti qala bilər. Real radio/NAT switch, close handshake və hibernation resume testləri tələb olunur.
6. SQL finalization outbox production Supabase-ə çatdırılmır. Exactly-once reward/statistics yoxdur; yeddi günlük cleanup çatdırılmamış outbox-u da silə bilər. Pilot real rewards/stats yazmamalıdır.
7. Guard singleton deliberate small-pilot bottleneck-dir; load/duration və üçüncü tərəf account workloads canlı ölçülməyib. Free CPU/request/rows quota-sı pilot account-da təsdiqlənməlidir. 200-client lokal Phase 2 nəticəsi bu əlavə Guard ilə sustained kapasitet sübutu deyil.
8. Standalone probe renderer/game client deyil. Unreal adapteri və gameplay presentation/networking dəyişdirilməyib. Browser client üçün header məhdudiyyəti var; fərqli browser transport bu tapşırıqda qurulmayıb.

## Cloudflare/Supabase hazırlığı, xərc və manual addımlar

Dəqiq Worker bindings, variables, secret setup, deaktiv ilk deploy, aktivləşdirmə, təhlükəsiz version seçimi və rollback: **`MANUAL_PILOT_DEPLOYMENT.md`**. Rəsmi rollback lifecycle məhdudiyyətinə görə əvvəlki Phase 2-yə avtomatik rollback təhlükəsiz deyil; v2 Guard olan deaktiv Phase 3 baseline lazımdır.

Supabase üçün yalnız mövcud layihə public URL/key və legitim test account login-ləri tələb olunur. Yeni cədvəl, SQL RPC, signing setting migration və service-role key bu pilot üçün qurulmur. Signing mode read-only təsdiqlənməli; legacy HS256 varsa `/user` latency/quota ayrıca ölçülməlidir. Setting dəyişikliyi ayrıca təsdiq olmadan edilməməlidir.

Normal dörd-player yük üçün Free daxilində **$0 əlavə xərc ehtimalı**, mövcud Paid planında **$5/month minimum** və adətən daxil olan usage aralığı nəzərdə tutulur. Bu, billing ölçməsi deyil və planın dəyişdirilməsi tövsiyəsi deyil. Guard extra RPC/SQL/alarm yükü, coarse cleanup, WebSocket duration və stop hədləri **`PILOT_MONITORING.md`**-dədir. Azərbaycanda dörd şəbəkə, RTT, reconnect, clock-offset və qəbul meyarları **`REAL_NETWORK_TEST_PLAN.md`**-dədir.

## GO / NO-GO

**Lokal hazırlıq: tamamlandı. Canlı dörd-player pilotu indi açmaq: NO-GO.** Real Auth konfiqurasiyası/token yoxlaması, private ingress/quota monitorinqi, qeyd edilmiş deaktiv rollback version-u və ayrıca açıq deploy/activation icazəsi yoxdur. Bunlar tamamlandıqdan sonra, real mükafat yazmayan, dörd dəvətli account-la məhdud backend pilotu üçün conditional GO verilə bilər. Bu qərar Unreal migration və ya production readiness icazəsi deyil.

Canlı Worker/namespace/secret dəyişiklikləri üçün ayrıca istifadəçi təsdiqi tələb olunur. Bu mərhələdə deploy-dən əvvəl dayanılıb.
