# Phase 5.6 — deployed Worker read-only yoxlamaları

Tarix: 15 oktyabr 2026 (Bakı). Hədəf: dominonline-secure-pilot. Yoxlamalar read-only HTTP və Wrangler metadata sorğuları idi.

| Yoxlama | Nəticə |
|---|---|
| Cari deployment baseline | PASS — 100% trafik 0b9b7a8f-fbf2-4061-b519-78efcf782d36 |
| /health | PASS — HTTP 200, təhlükəsiz health cavabı |
| POST /matches | PASS — HTTP 503, pilot_disabled |
| məlum olmayan ID ilə snapshot | PASS — HTTP 503, pilot_disabled |
| action və ticket route-ları | PASS — HTTP 503, pilot_disabled |
| WebSocket upgrade | PASS — HTTP 503, pilot_disabled; 101 upgrade yoxdur |
| OPTIONS preflight | PASS — HTTP 503 disabled cavabı; Access-Control-Allow-Origin yoxdur |
| Authenticated pilot route acceptance | BLOCKED — disabled gate auth-dan əvvəl cavab verir |

Match yaradılmayıb, bearer token göndərilməyib, authenticated gameplay açılmayıb. Public endpoint-in cavabları disabled davranışını təsdiqləyir, lakin secret literal-ı readback etmir. Wrangler secret list yalnız binding adlarını göstərir. /health 200 olması gameplay əlçatanlığı demək deyil; protected endpoint-lərin 503 nəticəsi gate sübutudur.

Wrangler read-only whoami target account identity-ni təsdiqlədi, amma CLI bir neçə scope, o cümlədən workers:write barədə xəbərdarlıq verdi. Heç bir yazma/sınaq əmri verilməyib. Versiya siyahısı yoxlanmışdır; dashboard preview/version URL toggle-ları və route hesab parametrləri təsdiqlənməyib.
