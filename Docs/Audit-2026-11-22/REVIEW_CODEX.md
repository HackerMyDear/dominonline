# Review: Codex 6.2 — Backend (1-ci dalğa: A1–A3)

Yoxlayan: Supervisor, 22.11.2026. A4 başlanmayıb (Opus RPC-ləri hazırdır, Codex növbəti mərhələdə edəcək).

## Qərar: DÜZƏLİŞ LAZIMDIR (1 uyğunluq problemi + təmizlik)

## Sərhədlər
Dəyişən fayllar yalnız `Backend/CloudflareMultiplayerPoC/` (src, test, wrangler.jsonc) və RESULT faylıdır. Commit, push və deploy edilməyib. `PILOT_MAX_ACTIVE_MATCHES` dəyişməz qalıb (`"1"`).

## Testlər (özüm işə saldım)
- `npm run check` → exit 0.
- `NODE_OPTIONS=--require=./.test-os-shim.cjs node --import tsx --test --test-concurrency=1 test/*.test.ts` → **189 pass, 0 fail**.
- Paralel `npm test`-də 1 sosial timing testinin flaky olduğunu RESULT özü yazır. Bu, test-harness işidir. Bloklamır, FINAL_REPORT-a açıq bənd kimi düşür.

## Kod yoxlaması
- **A1** `src/pilot/PilotGuard.ts:137-150`: `fail:global` və `pre:global` çıxarılıb, yalnız IP bucket limiti qalıb. Bir mənbə artıq hamını bloklaya bilmir. Qalıq: bucket 64-dür (`policy.ts ipBucket`), hücumçu öz bucket-ini doldurursa, həmin hash bucket-ə düşən qanuni istifadəçilərin ~1/64-ü də təsirlənir. Bu qəbul ediləndir.
- **A2** `src/match/MatchDurableObject.ts`:
  - retry metadata alarm-dan əvvəl yazılır;
  - backoff 5s → 30s → 5m → 1h;
  - `deleteAll()` yalnız pending=0 olanda çağırılır (`~1343`);
  - 7 gündən sonra `DOMINO_FINALIZATION_DROPPED` tam payload ilə loglanır;
  - fetch 5s timeout-ludur (`ResultForwarder.ts`);
  - nəticə yalnız `recorded`/`duplicate` cavabından sonra forwarded sayılır.
  - Düzgündür, testlər əhatə edir.
- **A3** `ROOM_LIST_LIMIT` (`worker.ts:89-99`, `wrangler.jsonc`) və RPC ölçüsü + birləşdirmə təklifi tələbə uyğundur.

## Düzəliş lazımdır
1. **Buraxılmış client-lərlə uyğunsuzluq** — `src/worker.ts:89-99`, `wrangler.jsonc` `ROOM_LIST_LIMIT: "20"`.
   - Client otaq siyahısında 2-dən çox sətri bütün cavabı rədd edir: `Source/Dominonline/DominoOnlineTransport.cpp:24` (`Rows->Num()>2` → return false). Codex əvvəlki xəbərdarlıq şərhini ("Released clients reject a room list longer than two rows") silib.
   - İndi bu görünmür, çünki `PILOT_MAX_ACTIVE_MATCHES=1`, Guard da `LIMIT maxMatches` qaytarır. Amma pilot limiti ≥ 3 olan kimi Play-dəki bütün client-lərdə onlayn otaq siyahısı boş görünəcək.
   - Tələb (supervisor qərarı): `wrangler.jsonc`-də `ROOM_LIST_LIMIT: "2"`, kodda default da `2`. Şərh `DominoOnlineTransport.cpp:24`-ə istinad etsin. Test: env olmadıqda 3 joinable otaqdan 2-si qaytarılsın. 20-yə qaldırmaq client yeniləməsindən sonra ediləcək (Gemini/client tapşırığı, FINAL_REPORT).
