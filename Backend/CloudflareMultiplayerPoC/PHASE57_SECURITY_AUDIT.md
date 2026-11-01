# Phase 5.7 — Cloudflare və multiplayer təhlükəsizlik auditi

Tarix: 15 oktyabr 2026 (Bakı).

## Ümumi status: BLOCKED (pilot üçün)

Lokal auth, disabled lifecycle və multiplayer təhlükəsizlik regresiyaları PASS. Tam Cloudflare ingress/dashboard konfiqurasiyası, remote allowlist readback-i və real account auth sübutu yoxdur; buna görə pilot təhlükəsizliyi üzrə yekun PASS deyil.

## Ingress və disabled gate

- wrangler.pilot.local.jsonc workers.dev hədəf URL-i göstərir, explicit routes yoxdur; public workers.dev hostu mövcuddur. Public health qəsdən açıqdır; /matches protected route-ları policy(env) yoxlamasından əvvəl auth-a keçmir.
- Live read-only smoke: /health 200; match create, snapshot, action, ticket və WebSocket upgrade disabled 503 qaytardı; upgrade 101 olmadı; CORS allow-origin header-i verilmədi.
- Preview URL/account Dashboard parametrləri ayrıca oxuna bilməyib. Cari Cloudflare docs-a görə DO istifadə edən Worker üçün version-specific URL davranışı xüsusi məhdudiyyətə malikdir; hesabın mövcud preview setting-i yenə də dashboard-da yoxlanmalıdır.
- Source-da WebSocket Origin allowlist yoxlaması aşkar edilmədi. CORS header-in olmaması WebSocket Origin qoruması demək deyil. Bu, pilotdan əvvəl ayrıca dizayn/review tələb edən açıq gap-dır, amma bu disabled vəziyyətdə gate bypass sübutu deyil.
- Authorization: Bearer tələb edilir; ticket X-WebSocket-Ticket header-ində, URL query-də deyil. Query credential rədd edilir. Action body 4096 byte həddi və body parser məhdudiyyətləri var. PilotGuard HTTP, auth failure, upgrade, ticket, account və lease limitləri tətbiq edir.
- Source/config-də edge/WAF rate limit policy-si təsdiqlənmədi; local application-level limitlər Cloudflare edge policy-sinin əvəzi sayılmır.

## Lokal regression sübutu

npm.cmd test: 81/81 PASS, o cümlədən anonymous/invalid/expired JWT, nonallowlisted user, configuration fail-closed, private hands, ticket replay/expiry, oversized message, duplicate/stale/illegal/racing move, rate caps, disabled constructor/alarm/WS, timer resume və restart coverage. Bu lokal testlər remote hesab ayarlarını sınaqdan keçirmir.

## Açıq tədbirlər

1. Pilotdan öncə account Dashboard-da workers.dev, preview URL, version URL və route exposure-i owner yoxlasın.
2. Origin policy tələbi/protokolu müəyyən edib WebSocket ingress riskini ayrıca həll etsin.
3. Stage B secret update/deploy sübutu və real login gələrək status yenilənməyənədək PILOT_ENABLED=false qalsın.
4. Edge/WAF, alert və quota visibility təmin edilmədən 4 real hesabla live pilot başlamasın.
