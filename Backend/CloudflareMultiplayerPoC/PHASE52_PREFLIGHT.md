# Phase 5.2 — deaktiv rollback-fix deploy preflight

15 oktyabr 2026. **Preflight: PASS. Upload/deploy: 0.** Yalnız ayrıca açıq təsdiqdən sonra aşağıdakı deaktiv deploy davam edə bilər. Canlı pilot üçün GO verilmir.

## Cari vəziyyət və lokal namizəd

- Worker: `dominonline-secure-pilot`, hesab `2626ba6ac36db4e82f6338fb8b4b56d3` (`poslandika@gmail.com`). Wrangler `whoami` uyğunluğu təsdiqlədi; əlavə login/icazə/billing əməliyyatı aparılmadı.
- URL: https://dominonline-secure-pilot.poslandika.workers.dev
- **Cari cloud versiyası:** `1e7f01bf-4cc5-454e-933b-de405b4f8382`, trafik **100%**. Preflight əvvəlində və sonunda GET API ilə Phase 4-dən dəyişmədiyi təsdiqləndi. Son yoxlama: **2026-10-15 14:26:56 UTC / 18:26:56 Bakı**.
- **Namizəd:** lokal Phase 5.1 düzəlişi. Cloudflare version ID-si **hələ yoxdur** — upload edilmədən yaranmır.
- Dry-run `worker.js` SHA-256: `694ff93359f6ddca3e763d70fd6d71053e072ea58a807829590be98dbe4d7a82` (**104,323 byte**). Source/config/build-input manifest SHA-256: `f231fed5b8863e354e62119b99fcbf1927d58e73af4be7ff0182c62d5df86d6b`.
- Tam lokal fingerprint: `.verification/phase52/candidate.json`. Deploy-dan əvvəl input hash-ləri yenidən müqayisə edilməlidir; mənbə dəyişərsə bu təsdiq başqa candidate-ə aid sayılmır.

## Preflight nəticələri

- **PASS — Phase 5.1 məzmunu:** hesabatda göstərilən 10 fayl mövcuddur; constructor/alarm/cleanup/timeout/WS guard-ları, parked lifecycle və authenticated resume mənbədə təsdiqləndi. Bu mərhələdə production source/config dəyişdirilmədi.
- **PASS — deaktiv flag:** lokal secret source-da literal `false`, production vars-da enable yoxdur; absent enable də fail-closed-dur. Cloud-da üç secret adı mövcuddur. Remote secret dəyərinin API readback-i yoxdur: false təsdiqi Phase 4-dəki tətbiq sübutu + dəyişməyən versiya + faktiki `503 pilot_disabled` nəticələrinə əsaslanır.
- **PASS — dörd hesab:** əvvəl təsdiqlənmiş faylın SHA-256 hash-i ilkin Supabase setup baseline ilə eynidir; 4 unikal UUID, siyahı dəyişməyib. Remote exact value readback iddia edilmir; eyni cloud versiyası Phase 4 secret tətbiqi mənşəyini saxlayır. UUID-lər və açarlar report-a çıxarılmadı.
- **PASS — bindings/migrations:** yalnız `MATCHES → MatchDurableObject`, `PILOT_GUARD → PilotGuard`. Remote migration tag `v2-pilot-guard`; lokal `v1`/`v2-pilot-guard` eynidir. Yeni binding, SQL cədvəli və ya migration əlavə edilməyib. **Tələb olunan yeni migration: yoxdur.** Mövcud namespace-lər saxlanmalıdır.
- **PASS — mövcud DO inventarı:** `799516f1c1d04ef4b27b00e0bba7356e` və `4cb51e1e7da94303bd3df7f79a3a67aa` SQLite namespace-lərinin hər birində **0 obyekt** list edildi; preflight sonunda da eynidir. Bu, snapshot-dır; future deploy-dan dərhal əvvəl təkrar yoxlanmalıdır. Production obyektini oyadan alarm/storage probe aparılmadı.
- **PASS — testlər:** `npm.cmd test`: **81/81**, failed/skipped 0. Native pretest yalnız lokal qayda harness-ini kompilyasiya etdi; Unreal və Android build deyil. JWT, allowlist, ticket replay, rate limits, private hands və session fencing testləri keçdi.
- **PASS — TypeScript:** `npm.cmd run check` / `tsc --noEmit`.
- **PASS — production build:** guard `testImports=0`, esbuild **99,272 byte**. Wrangler final bundle **101.88 KiB**, gzip **24.12 KiB**. Test fixture/bypass production graph-da yoxdur.
- **PASS — dəqiq command dry-run:** aşağıdakı deploy flags-i `--dry-run --outdir .pilot-dist` ilə exit 0 verdi; `--dry-run: exiting now`. Upload olmadı.
- **PASS — deployed disabled smoke:** **26 HTTP + 3 real WSS** yoxlaması. Health 200; create/action/ticket/snapshot/upgrade 503 `pilot_disabled`; test/Guard/config və yeni `__pause` fixture yolları 404. Saxta enable/auth header/query-ləri keçmədi; 101, private payload və gözlənilməz server error olmadı. Real JWT işlədilmədi.

