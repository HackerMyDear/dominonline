# Phase 4 — ilk deaktiv Cloudflare deploy

Tarix: 15 oktyabr 2026, Asia/Baku. İstifadəçi yalnız ilk deaktiv, fail-closed deploy-u açıq şəkildə icazələndirdi. Canlı dörd oyunçulu pilot aktivləşdirilməyib.

## Faktiki nəticə

- Status: **uğurlu, deploy olunub və deaktiv vəziyyəti canlı endpoint-də yoxlanıb**.
- Worker: `dominonline-secure-pilot`.
- URL: https://dominonline-secure-pilot.poslandika.workers.dev
- Hesab: `poslandika@gmail.com`, account ID `2626ba6ac36db4e82f6338fb8b4b56d3`.
- Konfiqurasiya: Git ignore olunan `wrangler.pilot.local.jsonc`.
- İlk deaktiv upload versiyası: `2f3cf4ee-d3bc-4e50-8a7c-6e43606b6f96`.
- Secret-lər tətbiq edildikdən sonra aktiv versiya: **`1e7f01bf-4cc5-454e-933b-de405b4f8382`**, trafik 100% bu versiyadadır.
- Aktiv deployment ID: `adc53266-a159-444f-a7a9-db258daa4152`.

## Preflight

Deploy-dan əvvəl hesabda 0 Worker və 0 DO namespace var idi; seçilmiş Worker adı mövcud xidməti əvəz etmədi. Konfiqurasiyada başqa resurs binding-i, custom route, schedule və ya service binding yoxdur.

Dörd UUID-nin lokal faylı əvvəl təsdiqlənmiş hash ilə eynidir, UUID-lər unikaldır və wildcard yoxdur. `PILOT_MAX_ACTIVE_MATCHES=1`. ES256 imzası yalnız layihənin rəsmi JWKS-i ilə yoxlanır; issuer, `audience=authenticated`, expiration və `kid` yoxlamaları qalır. Əvvəlki HS256 tokenləri yalnız Supabase Auth `/user` doğrulamasından keçə bilər. WebSocket membership, qısaömürlü birdəfəlik ticket və session/lease qoruması saxlanılıb. Production build guard test fixture və bypass import-larını rədd edir.

Real public Supabase issuer və JWKS discovery yenidən yoxlandı; `kid=34eef361-356e-42a0-b73a-25bfa956bce0` ES256 açarı rəsmi JWKS-də var. Current ES256 / Previous HS256 statusu istifadəçinin Dashboard təsdiqinə əsaslanır. Real istifadəçi access tokeni istifadə edilməyib.

TypeScript, production build guard, Wrangler dry-run, bütün **60 lokal test** və real public konfiqurasiya ilə **12 lokal HTTP/WebSocket smoke yoxlaması** keçdi.

## Deaktiv deploy və secret-lər

Wrangler `deploy --config wrangler.pilot.local.jsonc --strict --no-autoconfig` ilə yalnız seçilmiş Worker deploy edildi. İlk upload zamanı enable binding yox idi; policy bunu deaktiv saydığı üçün `/matches` dərhal 503 `pilot_disabled` qaytardı.

Sonra Wrangler `secret bulk` vasitəsilə stdin-dən bir əməliyyatda yalnız bu üç binding tətbiq edildi:

- `PILOT_ENABLED`: literal `false`.
- `PILOT_ALLOWLIST`: əvvəl təsdiqlənmiş dörd UUID, başqa hesab yoxdur.
- `PILOT_IP_HASH_KEY`: proses yaddaşında kriptoqrafik təsadüfi yaradılmış açar.

Məxfi açar fayla və komanda sətrinə yazılmadı, dəyərlər terminal/report-a çıxarılmadı. Cloudflare API həmin secret-lərin adını/tipini qaytarır, dəyərini geri qaytarmır. Buna görə **deployed false təsdiqi** literal `false`-ın uğurlu Wrangler tətbiqi, aktiv versiyada `PILOT_ENABLED` secret binding-inin mövcudluğu və sonrakı bütün qorunan canlı sorğuların `pilot_disabled` qaytarması ilə əsaslandırılır; secret dəyərinin API-dən oxunduğu iddia edilmir.

Public Supabase URL və publishable key uzaq Worker settings-də lokal konfiqurasiya ilə eynidir. Raw observability lokal konfiqurasiyada açıq şəkildə `enabled=false` ilə deploy edildi. Uzaq `script-settings` cavabı `observability=null`, `logpush=false`, `tail_consumers=null` göstərir; API-də mövcud olmayan `enabled` sahəsi ayrıca `false` readback kimi təqdim edilmir.

