# Phase 5.7 — pilot monitoring planı

Tarix: 15 oktyabr 2026 (Bakı). Bu sənəd müşahidə planıdır; bu run zamanı yeni alert, dashboard və ya account setting yaradılmayıb.

## Təhlükəsiz event ölçüləri

| Mövzu | Təklif olunan sayğac/ölçü | Sərhəd |
|---|---|---|
| Trafik | route class, HTTP status, duration | raw URL ID və body yazılmasın |
| Match/player | active match count, active seat count, create/complete/abandon | UID-ni event log-a yazmayın |
| WebSocket | active sockets, connect/close code, reconnect count, propagation delay | ticket və Authorization header heç vaxt yazılmasın |
| Auth | accepted/rejected reason class, JWKS/Auth dependency status | token, claims, email, key material yazılmasın |
| Gameplay | action result class, stale/duplicate/illegal counts, action latency | tile hand/body və private snapshot yazılmasın |
| DO/SQLite | exceptions, alarm success/failure, transaction duration, storage/row trend | SQL dəyərləri və match payload-ları yazılmasın |
| PilotGuard | limit class, denial counts, lease conflict | hashed IP key və account key-i log etməyin |

Source testləri scripts/load.ts output-unı sanitized structured JSON edir və HTTP body/error/private hand çap etmir. Worker logları və Cloudflare dashboard observability konfiqurasiyası bu task-da live olaraq qurulmayıb.

## Pilot başlanğıcından öncə tələb olunan görünüşlər

1. Worker request/status/error və p95 latency.
2. Durable Object exception, alarms, SQLite quota/storage.
3. Aktiv matç/seat və WebSocket/reconnect.
4. Auth/JWKS unavailable, unauthorized və rate-limited səbəb sinifləri.
5. Quota alarm thresholds və kontakt növbəsi.

Alert threshold-ları account planı və baseline ölçmədən sonra seçilməlidir; rəqəmlər burada uydurulmur. İlk canlı 4 hesab üçün operator runbook-u açıq olmalı, bir incident owner aktiv qalmalı, stop qərarı PILOT_ENABLED=false proseduruna bağlanmalıdır. Hər incidentdən sonra tokenlər və hands ehtiva etməyən redaktə edilmiş summary saxlanıla bilər.

## Məxfi məlumat siyasəti

JWT, password, refresh token, private key, Authorization, WS ticket, email/UID listesi və hidden domino hands log/metrics/traces-a daxil edilməməlidir. Local synthetic IDs production user IDs deyil. Telemetry retention/export də pilotdan öncə privacy owner tərəfindən təsdiqlənməlidir.