2. **Təmizlik:**
   - `Backend/CloudflareMultiplayerPoC/.test-run-output.txt` və `.test-run-output-2.txt` silinsin, lazım deyil.
   - `.test-os-shim.cjs` yalnız bu sandbox-un `os.userInfo` ENOMEM problemi üçündür. Ya `.verification/` qovluğuna köçürülsün (ignore olunur), ya da `.gitignore`-a əlavə olunsun. Repo-ya düşməməlidir.

## Qeydlər (bloklamır, FINAL_REPORT-a)
- `RESULT_FORWARDING` production-da "on" deyilsə, hər tamamlanmış matç DO-su 7 gün saxlanılır və saatlıq alarm alır, sonra `DROPPED` loglanır. Pilot ölçüsündə (1 matç) problem deyil. Forwarding-in açılması `db push`-dan sonra istifadəçi addımıdır.
- `finish()` artıq forward-u gözləyir (əvvəl `waitUntil` idi). Broadcast ondan əvvəl gedir, ona görə oyunçular gecikmə görmür. Yalnız gedişi edən oyunçunun HTTP/WS cavabı ən çox ~20s gecikə bilər (4 × 5s timeout). Qəbul edilir.
- `observability.enabled=false` (`wrangler.jsonc`) olduğu üçün `DROPPED` logları saxlanılmır. Release-dən əvvəl istifadəçi qərarı lazımdır.

---

## Təkrar review (A1–A3 düzəlişləri): QƏBUL
- `wrangler.jsonc:35` → `ROOM_LIST_LIMIT: "2"`. Kodda default 20 qalır (main qərarı). Deploy olunan dəyər wrangler-dən gəldiyi üçün buraxılmış client-lər qorunur.
- **İstifadəçi addımı (FINAL_REPORT):** limit yalnız G11 olan client Play-də yayımlanıb oyunçulara çatandan sonra 20-yə qaldırılsın. Bu Codex-in növbəsində deyil.
- Temp fayllar silinib. Shim `.verification/serial-os-shim.cjs`-ə köçürülüb (ignore olunur). Backend-də untracked fayl qalmayıb.
- `test/pilot.test.ts` → **31 pass, 0 fail** (özüm işə saldım). Əvvəlki tam serial suite 189/189 keçmişdi.
- Codex A4-ə, sonra C5–C9-a keçə bilər. C9 boş işdir (`.gitignore:2`). `TASK_CODEX_O5_TOURNAMENT_HOST.md` (yalnız 2x2) C5–C9-dan sonra gəlir.

---

# Review: Codex — A4 (table prop / gift yoxlaması, audit 2.3)

## Qərar: QƏBUL

- **Sərhəd:** yalnız `Backend/CloudflareMultiplayerPoC/`.
  - Yeni: `src/match/TableCosmeticVerification.ts`, `test/table-cosmetic-rpc.test.ts`, `test/table-cosmetic-verification.test.ts`.
  - Dəyişən: `MatchDurableObject.ts`, `reliability.test.ts`, `social-gifts.test.ts`.
- **Testlər (özüm):** `npm run check` exit 0. Serial tam suite **203 pass, 0 fail**.
- **Props:** `TableCosmeticVerification.ts:26-35`. Sahib olunmayan açarlar boşaldılır, set rədd edilmir. RPC cavabı yalnız string massivi olanda qəbul olunur, əks halda hamısı boşaldılır (fail closed).
  - Bütün `set_table_props` yolları (`MatchDurableObject.ts:591-600`, WS yolu `:1175` də `mutate`-dən keçir) yoxlamadan keçir.
  - `tablePropAssignments` sayğacı (`:597,627`) gec gələn RPC cavabının yeni seçimi üstələməsinin qarşısını alır.
- **Gift:** `MatchDurableObject.ts:404-418`. Göndərən və hədəf əvvəlcə lokal yoxlanır, sonra RPC çağırılır.
  - Yalnız `=== true` cavabı keşlənir (256 limit) və yayımlanır.
  - RPC-dən sonra state yenidən oxunur, ona görə race-lər nəzərə alınıb.
  - Xəta və ya 3s timeout olanda gift yayımlanmır, oyun davam edir.
