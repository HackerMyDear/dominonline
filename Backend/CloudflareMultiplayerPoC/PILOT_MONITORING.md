# Pilot xərc və usage monitorinqi

Tarix: 15 oktyabr 2026. Phase 5 yaln?z oxuma bax???d?r; Phase 4-d? Worker art?q deaktiv deploy edilib. ?lk run ???n model: d?rd istifad??i, bir mat?, 15 d?qiq?, c?mi 6 gameplay message/min. M?vcud probe h?r client ???n 2 saniy?d?n bir application ping g?nd?rdiyind?n maksimum 120 ping/min g?t?r?l?r. Bu s?n?d faktiki billing ?l?m?si deyil; q?rar v? q?surlar PHASE5_READINESS.md s?n?dind?dir.

## Təxmini əməliyyat xərci

Mövcud Workers Free hesabında aşağıdakı hədlər daxilində **$0 əlavə platform xərci** mümkün görünür. Hesab artıq Workers Paid-dirsə planın **$5/month minimumu** mövcuddur; aşağı pilot yükünün daxil olan hədlərə sığması gözlənir. Bu tapşırıq plan/billing dəyişməyib. Free SQLite DO istifadəsinin konkret hesabda mümkün olması ayrıca yoxlanmalıdır.

Rəsmi DO hədləri: Free 100,000 requests/day, 13,000 GB-s/day, 5 million rows read/day, 100,000 rows written/day, 5 GB storage. Paid 1 million requests/month və 400,000 GB-s/month daxildir; artıq request $0.15/million, duration $12.50/million GB-s. SQL write $1/million əlavə row; `setAlarm` və delete də yazı sayılır. [Cloudflare DO pricing](https://developers.cloudflare.com/durable-objects/platform/pricing/), [Workers pricing](https://developers.cloudflare.com/workers/platform/pricing/).

PilotGuard yeni əlavə xərc mənbəyidir: hər WS message üçün lease check + gameplay rate check ayrıca Guard request-dir; normal HTTP-də preauth/http/access və əmələ uyğun quota çağırışları var. Bunu WS message-in 20:1 billing güzəşti ilə qarışdırmayın: Guard-a fetch-lər ayrıca request-lərdir. Gündə 3 saat fərziyyəsində normal trafik üçün təxminən **5,000–15,000 DO requests/day və 10,000–40,000 SQL row writes/day** planlama aralığı nəzərdə tutulur. Bunlar lokal latency-dən çıxarılmış billing nəticələri deyil; finalization, lobby, retries, event pruning və alarm cleanup yazıları əlavə olunur.

Hər iki obyekt 3 saat/gün davamlı active qalsa təxminən 2×10,800s×0.125GB = **2,700 GB-s/day** olar. Bu sadəcə iki obyekt üçün konservativ duration modeli; completed/abandoned saxlanmış digər matçlar, pending I/O və hesabın başqa işləri ayrıca hesablanmalıdır. Hibernation optimallaşdırır, lakin remote eligibility və faktiki billed duration sübut edilməyib. Pilotda periodik per-second polling yoxdur; Guard cleanup coarse alarm-dır.

App rate limiter request gəlməsini və Worker/Guard billing-ini tam dayandırmır. Internet flood, uzun close handshakes və başqa hesab işləri bu aralığı poza bilər. Xərc alert-i billing hard cap deyil. Hesab imkanları ilə private ingress/edge qoruması və operator nəzarəti pilotdan əvvəl tələb olunur.

## Operator checklist-i

- [ ] Baseline account usage qeyd edildi; digər Worker/DO workloads ayrıldı. Yeni ödənişli resurs və plan aktivləşdirilmədi.
- [ ] Worker requests/status/CPU: 401, 403, 429, 5xx ayrı sayılır; raw URL query/header/body log saxlanmır. Dashboard aggregate metrics istifadə olunur; mövcud observability `enabled:false`-dır.
- [ ] `MatchDurableObject` və `PilotGuard` DO request/duration/active time ayrı müşahidə edilir. Guard trafikinin WS billing ilə səhv sayılmadığı yoxlanır.
- [ ] SQLite rows read/written və stored bytes hər namespace üçün qeyd edilir. Counter updates, idempotency rows, events, alarm updates, prune/delete və retention nəzərə alınır.
- [ ] `matches.active`: normalda maksimum 1; completed/abandoned release və 2 saatlıq reservation expiry izlənir. Guard rədd edilmiş cəhddə yeni matç obyekti yaratmır.
- [ ] Active authenticated lease maksimum 4 ümumi / account-a 1. Same-match replacement, old session fence və TCP CLOSING müddəti ayrıca qeyd olunur.
- [ ] Match alarm: turn deadline/expiry; duplicate alarm bir gediş. Guard cleanup: ilk coarse schedule, sonra ehtiyac olduqda hourly cleanup. Təkrar 1ms alarm loop və davamlı active duration olmasın.
- [ ] Waiting/playing match 2 saatda abandoned olur; 1 saat sonra storage cleanup. Completed retention 7 gündür. Outbox production Supabase-ə çatdırılmır; real mükafat verilmir.
- [ ] Ticket maksimum bir outstanding/user/match; expiry 60 saniyə; JWT expiry socket deadline-ını məhdudlaşdırır. Reconnect retry burst-ları limitdən çıxmır.
- [ ] Supabase JWKS/legacy `/user` calls, 429/5xx və latency ayrıca ölçülür. HS256 çağırışları Cloudflare qiymət modelinə daxil deyil.
- [ ] Receipt ceiling 4,096/match, public event retention təxminən 256; həddə yaxınlıq operatora göstərilir. Əlavə data retention manual edit/delete ilə dəyişdirilmir.

## Pilot üçün konservativ operator hədləri

Bu hədlər application config limitləri və faktiki ölçmə deyil; istifadənin monitorinqi üçün dayandırma siyasətidir:

- Gündə 50,000 DO request və ya 50,000 SQL write-a çatma proqnozu: araşdırın; 80,000-ə sürətli yaxınlaşma: pilotu dayandırın.
- Gündə 8,000 GB-s duration və ya storage-da gözlənilməz artım: hibernation/pending I/O/close səbəbini yoxlayın.
- 5 dəqiqədə təkrarlanan 5xx, unauthorized girişin uğurlu olması və ya private-hand/token sızması: dərhal NO-GO və deaktivləşdirmə.
- Paid hesabda pilot üçün ayrıca təxminən $1 incremental usage alert-i qoymaq mümkünlüyünü mövcud hesabda yoxlayın; platform limitinin həmin alert-də avtomatik dayandığını fərz etməyin. Bu tapşırıq alert/billing konfiqurasiyası etməyib.

Hər ilk 15 dəqiqə, hər bir saat və run bitəndə yekun usage fərqini qeyd edin. Audit evidence yalnız saylar, status, vaxt və aggregate latency olmalıdır. JWT, ticket, əl, IP, allowlist və internal secret daxil edilməməlidir.


Phase 5 operator add?mlar?, CPU h?dl?ri, real session yoxlamas?, monitorinq bo?luqlar? v? data-preserving rollback m?hdudiyy?ti: [PHASE5_OPERATOR_RUNBOOK.md](PHASE5_OPERATOR_RUNBOOK.md). Guard active-match/lease say?n?n haz?r dashboard export-u yoxdur; m??ahid? mexanizmi t?sdiql?nm?d?n onu ?l??lm?? metric saymay?n.
