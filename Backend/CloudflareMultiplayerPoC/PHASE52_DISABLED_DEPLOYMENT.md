# Phase 5.2 — təsdiqlənmiş rollback düzəlişinin deaktiv deploy-u

15 oktyabr 2026. **Deployment: PASS. `PILOT_ENABLED=false` saxlanılıb.** İstifadəçinin ayrıca açıq icazəsi ilə yalnız mövcud pilot Worker yeniləndi; canlı pilot aktivləşdirilmədi. Bu sənəd əvvəlki preflight-in ardınca faktiki cloud nəticəsini qeyd edir.

## Faktiki deployment və təhlükəsiz baseline

- Worker: `dominonline-secure-pilot`.
- URL: https://dominonline-secure-pilot.poslandika.workers.dev
- Hesab: `poslandika@gmail.com`, `2626ba6ac36db4e82f6338fb8b4b56d3`.
- **Əvvəlki qüsurlu versiya:** `1e7f01bf-4cc5-454e-933b-de405b4f8382`.
- **Yeni yoxlanmış deaktiv versiya / `SAFE_DISABLED_PHASE51_VERSION_ID`: `0b9b7a8f-fbf2-4061-b519-78efcf782d36`.**
- Deployment ID: `0ae66814-716c-4e46-9d39-b94956eb53db`.
- Yeni versiyanın yaradılması: **2026-10-15 15:06:37 UTC / 19:06:37 Bakı**.
- Son GET metadata təsdiqi: **15:08:56 UTC / 19:08:56 Bakı**; trafik **100% yeni versiyaya** yönəlib.
- Təsdiqlənmiş bundle SHA-256: `694ff93359f6ddca3e763d70fd6d71053e072ea58a807829590be98dbe4d7a82`. Təzə dry-run bundle eyni hash-i verdi; bütün source/config/build input-ları preflight manifest-i ilə eynidir.

## Son safety gate və icra edilən komanda

Deploy-dan əvvəl `whoami`, dəqiq köhnə UUID/100% trafik, target Worker/account, hər iki namespace-də 0 obyekt, dörd unikal UUID-nin ilkin approved-file hash-i, lokal literal false, eyni migration/binding-lər və faktiki disabled endpoint yoxlamaları PASS verdi. Yeni dry-run production guard `testImports=0`, bundle `99,272 byte` verdi; Wrangler final bundle **101.88 KiB / gzip 24.12 KiB** idi.

Preflight-dəki komanda dəyişdirilmədən icra edildi:

```powershell
node node_modules/wrangler/bin/wrangler.js deploy --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot --strict --no-autoconfig --durable-objects-code-update-mode immediate --message "Phase 5.1 disabled rollback data preservation"
```

Wrangler **4.151.0**, exit **0**. Upload 8.01s, triggers deploy 2.08s, Worker startup 2ms. `secret put/bulk`, activation, yeni login/scope, billing və başqa tətbiq deploy-u edilmədi. Mövcud secret-lər deploy-un `keepSecrets` davranışı ilə saxlanıldı; public Supabase vars uzaq metadata ilə uyğun qaldı. Raw log/tail açılmadı.

## Post-deployment yoxlamaları

- **PASS — health:** `GET /health` → 200, yalnız `{ok:true, protocol:1}`, `cache-control=no-store`.
- **PASS — protected HTTP:** create, join/action, ticket, snapshot, WS route və OPTIONS → 503 `pilot_disabled`. Saxta bearer, test identity, enable/bypass header və query davranışı dəyişmədi.
- **PASS — real WSS:** 3 upgrade sınağı → 503; 101 və açılan socket yoxdur.
- **PASS — inaccessible routes:** internal Guard/create, config/source, `__test` və yeni `__pause` fixture yolları → 404 `not_found`.
- **PASS — cəmi:** **26 HTTP + 3 WSS**, bütün assertions keçdi. Real JWT istifadə edilmədi; private payload, live match və gözlənilməz 500/502 görülmədi.
- **PASS — effective disabled:** deploy əvvəlində və sonrasında `pilot_disabled` cavabları alındı. `PILOT_ENABLED`, `PILOT_ALLOWLIST`, `PILOT_IP_HASH_KEY` secret adları yeni versiyanın settings-ində saxlanılır. Dörd hesabın lokal approved hash-i dəyişməyib. Cloudflare secret dəyərini geri qaytarmır: literal false/allowlist üçün ayrıca remote value readback iddia edilmir; təsdiq unchanged secret inheritance, Phase 4 mənşəyi və actual disabled davranışına əsaslanır.
- **PASS — Durable Objects:** `MATCHES → MatchDurableObject`, namespace `799516f1c1d04ef4b27b00e0bba7356e`: **0 → 0 obyekt**. `PILOT_GUARD → PilotGuard`, namespace `4cb51e1e7da94303bd3df7f79a3a67aa`: **0 → 0 obyekt**. Hər ikisi SQLite-dır; ID-lər dəyişməyib. Hesabda yenə yalnız 1 Worker və 2 namespace görünür.
- **PASS — migrations:** `v1` / `v2-pilot-guard` dəyişməyib; remote tag **`v2-pilot-guard`** qalıb. Yeni migration, binding və namespace yaradılmadı.
- **PASS — exceptions müşahidəsi:** mövcud aggregate GraphQL query-si HTTP 200 verdi. **15:06:28–15:07:58 UTC** pəncərəsində dataset 5 request, **0 error**, 0 subrequest göstərdi; API error yoxdur. Bu script səviyyəsində sampled/gecikən analytics-dir, bütün 29 probe-un tam trace-i və yalnız yeni UUID-yə ayrıca filtr deyil. Məqsədli 503-lər runtime exception sayılmır. Faktiki probe-larda da gözlənilməz server xətası olmadı.