Sübutlar: `.verification/phase52/local-config.json`, `cloud-read.json`, `cloud-final.json`, `disabled-results.json`, `candidate.json`. Cloud idarəetmə API-si yalnız GET ilə çağırıldı; HTTP POST smoke sorğuları deaktiv admission-da rədd edildi, matç yaradılmadı.

## Alarm/resume və mövcud obyekt riskləri

Deaktiv alarm SQL/gameplay/Guard qeydlərindən əvvəl çıxır və yalnız rezerv `2100-01-01` alarm timestamp-ini park edir. Constructor disabled rejimdə schema yazmır; marker-i handler başlamazdan əvvəl oxuyur. Təkrar alarm və eviction/restart lokal testdə yoxlanıb; periodik polling yoxdur. Bu kodda deaktiv state loss üçün konkret blocker aşkar edilmədi.

Gələcək resume qəsdən **tam yeni 5/15/30s turn**, **30s review**, **15s vote** timer-i və bir version/event artımı verir. Qalan saniyələr bərpa edilmir; əl/board/növbə/hesab dəyişmir və backlog auto-move/PASS işlədilmir. Match state/event/alarm transaction-dadır; Guard reservation extension ayrıca RPC-dir və local commit alınmasa cap-i konservativ olaraq daha uzun tuta bilər. JWT/ticket/auth lease uzadılmır. Missing/expired unparked reservation 404 ilə dayanır və park edilmiş match saxlanır. Heç bir callback false-u müşahidə etməyən qısa disable → enable intervalında park marker-i yaranmır.