- **URL:** yalnız `https:` qəbul olunur (`:13`), service key header-i mövcud helper-dən gəlir.

## Qeydlər (FINAL_REPORT)
- **İstifadəçi addımı:** canlı işləməsi üçün `db push`. Miqrasiya `20261122120200` olmadan RPC 404 qaytarır, nəticədə bütün table prop-lar boş görünür və gift-lər yayımlanmır (fail closed).
- `SUPABASE_SERVICE_ROLE_KEY` secret-i Worker-də olmalıdır, əks halda eyni effekt olur. Deploy-dan əvvəl istifadəçi yoxlamalıdır.

---

# Review: Codex — Wave 2 C5 (lease + gameplay bir RPC-də)

## Qərar: QƏBUL
- `src/pilot/PilotGuard.ts:205-217`: `admit_gameplay` əvvəlcə `checkLease`-i, sonra gameplay budget-ini Guard-ın eyni sorğusunda icra edir. Lease etibarsızdırsa, budget çıxılmadan atılır.
- `MatchDurableObject.ts:1111-1118`: social və pozuq JSON əvvəlki kimi yalnız `lease_check` keçir, qalan mesajlar (ping daxil) bir RPC ilə keçir. RPC-dən sonra session yenidən yoxlanır (`:1120-1125`), `session_superseded` dərhal işləyir. Keş yoxdur, gecikmə də yoxdur.
- Köhnə `gameplay` op-u (`:961`, HTTP yolu) qalır, uyğunluq pozulmur.
- **Testlər (özüm):** serial tam suite **209 pass, 0 fail**. Ölçü (Codex, lokal): RPC p50 9.9 → 4.9 ms.

---

# Review: Codex — Wave 2 C6 (venue manifestində sha256)

## Qərar: QƏBUL
- `tools/split_venue_paks.ps1`: hər faylda `sha1` qalır, `sha256` (lowercase hex) əlavə olunub. `tools/upload_venue_paks.ps1`: upload-dan əvvəl `sha256` formatı (`^[0-9a-f]{64}$`) və həqiqi hash yoxlanır, uyğunsuzluq olanda proses dayanır.
- Scope qərarı (supervisor): `tools/`-dakı iki skript `WAVE2_TASKS.md` C6-da adı çəkilən "venues.json generasiya skripti"dir, ona görə icazəlidir. `ArtSource/`-a toxunulmayıb.
- Testlər: serial 209/209 (C5 ilə eyni kod bazası, `venue-content.test.ts` daxildir).
- **İstifadəçi addımı (FINAL_REPORT):** R2-dəki indiki `venues.json`-da `sha256` yoxdur. `split_venue_paks.ps1` + `upload_venue_paks.ps1` yenidən işə salınana qədər client sha1 fallback-dən istifadə edəcək (Gemini G3).
- Qeyd: `tools/__pycache__/` untracked qovluğu var. Codex-in işi deyil, istifadəçi silə bilər.

---

# Review: Codex — Wave 2 C7 (disconnect zamanı avtomatik gediş)

## Qərar: GÖZLƏYİR (main sessiyanın qərarı)
- İddia doğrudur: `MatchEngine.ts:446`, `opts[random(opts.length)]` (prod-da `secureRandom`). Client `DominoAutoMoveRules.cpp` də təsadüfi seçir.
- Codex düzgün dayanıb: native diferensial fixture-lar server və client-in eyni random funksiyası ilə eyni seçim etdiyini tələb edir. Yalnız serveri dəyişmək parity-ni pozar.
- Tövsiyə main-ə göndərildi: eyni deterministik qayda hər iki tərəfdə. Ən böyük xal → double üstün → ilk legal sıra.
- Testlər: kod dəyişməyib, 209/209 əvvəlki kimidir.
- **Main qərarı (22.11):** (a). Codex C8-dən sonra C7b-də server, fixture-lar, `DominoAutoMoveRules.*` və `DominoAutoMoveTest.cpp` fayllarını eyni spec-ə keçirir. UE build Gemini-nin build-i ilə eyni vaxtda getməməlidir.

