# Phase 6A — 4-client local harness

Tarix: 15 oktyabr 2026 (Bakı). Harness yalnız local loopback Wrangler fixture üçündür; production URL-ə qoşulmağı qadağan edən host yoxlaması var.

## Tətbiq

- scripts/load.ts 1/5/25/50 match mode-u, match başına 4 synthetic UUID, HTTP və WebSocket gameplay, move/replay/stale/illegal/race assertions, private snapshot yoxlaması və disconnect/reconnect dəstəkləyir.
- WebSocket ticket yalnız X-WebSocket-Ticket header-də göndərilir; query credential yoxdur. npm ws client istifadə edilir, private hand və error body output-a salınmır.
- Structured JSON ölçülərinə HTTP sayı, WS connect/message sayı, failure reason class, latency percentiles, client process CPU və RSS sample daxildir.
- scripts/load-dev.mjs wrangler.load.test.jsonc-i 127.0.0.1:8787-də işə salır və DOMINONLINE_TEST_OUTPUT altında mövcud olmayan ayrı persistence qovluğu yaradır. Mövcud qovluq varsa dayandırır.
- wrangler.load.test.jsonc synthetic enabled config-i yalnız test/fixture-worker.ts ilə local fixture build guard arxasında istifadə edir. Production config və Worker code dəyişməyib.

## İcra qaydası

Bir dəfəlik təzə output root verin; serveri ayrıca terminalda saxlayın, sonra harness-i qaçırın. Nümunə:

    $env:DOMINONLINE_TEST_OUTPUT = Join-Path $env:TEMP ('dominonline-load-' + [guid]::NewGuid().ToString('N'))
    npm run load:dev
    npm run load -- 1 --reconnect-all

Yeni run üçün yeni GUID/root istifadə edin. Mövcud test state-i overwrite etməyin. Serveri test bitəndə bağlayın. Harness loopback hostdan başqa ünvanı qəbul etmir.

## Limit

Fixture auth allowlist-i dörd test identity ilə məhdud; PILOT_MAX_ACTIVE_MATCHES=1 həm local pilot binding-də, həm fixture gate-də. Buna görə eyni fixture ilə 20/100/200/1000 identity capacity ölçüsü alınmır. Çox-match results blocked sayılır və fixture quota/authorization nəticələri Cloudflare load deyil.
