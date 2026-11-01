# MASTER 8.0 — lokal icra planı

Status: lokal qəbul PASS — Unreal 136/136, backend 94/94, dörd native client/19 əl/7 reconnect, rendered online və P0 PIE, UDP reqressiyası tamamlanıb. Yekun sübutlar: MASTER_8_0_CLOUDFLARE_ONLINE_REPORT.md. Production NO-GO; real provider/internet BLOCKED, Android cihazı NOT TESTED, ümumi/tarixi ECONNRESET UNRESOLVED. Deploy, production dəyişiklikləri və Android paketləmə qadağası saxlanılır.

1. Mövcud M5/M6/M7 sübutlarını, authority sərhədlərini və dirty/untracked faylları qorumaq. Başlanğıc nüsxələri: `Saved/Master8/Baseline/` (379 fayl).
2. Worker snapshot-larını UDP GameState/PlayerState-ə yazmadan ortaq, yalnız oxunan 3D təqdimat qatına bağlamaq.
3. Hesabın daxili credential körpüsü, native create/join, oturacaq/ready/start, təsdiqlənmiş gedişlər, reconnect və təmiz menyu marşrutunu tamamlamaq.
4. Dörd ayrıca native Unreal client ilə real lokal Worker matçı; Node yalnız proses/JWT/Worker orkestratoru və oxuma yoxlamasıdır.
5. GAME-003, təhlükəsizlik, idempotency, expiry və recovery sərhədlərini reqressiya ilə yoxlamaq; lokal trusted result körpüsünün həddini göstərmək.
6. Build, backend/Unreal reqressiyası, LAN reconnect və rendered online/P0 sübutları; yekun hesabatda faktiki status və internet hazırlıq boşluqları.

Lokal HTTP/WS istisnası yalnız Editor+Windows+development automation üçün açıq `-DominoMaster8Worker` bayrağı ilə `127.0.0.1:18786` ünvanına verilir. Məhsul endpoint-i `[Dominonline.Online] BaseUrl` vasitəsilə konfiqurasiya edilir və HTTPS tələb edir. TLS yoxlaması dəyişdirilmir. Production və pilot konfiqurasiyaları dəyişdirilmir.