---

# Review: Codex — Wave 2 C8 (HSTS/CSP/SRI) və C9

## C9: QƏBUL
Kod dəyişikliyi yoxdur. `.verification/` artıq `.gitignore:2`-dədir.

## C8: DÜZƏLİŞ LAZIMDIR (kiçik)
Yaxşı tərəflər:
- HSTS var.
- Hər səhifənin öz CSP-si var, `unsafe-inline` yoxdur (istisna: `/login`, Google GSI üslubları üçün `style-src 'unsafe-inline'`; Google-un tələbidir, qəbul olunur).
- `script-src-attr 'none'`.
- 10 səhifədə Supabase `dist/umd/supabase.js` SRI + crossorigin. Three.js r128 sha384 + crossorigin.
- `Web/admin/` faylları dəyişməyib.

Problem:
1. `Web/firebase.json` regex-lərində `\-` escape-i var: `^/account\-deletion…`, `^/reset\-password…`. Lokal `firebase emulators:start --only hosting` (CLI 12.9.0) konfiqi `/…/u` flag-i ilə kompilyasiya edir və `SyntaxError: Invalid regular expression … Invalid escape` ilə çökür. Production RE2 bunu qəbul edə bilər, amma lokal hosting işləmir. `-` regex-də escape tələb etmir.
   - Düzəliş: hər iki regex-də `\-` → `-`.
   - Test: `firebase emulators:start --only hosting` açılsın, `curl -D -` ilə `/`, `/admin/`, `/login/`, `/account-deletion/` CSP header-ləri yoxlansın. Hər səhifədə per-page CSP-nin `**` CSP-ni əvəz etdiyi təsdiqlənsin, çünki iki CSP header birlikdə göndərilsə jsdelivr hər yerdə bloklanar.

Qeyd: düzəldilmiş surətdə emulator mənim mühitimdə əlaqəsiz `getTime` xətası ilə 500 qaytardı, ona görə header birləşməsini özüm təsdiqləyə bilmədim. Superstatic header-ləri `setHeader` ilə yazır, ona görə sonrakı qayda əvvəlkini əvəz etməlidir. Yenə də Codex və ya istifadəçi təsdiqləməlidir.

**İstifadəçi addımı (FINAL_REPORT):** deploy-dan sonra (və ya preview channel-də) hər səhifəni brauzerdə açıb console-da CSP/SRI xətası olmadığını yoxla.

## C8 təkrar review: QƏBUL (brauzerdə yoxlanıb)
- `Web/firebase.json` regex-lərində artıq `\-` yoxdur.
- **Header birləşməsi:** lokal Firebase hosting emulator-u bu maşında Node 24 ilə superstatic xətası (`stat.mtime` undefined, `fs.js:89`) verdiyi üçün fayl verə bilmədi. Bu, mühit problemidir, konfiqlə bağlı deyil. Ona görə `Web/`-i `firebase.json` header qaydalarını eyni semantika ilə (bütün uyğun qaydalar ardıcıl, sonrakı `setHeader` əvvəlkini əvəz edir) tətbiq edən kiçik lokal serverlə verdim. Hər səhifədə **tam 1 CSP header** var və o, səhifənin öz CSP-sidir.
- **Built-in browser (Chromium), 11 səhifə:** `/`, `/leaderboard`, `/news`, `/login`, `/admin`, `/faq`, `/profile`, `/privacy`, `/terms`, `/account-deletion`, `/reset-password`. Console-da CSP və SRI xətası yoxdur.
  - SRI işləyir: `window.supabase` hər səhifədə yüklənir. Ana səhifədə `window.THREE` (r128 sha384) də yüklənir. `/login`-də Google GSI skripti də yüklənir.
  - CSP aktivdir: Supabase-ə `fetch` icazəlidir (açarsız 401, gözlənilən cavabdır). `https://example.com`-a fetch `connect-src` ilə bloklanır.
  - `/admin` və `/profile` daxil olmamış istifadəçini `/login`-ə yönləndirir, bu gözlənilən davranışdır. Daxil olmuş admin ilə yoxlama mümkün olmadı.