**Rollout riski:** köhnə DO instance/alarm varsa, yeni kod gələnədək köhnə qüsurlu alarm state-i dəyişə bilər. Wrangler 4.151.0 DO update üçün default `deferred/max_delay=300` istifadə edir; aşağıdakı komanda buna görə açıq `immediate` seçir. Bununla belə qlobal rollout atomik deyil; artıq başlamış köhnə əməliyyat retroaktiv ləğv edilmir. Instance yenilənməsi in-flight request/storage əməliyyatını kəsə, socket-i bağlaya və retry yarada bilər. Storage/migrations rollback və ya silinmə tələb etmir. Hazırkı 0 obyekt snapshot-ı bu riski azaldır; deploy öncəsi obyekt sayı/version drift olarsa **dayanıb yenidən qiymətləndirmək** lazımdır. [Cloudflare code updates](https://developers.cloudflare.com/durable-objects/platform/known-issues/#code-updates), [DO lifecycle](https://developers.cloudflare.com/durable-objects/concepts/durable-object-lifecycle/).

Real Cloudflare alarm execution testi aparılmadı. Lokal real scheduled disabled wake-up PASS-dır; enabled consumed-alarm/retry regression-u fixture modeli ilə yoxlanıb. Pilot açılaraq və ya production alarm trigger edilərək bu sərhəd aşılmayıb.

## Dəqiq gələcək deploy əmri — İCRA EDİLMƏYİB

Yalnız ayrıca açıq təsdiqdən sonra, backend qovluğunda və yuxarıdakı candidate/config hash-ləri dəyişməyibsə:

```powershell
node node_modules/wrangler/bin/wrangler.js deploy --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot --strict --no-autoconfig --durable-objects-code-update-mode immediate --message "Phase 5.1 disabled rollback data preservation"
```

Wrangler lokal pinned **4.151.0**-dır; `npx` ilə yeni versiya yüklənmir. Bu komandada `--var`, `--secrets-file`, secret update və activation yoxdur. Deploy mövcud secret binding-ləri saxlayır (`keepSecrets:true`); `--keep-vars` secret-lər üçün lazım deyil, plain-text/JSON vars üçündür. Public vars lokal hashed konfiqurasiyadan gəlir. [Wrangler deploy](https://developers.cloudflare.com/workers/wrangler/commands/workers/#deploy).

Yeni migration/class/namespace, başqa Worker/route, plan/billing, yeni permission və ya secret overwrite tələb olunarsa avtomatik təsdiq/login etməyin — dayanın. `whoami` geniş default OAuth scope-larının bir qisminin çatmadığı barədə ümumi warning verdi; mövcud məhdud sessiya hesab/Worker metadata oxumasını keçdi və Phase 4 deploy-da işləyib. İcazələr genişləndirilmədi; gələcək upload icazəsi preflight-də cloud yazısı ilə sınaqdan keçirilməyib.

## Qeyri-dağıdıcı rollback strategiyası

**Hazırda köhnə cloud versiyaları arasında bu düzəlişi saxlayan təsdiqlənmiş hədəf yoxdur.** `1e7f01bf-...` və `2f3cf4ee-...` versiyalarına, yaxud arqumentsiz default `wrangler rollback`-ə qayıtmaq disabled mutation qüsurunu bərpa edər. Mövcud SQL/park edilmiş alarm metadata-sı kod rollback-i ilə əvvəlki vəziyyətə qaytarılmır. [Cloudflare rollback məhdudiyyətləri](https://developers.cloudflare.com/workers/versions-and-deployments/rollbacks/).

1. İlk candidate uğursuz olarsa `false` saxlanılsın; namespace/SQL/alarm/migration silinməsin. Köhnə qüsurlu kod əvəzinə ayrıca review edilmiş düzəlişin irəli deploy-u hazırlansın. Bu da ayrıca cloud yazı təsdiqi tələb edir.
2. İlk Phase 5.1 deaktiv deploy bütün post-check-ləri keçəndən sonra onun **real yeni UUID-si** `SAFE_DISABLED_PHASE51_VERSION_ID` kimi qeydə alınsın. Yalnız sonrakı dəyişikliklərdən bu təhlükəsiz hədəfə qayıtmaq olar.
3. Aşağıdakı **şablondur**, UUID hələ təyin edilməyib; yalnız ayrıca rollback icazəsi və uyğun migration/secret metadata təsdiqi ilə istifadə edilə bilər:

```powershell
node node_modules/wrangler/bin/wrangler.js rollback <SAFE_DISABLED_PHASE51_VERSION_ID> --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot --durable-objects-code-update-mode immediate --message "Restore verified disabled Phase5.1 rollback fix"
```

4. `--yes`/force istifadə etməyin. Secret restore/change xəbərdarlığı çıxsa dayanın; bu prosedur secrets/resources dəyişdirmə icazəsi vermir. Namespace ID-ləri, migration tag və SQL data saxlanmalıdır. Billing/Supabase əməliyyatı yoxdur.

## Gələcək post-deployment qəbul yoxlamaları

1. Wrangler-in faktiki yeni version/deployment ID-sini və vaxtını qeyd edin; target Worker/account, trafik 100%, migration `v2-pilot-guard`, eyni iki namespace, üç secret adı və public vars uyğunluğunu yalnız sanitized metadata ilə yoxlayın. Namizəd input hash-ləri uyğun qalmalıdır.
2. `PILOT_ENABLED=false`-ın saxlanmasını lineage/secret metadata və real protected-route `503 pilot_disabled` ilə təsdiqləyin; secret readback iddia etməyin və dəyəri debug endpoint ilə açmayın.
3. Bu preflight-dəki **26 HTTP + 3 WSS** smoke-u yeni versiyadan sonra təkrarlayın: health 200; match/upgrade 503; fixture/internal/config 404; 101, private data və gözlənilməz 500/502 yoxdur. Flag açılmır, real token və live match istifadə edilmir.
4. DO inventarını yenidən yoxlayın; yeni matç/Guard obyekti yaranmamalıdır. Yeni namespace, migrations, quota/billing və raw log/tail açılması olmamalıdır. Ümumi runtime/alarm error sayında gözlənilməz artımı mövcud monitorinqdən izləyin; object yaratmaqla test etməyin.
5. Yalnız bu nəticələrdən sonra yeni UUID təhlükəsiz deaktiv rollback baseline kimi qeyd edilə bilər. DO alarm data-preservation production testi bu smoke-un sübutu deyil; lokal regression və yeni versiyanın mənbə identifikasiyasına əsaslanır.

**Qərar:** göstərilən dəyişməyən candidate üçün yeni deaktiv deploy **texniki cəhətdən hazırdır**; icraya qalan tələb ayrıca açıq istifadəçi təsdiqidir. Bu preflight heç nə upload/deploy etmədi, cloud secrets/resources/billing və Supabase-i dəyişmədi; Unreal/Android/Git stage/commit əməliyyatı yoxdur. Real pilotun Phase 5 auth/ingress/monitoring/quota bloklayıcıları ayrıca qalır.