## Durable Objects

Hər iki tələb olunan SQLite migration tətbiq edilib; uzaq Worker migration tag-i **`v2-pilot-guard`**-dır.

- `MATCHES → MatchDurableObject`, namespace `799516f1c1d04ef4b27b00e0bba7356e`, `use_sqlite=true`.
- `PILOT_GUARD → PilotGuard`, namespace `4cb51e1e7da94303bd3df7f79a3a67aa`, `use_sqlite=true`.

Canlı yoxlamalardan sonra hər iki namespace üzrə obyekt siyahısı boşdur: **0 Match obyekti, 0 Guard obyekti**. Hesabda yalnız bu 1 Worker və ona aid 2 namespace görünür. Başqa cloud resursu yaradılmayıb.

## Faktiki endpoint yoxlamaları

Secret tətbiqindən sonra **20 HTTP və 3 real WSS upgrade yoxlamasının hamısı keçdi**:

- `GET /health`: 200, yalnız `{ok:true, protocol:1}`.
- Anonim və saxta bearer ilə `POST /matches`: 503 `pilot_disabled`.
- Saxta test/internal identity, enable/bypass header-ləri və query parametrləri: 503 `pilot_disabled`.
- Join action, ticket, snapshot və WebSocket route-u: 503 `pilot_disabled`.
- Anonim, saxta identity və query ticket ilə real WebSocket upgrade-ləri: 503; heç bir 101 upgrade və açılan socket yoxdur.
- Test, Guard control, source/config və `.dev.vars` yolları: 404 `not_found`.
- JSON cavabları gözlənilən minimal obyektlərlə dəqiq müqayisə edildi, `cache-control=no-store` yoxlandı. Private oyun məlumatı, token və ticket qaytarılmadı.
- Gözlənilməz 500/502 və runtime error müşahidə edilmədi. 503 burada məqsədli deaktiv cavabdır.

## Plan və billing

Deploy mövcud hesab imkanları ilə uğurlu oldu. Ödənişli upgrade, billing aktivləşdirmə, ödəniş metodu və əlavə OAuth icazəsi tələb olunmadı və tətbiq edilmədi. Cloudflare Free plan SQLite DO-nu quota daxilində dəstəkləyir: [rəsmi pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/).

Hesabın billing subscription plan adı ayrıca API ilə təsdiqlənməyib; əvvəlki məhdud OAuth oxuması 403 vermişdi və icazələr genişləndirilmədi. Uzaq `usage_model=standard` dəyəri hesabın Free/Paid planının sübutu kimi istifadə edilmir. Canlı pilotdan əvvəl faktiki plan/quotanın Dashboard-da yoxlanması qalır. Free limitlər keçiləndə əməliyyatlar dayana bilər; tətbiq rate limit-i ümumi internet request quota-sının əvəzi deyil.

## Dörd oyunçulu pilotdan əvvəl qalan addımlar

1. Real ES256 Supabase access tokeni ilə uçdan uca issuer/audience/expiry/kid və dörd hesabın UUID uyğunluğu yoxlanmalıdır; tokenlər fayla, log-a və chat-a göndərilməməlidir.
2. Allowlist xaricində valid JWT, expired/tampered JWT və real ticket/reconnect ssenariləri ayrıca icazəli canlı pilot mərhələsində yoxlanmalıdır. Deaktiv endpoint bu mərhələdə auth-dan əvvəl 503 verdiyi üçün real Auth yoxlaması aparılmış sayılmır.
3. Private ingress/edge qoruması, hesab quotası, monitorinq, operator və tester hazırlığı tamamlanmalıdır. `workers.dev` üçün zone WAF qaydasının avtomatik işlədiyi fərz edilməməlidir.
4. Previous HS256 sessiyalarının qalan keçid ehtiyacı real sessiya məlumatı ilə qiymətləndirilməlidir; bu mərhələdə Auth settings və açarlar dəyişdirilməyib.
5. Deaktiv versiya ID-si yuxarıda saxlanılıb. Rollback üçün `MANUAL_PILOT_DEPLOYMENT.md` tətbiq olunur; rollback SQLite məlumatını geri çevirmir. Canlı aktivləşdirmə üçün ayrıca açıq istifadəçi icazəsi lazımdır.

**Burada dayanılıb: `PILOT_ENABLED=false`; canlı pilot aktivləşdirilməyib.** Supabase production yazısı və auth dəyişikliyi yoxdur. Unreal source/config/maps/assets dəyişdirilməyib, Android build/cook/package/sign/archive aparılmayıb, Git stage/commit edilməyib. Əvvəlki dirty və untracked fayllar qorunub.