- **İstifadəçi addımı:** yalnız canlı deploy.
- Qeyd: regex düzəlişini Codex yox, codex-driver sessiyası edib. Dəyişiklik mexaniki idi və mən onu yoxladım, qəbul olunur. Production-da dublikat header birləşməsi: superstatic `setHeader` semantikası həm mənim, həm codex-driver-in simulyasiyasında tək CSP verir. Deploy-dan sonra bir `curl -D -` yoxlaması canlı deploy addımının bir hissəsidir (FINAL_REPORT).

---

# Review: Codex — Wave 2 C7b (deterministik avtomatik gediş, server + client)

## Qərar: QƏBUL
- **Server:** `MatchEngine.ts:484-494`, random çıxarılıb. Sıralama: xal cəmi ↓ → double → tile id ↑ → `left` əvvəl.
- **Client:** `DominoAutoMoveRules.cpp:136-155`, eyni sıra. `TileId = min*7+max` serverdəki `DominoRules.ts:3-4` ilə eynidir, `EDominoBoardSide::Left = 0` (`DominoBoard.h:11`).
- Filtrlər (tie-carry, açılış qaydası) seçimdən əvvəl qalır. Yalnız oynanan daş açılır, ona görə hidden-hand məxfiliyinə təsir yoxdur.
- `DominoGameMode.cpp`-yə toxunulmayıb (G5 ilə toqquşma yoxdur). RNG parametri uyğunluq üçün saxlanılıb, amma seçimdə istifadə olunmur.

## Testlər (özüm)
- `npm run check` exit 0.
- Serial tam suite: **209/210**. Uğursuz test `pilot.test.ts:326` ("match create limits … ten-minute/day windows") C7b ilə əlaqəsizdir və HEAD-də də var. Test real `Date.now()`-dan başlayıb saatı 30 dəqiqə irəli çəkir, UTC 23:30–00:00 aralığında gün pəncərəsini keçir. Mən onu 23:47 UTC-də işə saldım. Bu, **köhnə flaky testdir**.
- UE: `tools/run_automation_filter.ps1 -Filter Dominonline.DominoAutoMove` → **1/1 keçdi**. Build-i codex-driver edib, 121 s, Succeeded.

## Açıq (kiçik)
- `pilot.test.ts:326-354`: test real vaxt əvəzinə sabit başlanğıc vaxtı (məs. UTC günün ortası) istifadə etməlidir. Codex-ə O5-dən sonra kiçik təmizlik işi kimi verilib.

---

# Review: Codex — Wave 2 O5 Tournament Host (yalnız 2x2)

## Qərar: QƏBUL
- **Scope:** yalnız backend. Yeni: `src/tournaments/TournamentHost.ts`, `test/tournament-host.test.ts`, `test/tournament-worker.ts`. Dəyişən: `MatchDurableObject.ts`, `worker.ts`, `wrangler.jsonc`.
- **Testlər (özüm):** `tsc --noEmit` OK. Serial tam suite **224/224** (00:1x UTC). `scripts/pilot-build-check.mjs` → `testImports:0`, test entrypoint-i prod bundle-a düşmür.
- **Təhlükəsizlik:**
  - Gateway (`worker.ts:~120-143`) path-dəki UUID-ni yoxlayır. DO-ya gedən header-lər Worker-də sıfırdan qurulur, ona görə client `x-tournament-session`-ı saxtalaşdıra bilmir. DO (`MatchDurableObject.ts:911,920`) header-i pending session ilə tutuşdurur, adi matçda bu header olarsa 404 qaytarır.
  - Roster yalnız SQL-dən gəlir. `join/select_seat/set_ready/start/leave` turnirdə rədd olunur. User JWT-dən götürülür.
  - Proof, nonce, açar və join token log-a və ya client snapshot-a çıxmır.
  - Turnir nəticəsi `record_online_match_result`-a getmir (Elo və online coin-ə düşmür). Abandoned matçda qalib uydurulmur.
