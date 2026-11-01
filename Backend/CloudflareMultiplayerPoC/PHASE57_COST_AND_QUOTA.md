# Phase 5.7 — Cloudflare xərc və kvota

Tarix: 15 oktyabr 2026 (Bakı). Hesab planı, trafik və usage dashboard-u bu task-da təsdiqlənməyib. Qiymətlər rəsmi sənədin bu tarixdə baxılan göstəriciləridir; region, hesab şərti və sonrakı dəyişikliklər üçün billing dashboard-u yoxlanmalıdır.

## Rəsmi limitlər/qiymətlər

- [Workers Pricing](https://developers.cloudflare.com/workers/platform/pricing/): Free plan 100,000 request/gün, invocation başına 10 ms CPU və 128 MB memory həddi; Paid plan aylıq minimum $5, 10M request və 30M CPU ms daxil, artıqları müvafiq olaraq $0.30/million request və $0.02/million CPU ms.
- [Durable Objects Pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/): Free 100,000 DO request/gün və 13,000 GB-s/gün; Paid plan 1M DO request və 400,000 GB-s/ay daxil, əlavə request $0.15/million, əlavə GB-s $12.50/million.
- DO incoming WebSocket mesajlarının request accounting-i 20:1-dir; hər yeni WS bağlantısı ayrıca request sayılır. WebSocket hibernation eligible olduqda idle duration charge saxlamır, lakin mesajlar və connect-lər pulsuz olmur.
- [DO Limits](https://developers.cloudflare.com/durable-objects/platform/limits/): SQLite free gündə 5M row read, 100k row write və account üzrə 5 GB storage; paid daxil 25B read, 50M write, 5 GB-month, sonra $0.001/million read, $1/million write və $0.20/GB-month. setAlarm SQLite write sayılır; delete-lər də write-dir.
- [WebSocket hibernation](https://developers.cloudflare.com/durable-objects/best-practices/websockets/) və [Wrangler config](https://developers.cloudflare.com/workers/wrangler/configuration/) konfiqurasiya faktlarını izah edir. Standart Workers pricing-də ayrıca egress/data transfer sətri görünmür; bu, hər third-party/service xərci olmadığını sübut etmir.

## Ölçülmüş bir-match fixture nəticəsi

Yerində local Wrangler fixture, 1 sintetik match / 4 client, hər dörd socket reconnect:

- 1 match yaradıldı; 4/4 synthetic identities.
- 8 WS connect/reconnect uğurlu, 0 uğursuz; 16 WS event frame-i alındı.
- 39 harness HTTP calls; 13 qəbul edilmiş action; duplicate 1, stale 1, illegal 1, concurrent race-də bir qalib.
- 4/4 private snapshot yoxlaması keçdi; privacy failure 0; ümumi error 0.
- move latency p50/p95/p99: 24.00/24.00/24.00 ms; action: 17.89/39.46/39.46 ms.
- reconnect p50/p95/p99: 16.93/46.09/46.09 ms; WebSocket connect: 26.53/46.09/46.09 ms; event propagation: 22.80/22.80/22.80 ms.
- Client process CPU: user 125 ms / system 15 ms; sampled client RSS peak 72,642,560 bytes; wall 684.9 ms.

Bunlar local client+fixture ölçüləridir; Cloudflare Worker CPU, DO request count/duration, SQLite rows, billed usage və capacity ölçüsü deyil.

## Ssenari cədvəli və təsnifat

Əsas yük: 4 client/match. Aşağıdakı linear equivalent 1-match run-un sabit request və reconnect sayını sadəcə vurur. 1 match sütunu MEASURED; qalan sütunlar CALCULATED workload extrapolation-dur. Heç biri Cloudflare cost/capacity ölçüsü deyil.

| Ssenari | Oyunçu | Harness HTTP calls, 39/match | WS connect/reconnect, 8/match | Alınan frames, 16/match | Yoxlama |
|---|---:|---:|---:|---:|---|
| 1 match | 4 | 39 measured | 8 measured | 16 measured | PASS, local fixture |
| 5 match | 20 | 195 calculated | 40 calculated | 80 calculated | BLOCKED: fixture yalnız 4 authorized synthetic ID ilə 1 match yarada bildi |
| 25 match | 100 | 975 calculated | 200 calculated | 400 calculated | BLOCKED, eyni auth/guard məhdudiyyəti |
| 50 match | 200 | 1,950 calculated | 400 calculated | 800 calculated | BLOCKED, təmiz Cloudflare-load ölçüsü deyil |
| 250 match | 1,000 | 9,750 calculated | 2,000 calculated | 4,000 calculated | NOT EXECUTED/BLOCKED; yalnız model ekstrapolyasiyası |

WebSocket event-lərinin DO request accounting-ə təsiri mesaj sayından ayrıca 20:1 qayda ilə hesablanmalıdır; DO internal request count, startup, alarm/SQLite row-ları bu harness ölçməyib. Oyun müddəti, heartbeat sayı və idle vaxt utilization hesabını dəyişir.

## Plan üçün istifadəli model

Monthly Workers cost and DO cost must be calculated separately from dashboard metrics. PilotGuard max active matches local config-də 1; live secret state confirmation isn't a usage estimate. Before budget approval gather per match: Worker requests, CPU ms, DO requests (including connect and 20:1 inbound WS accounting), active DO GB-s after hibernation, SQLite rows read/write, data size, alarms. Account tier, usage and forecast UNVERIFIED. Do not use local RSS as Cloudflare billable memory or local p50 as production SLO.
