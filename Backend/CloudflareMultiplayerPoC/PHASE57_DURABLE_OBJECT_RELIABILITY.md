# Phase 5.7 — Durable Object etibarlılığı

Tarix: 15 oktyabr 2026 (Bakı).

## Yekun status: lokal PASS, uzaq mühit UNVERIFIED

Worker match state-ni SQLite-backed Durable Object-da saxlayır. Action transaction-u state dəyişikliyi, idempotency receipt, event və alarm yenilənməsini koordinasiya edir. Match state version və move ID təkrarlanan/yarışan hərəkətləri seriallaşdırmağa imkan verir. WebSocket attachment-dən verified account/seat/session state bərpa edilir; hibernation API istifadə olunur. PilotGuard limit və connection lease vəziyyətini persistent saxlayır.

Yerli test sübutu (npm.cmd test, 81/81 PASS):

- Real local SQLite rollback, concurrent move-larda bir qəbul, canonical retry idempotency.
- DO/runtime restart sonrası state və duplicate receipt bərpası.
- WS ticket identity, one-use replay, expiry, private snapshot və duplicate session fencing.
- Alarm yarışları yalnız bir turn irəlilədir; finalized receipt once-only; completed match cleanup bounded SQL state silir.
- Disabled DO alarm/constructor/WS yolları state və SQLite qeydini saxlayır; pilot dayandırılıb yenidən açılanda overdue timeout fırtınası yaratmır.

State corruption recovery üçün ayrıca self-heal/backfill mexanizmi sübut edilmədi; bu, lokal restart/persistence testlərindən fərqlidir. Canlı DO migration, alarm və billing davranışı burada sınaqdan keçirilməyib. Production-da migration icra edilməyib.

Worker finalization receipt yazır, lakin bu run Supabase backend-ə real nəticə delivery-si həyata keçirmədi. Uzaq persistence/cleanup və dörd müştəri ilə internet üzərindən restart bərpası UNVERIFIED qalır. Heç bir production DO state və alarm mutasiyası edilməyib.