- **Default-lar təhlükəsizdir:** `TOURNAMENT_HOSTING=off`, `TOURNAMENT_TICK_FALLBACK=off`, host boşdur. Deploy turnir hosting-ini öz-özünə açmır. Cron `* * * * *` əlavə olunub.
- Bonus: `worker.ts`-də `ROOM_LIST_LIMIT` kod default-u 2-yə endirilib və client şərhi bərpa olunub. Əvvəlki tələbə uyğundur.

## Açıq suallar (main sessiyaya göndərildi)
1. Routing hazırda port marker `8443` ilə işləyir. Uzunmüddətli həll Supabase-də `transport`/`worker_url` sahələridir (yeni miqrasiya, Opus).
2. Turnir matçının hədəf qələbə sayı RPC-də yoxdur, engine default 6 istifadə olunur.
3. `PILOT_MAX_ACTIVE_MATCHES` turnirlərə tətbiq olunmur. Ayrıca turnir limiti lazımdırmı?
4. G7 routing müqaviləsi (`RESULT_CODEX_BACKEND.md` "Gemini / G7 üçün routing müqaviləsi") Gemini-yə ötürülməlidir.

## İstifadəçi addımları (FINAL_REPORT)
- `db push`;
- `SUPABASE_SERVICE_ROLE_KEY` Wrangler secret kimi;
- `TOURNAMENT_WORKER_HOST` + `TOURNAMENT_HOSTING=on`;
- pg_cron yoxdursa `TOURNAMENT_TICK_FALLBACK=on`;
- deploy;
- staging-də 4 hesabla end-to-end yoxlama.

---

# Review: pilot test UTC sərhədi düzəlişi: QƏBUL
- Düzəlişi codex-driver edib (Codex usage limiti). `test/pilot.test.ts:326-329`: start cari UTC günün 12:00-ıdır, 30 dəqiqəlik irəliləmə gün sərhədini keçmir. `src/` dəyişməyib.
- Özüm işə saldım (00:1x UTC): test 1/1 keçdi.

## Main qərarları (O5 Host açıq sualları, 22.11)
1. Port marker 8443 qalır. Supabase `transport`/`worker_url` sahələri FINAL_REPORT-da **növbəti iş** kimi yazılacaq.
2. Turnir hədəfi 6 qələbədir. RPC-də konfiqurasiya olunması **roadmap**-dadır.
3. Turnir üçün ayrıca concurrency limiti yoxdur (cron batch 20).
- G7 routing müqaviləsi `WAVE2_TASKS.md` G7 bölməsinin altına yazıldı.

## Codex işi tam bağlandı: A1–A4, C5, C6, C7b, C8, C9, O5 Host, pilot test.

## Wave 4 — C10/C11 (Opus auditor, 22.11)
**QƏBUL.**
- **Yoxlamalar:** `npm run check` keçdi. Serial suite 235/235 keçdi (özüm işlətdim).
- **Müqavilə A/B uyğundur:**
  - `/quickplay/join|status|cancel` `QUICKPLAY=on` olmayanda 404 qaytarır;
  - `bot_seats` nəticədə var;
  - Quick Play otaqları public room rezervasiyasına düşmür, ona görə köhnə client-lər onları görmür.
- **Deploy qeydi:** real deploy gitignore-dakı `wrangler.pilot.local.jsonc` ilə gedir. Deploydan əvvəl ona da bunları əlavə et:
  - `QUICKPLAY_QUEUE` DO binding-i;
  - `v3-quickplay` migration tag-i;
  - `QUICKPLAY`/`PUSH_SENDING` var-ları.
  Əks halda deploy xəta verəcək.
- **Deploy sırası:**
  1. db push O8/O9/O10;
  2. Worker deploy, flag-lər off;
  3. client;
  4. staging-də flag-lər on.