DO sayı 0 olduğundan production-da alarm/storage fixture-si yaradılmadı və manual alarm trigger edilmədi. Background data-preservation sübutu əvvəlki 81/81 lokal test, dəyişməyən candidate hash-i və yeni deploy versiyasının identifikasiyasına əsaslanır; deaktiv HTTP smoke-u ayrıca real DO alarm testi kimi təqdim edilmir.

## Rollback baseline qeydiyyatı

Yeni versiya qəbul yoxlamalarını keçərək **təhlükəsiz deaktiv Phase 5.1 rollback baseline** kimi qeydə alındı. Machine-readable qeyd: `.verification/phase52-deployment-2026-10-15T15-04-29-422Z/safe-rollback-baseline.json`.

Yalnız gələcək ayrıca açıq rollback icazəsi, eyni namespace/migration uyğunluğu və disabled vəziyyətin təkrar yoxlanmasından sonra:

```powershell
node node_modules/wrangler/bin/wrangler.js rollback 0b9b7a8f-fbf2-4061-b519-78efcf782d36 --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot --durable-objects-code-update-mode immediate --message "Restore verified disabled Phase5.1 rollback fix"
```

Bu rollback əmri **icra edilməyib**. Köhnə qüsurlu versiyalara və arqumentsiz rollback-ə qayıtmayın. SQL/migration/namespace/alarm silinməsi yoxdur; kod rollback-i storage restore deyil. Secret dəyişməsi/restore xəbərdarlığında dayanın, avtomatik təsdiq etməyin.

## Xətalar, sərhədlər və qalan bloklayıcılar

Deploy və post-check zamanı fatal error və təsdiqlənmiş komandadan yayınma olmadı. `whoami` əvvəlki kimi bəzi geniş default OAuth scope-larının çatmadığı barədə ümumi warning verdi; əlavə scope tələb edilmədi və mövcud icazələr deploy üçün kifayət etdi. Billing aktivləşdirilmədi və plan dəyişdirilmədi.

Canlı dörd oyunçulu pilot **hələ NO-GO**:

1. Dörd ayrı legitim hesabla real ES256 session/JWT uçdan uca yoxlaması və beşinci/expired/tampered hesabın mənfi sınaqları qalır. Deaktiv Worker auth-dan əvvəl bloklayır; bunu yoxlamaq üçün flag açılmadı.
2. Private ingress/preview URL əhatəsi, faktiki plan/quota və operator monitorinq/stop hədləri tamamlanmalıdır.
3. Dörd client real şəbəkədə seat/private hands, legal/illegal move, PASS/timeout, scoring/101 set sonu, disconnect/reconnect/persistence və session fencing planını icra etməlidir; bunun üçün ayrıca activation icazəsi lazımdır.
4. Resume tam yeni timer intervalı verir, dəqiq qalan saniyəni bərpa etmir. False-u müşahidə etməyən qısa disable/enable və itmiş Guard reservation üçün fail-closed məhdudiyyətləri Phase 5.1 hesabatında qalır.

## Scope və sübutların qorunması

967 əvvəlcədən mövcud source/config/test/sənəd faylının hash müqayisəsində dəyişiklik və silinmə yoxdur; candidate input-ları da dəyişməyib. Mövcud Git dirty/untracked məzmun qorunub. Yalnız bu yeni hesabat və `.verification/phase52-deployment-2026-10-15T15-04-29-422Z/` daxilində lokal deployment sübutları əlavə edilib. Unreal source/assets/config, Supabase production, Android build/cook/package/sign/archive və Git stage/commit əməliyyatı aparılmayıb.

**Burada dayanılıb: yeni rollback fix deploy olunub, yoxlanıb və pilot deaktiv saxlanılıb.**
