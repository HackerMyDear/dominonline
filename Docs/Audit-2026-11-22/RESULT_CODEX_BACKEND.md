# Codex Backend nəticəsi — 2026-11-22

Əhatə: `TASK_CODEX_BACKEND.md` üzrə A1–A3. A4-ə başlanmayıb. Kod və test dəyişiklikləri yalnız `Backend/CloudflareMultiplayerPoC/` daxilindədir; bu hesabat tələb olunan istisnadır. Commit, push və deploy edilməyib.

## Əvvəlki yarımçıq işin yoxlanması

Başlanğıcda backend daxilində dəyişmiş 10 fayl yoxlandı. A1, forwarder-in `{ sent, pending }` nəticəsi, retry skeleti və mövcud regressiya testləri saxlanıldı. Aşağıdakılar düzəldildi:

- TTL alarmı retry vaxtından əvvəl istehlak ediləndə növbəti alarmın itməsi.
- Otaq limitinin həm Worker-də, həm də Guard SQL sorğusunda 20-yə sərt bağlanması.
- `PilotGuard.finish` xətasının retry metadata-sının yaranmasına mane olması.
- Cleanup zamanı lazımsız dərhal alarmın yarada bildiyi yarış; silinmədə alarm da təmizlənir.

İlk üç hal üçün test əvvəlcə real xətanı göstərdi, düzəlişdən sonra keçdi. Əvvəlki müvəqqəti `.test-os-shim.cjs` və `.test-run-output*.txt` faylları dəyişdirilmədi. Bu icranın yoxlama logları backend-in ignore edilmiş `.verification/` qovluğundadır.

## A1 — preauth bloklamasının ayrılması

`fail:global` və `pre:global` çıxarıldı. `fail:${bucket}` üçün 10/dəqiqə, `pre:${bucket}` üçün 120/dəqiqə qalır. Qlobal preauth limitini sadəcə yüksəltmək əvəzinə çıxarmaq seçildi: istənilən ortaq həddi bir mənbə dolduraraq başqa bucket-ləri bloklaya bilərdi. Qlobal bloklayan sayğac saxlanılmayıb.

Testlər bir bucket-dən 50 uğursuz auth cəhdindən sonra digər bucket-in qəbulunu, hücum edən bucket-in 429 almasını, müxtəlif bucket-lərdən 50 uğursuz auth və 600-dən artıq preauth sorğusunun ayrıca qanuni bucket-i bloklamamasını yoxlayır.

## A2 — davamlı nəticə göndərişi

- `forwardFinalizations()` `{ sent, pending }` qaytarır. Göndərilməmiş sətirlər forwarding söndürüləndə də pending sayılır; dörd sətirlik batch-dən kənarda qalanlar hesablanır.
- `finalization_retry` storage açarında `attempts`, `firstFailure`, `nextAt` saxlanılır. Alarm intervalı 5 saniyə → 30 saniyə → 5 dəqiqə → 1 saat → hər 1 saatdır. Retry və təhlükəsizlik alarmı şəbəkə çağırışından əvvəl yazılır.
- Completion nəticəsi PilotGuard registry RPC-sindən asılı olmadan retry-a daxil edilir. Erkən alarm cəhd sayını artırmır; restart metadata-nı sıfırlamır.
- Pending olduqda TTL socket-ləri bağlayır, state və finalizations saxlanılır, alarm yenidən qurulur. `deleteAll()` yalnız pending=0 olduqda çağırılır.
- İlk uğursuz cəhddən 7 gün sonra son göndəriş cəhdi də nəticə verməzsə, hər pending sətirin tam payload-u `DOMINO_FINALIZATION_DROPPED` event-i ilə JSON şəklində `console.error`-a yazılır. Logda matç/sətir ID-si, cəhd sayı və ilk xəta vaxtı var. Yalnız bundan sonra həmin sətir silinir və TTL cleanup-a icazə verilir.
- Upstream çağırışında 5 saniyəlik abort var; ilişən sorğu pending nəticəni qeyri-müəyyən müddət gözlətmir. Supabase-in `recorded` və ya `duplicate` təsdiqi olmadan sətir forwarded sayılmır.

Testlər: üç 503 → dördüncü 200; uğura qədər state/outbox-un qorunması; TTL-in pending nəticəni silməməsi; istehlak olunmuş alarmın yenidən qurulması; completion-dan dərhal retry; hourly backoff və restart; Guard 503; 7 günlük tam payload logu və cleanup; dörd sətirdən artıq batch; upstream timeout. Mövcud reliability testi forwarding söndürüləndə pending nəticənin TTL-dən sonra saxlanmasını gözləyir.

## A3 — pilot limitləri və RPC ölçüsü

`ROOM_LIST_LIMIT` env dəyişəni əlavə edildi; default və `wrangler.jsonc` dəyəri `20`-dir. Müsbət təhlükəsiz tam ədəd qəbul edilir; boş/yanlış, sıfır, mənfi və kəsr dəyərlərində default işləyir. Guard namizədləri mövcud pilot match cap-i daxilində qaytarır ki, konfiqurasiya edilmiş 20-dən böyük limit də işləsin. Testlər 2, default 20, 21 və yanlış dəyərləri əhatə edir.

**`PILOT_MAX_ACTIVE_MATCHES` dəyişdirilməyib: `wrangler.jsonc` daxilində `"1"` qalır.** Daha yüksək dəyərlər yalnız test fixture-lərindədir.

RPC ölçüsü, son düzgün serial tam icra: `lease_check` p50 **6.153 ms**, p95 **7.757 ms**; `gameplay` p50 **6.601 ms**, p95 **7.853 ms**; iki çağırışın cəmi p50 **12.793 ms**, p95 **16.197 ms**. Ölçü 4 isinmə nümunəsindən sonra 32 ardıcıl `lease_check` + `gameplay` cütü üzərindədir; cavab JSON-u da oxunur. Lokal Node harness → Miniflare/workerd DO roundtrip və SQL xərcləri daxildir. Bu, production regionlararası və ya sırf Match DO → Guard gecikməsi deyil.

Təklif: lease yoxlaması, inactivity yeniləməsi və gameplay budget-i Guard daxilində eyni transaction-da işlədən bir admission əməliyyatı yaratmaq mümkündür. Adi gameplay/ping mesajında 2 RPC → 1 RPC, yəni admission RPC sayında 50% azalma verər. Hazırkı sosial mesajlar yalnız lease yoxlamasından keçir; onların budget davranışı qorunmalıdır. Qısa lease cache-i reconnect zamanı köhnə sessiyanın dərhal bloklanmasını gecikdirə bilər; buna görə birləşdirmə üstün tutulur. **Bu mərhələdə nə birləşdirmə, nə də cache implementasiya edilib.**

## Dəyişən fayllar

Backend qovluğuna nəzərən:

- `src/pilot/PilotGuard.ts`
- `src/results/ResultForwarder.ts`
- `src/match/MatchDurableObject.ts`
- `src/worker.ts`
- `wrangler.jsonc`
- `test/pilot.test.ts`
- `test/result-forwarder.test.ts`
- `test/disabled-state-worker.ts`
- `test/disabled-state.test.ts`
- `test/reliability.test.ts`

## Yoxlama

`npm run check` exit 0:

```text
> check
> tsc --noEmit
```

Windows PowerShell-də npm `npm.cmd` ilə çağırılıb. Əlavə env olmadan ilk `npm test` zamanı `tsx` importu `uv_os_get_passwd returned ENOMEM` (`os.userInfo`) sandbox xətasına düşdü: bütün 24 test faylı test body-lərinə çatmadan fail oldu. Bu icranın tam çıxışı `.verification/.audit-npm-test-initial.txt` daxilindədir. Əvvəlki lokal OS shim-i yalnız test prosesinə preload etməklə suite işlədi; production kodu və npm script-ləri dəyişdirilmədi:

```powershell
$env:NODE_OPTIONS = '--require=./.test-os-shim.cjs'
npm.cmd test
```

İlk tam işləyən suite: 188 pass, 0 fail. Bundan sonra Guard xətası regressiyası əlavə edilib ayrıca RED → GREEN yoxlandı. Son kod vəziyyəti ilə default paralel tam icra 188 pass / 1 fail verdi: `paid gift presentation persists across actual TCP reconnect and stays outside legacy/gameplay frames` (`test/social-gifts.test.ts:121`) beş saniyəlik `social WebSocket condition timed out` xətası ilə dayandı. Eyni test əvvəlki tam icrada keçmişdi; testin özünə toxunulmayıb. Çıxış `.verification/audit-npm-test-final.txt` daxilində saxlanılıb.

`npm.cmd test -- --test-concurrency=1` cəhdi də 188 pass / 1 fail verdi: `social hello isolates legacy sockets while two clients exchange reactions outside gameplay receipts` (`test/reliability.test.ts:221`) reconnect-dən sonra 2 əvəzinə 3 sosial event gördü. Test cooldown-un reconnect tamamlanana qədər bitməyəcəyini fərz edir. Kiçik lokal probe göstərdi ki, npm parametrı fayl siyahısından sonra əlavə etdiyinə görə Node bu concurrency parametrini runner seçimi kimi qəbul etməmişdi: iki 300 ms-lik probe təxminən 374 ms çəkdi; düzgün yerləşmə ilə təxminən 726 ms. Bu icra həqiqi serial yoxlama sayılmır. Çıxış `.verification/audit-npm-test-serial.txt` daxilindədir.

Eyni 24 fayl düzgün serial runner əmri ilə tam yoxlandı, exit **0**:

```powershell
$env:NODE_OPTIONS = '--require=./.test-os-shim.cjs'
node --import tsx --test --test-concurrency=1 test/*.test.ts
```

Yekun nəticə: **189 test, 189 pass, 0 fail**, müddət təxminən 188.6 saniyə. `npm test` pretest mərhələsi əvvəlki icralarda native runner-i uğurla build edib; serial runner də həmin native diferensial testləri işlətdi. Tam çıxış `.verification/audit-test-serial-correct.txt` daxilindədir. Sonu:

```text
✔ paid gift presentation persists across actual TCP reconnect and stays outside legacy/gameplay frames (1827.2122ms)
✔ social reactions roundtrip without accepting gameplay or authority fields (1.4469ms)
✔ table gifts parse only whitelisted drinks, target seats and receipt UUIDs (0.2812ms)
✔ trusted social roster bridge disables gifts without a secret or on failed synchronization (19.0524ms)
✔ venue keys accept only the catalog and venue chunks (0.6855ms)
✔ venue files are served from R2 with cache headers (580.9801ms)
✔ missing, foreign, unsafe and write requests are refused (368.7945ms)
✔ without the R2 binding venues are simply unavailable (0.4523ms)
ℹ tests 189
ℹ suites 0
ℹ pass 189
ℹ fail 0
ℹ cancelled 0
ℹ skipped 0
ℹ todo 0
ℹ duration_ms 188606.4226
```

Standart `npm test`-in son icrasının sonu da şəffaflıq üçün saxlanılır; bu icra green sayılmır:

```text
ℹ tests 189
ℹ suites 0
ℹ pass 188
ℹ fail 1
ℹ cancelled 0
ℹ skipped 0
ℹ todo 0
ℹ duration_ms 163446.9358

✖ paid gift presentation persists across actual TCP reconnect and stays outside legacy/gameplay frames
  Error: social WebSocket condition timed out
  at test/social-gifts.test.ts:121
```

Kod rəyi: ayrıca read-only reviewer A1–A3-ü yoxladı; Guard finish xətası düzəldildikdən sonra təkrar rəydə açıq bloklayıcı tapıntı qalmadı. A4 yoxlanmayıb və dəyişdirilməyib.

## Açıq qalan məqamlar

- A1–A3 üçün açıq implementasiya sualı yoxdur. Bütün 189 test düzgün serial rejimdə keçir. Standart paralel `npm test`-in qeyri-sabit sosial timing testləri ayrıca test-harness işi kimi qalır; buna görə standart npm əmrinin son icrası üçün tam green iddiası edilmir. Npm script-i dəyişdirilməyib.
- Yeddi günlük son fallback-in sonrakı bərpası logların toplanmasından asılıdır. `wrangler.jsonc`-də mövcud `observability.enabled=false` dəyişdirilməyib; release zamanı bu event üçün log toplama/saxlama qərarı lazımdır.
- RPC nəticələri lokal ölçüdür; production ölçüsü və optimizasiyanın tətbiqi ayrıca mərhələdir.
- A4 istifadəçinin göstərişinə əsasən başlanmayıb.

## Sonrakı düzəliş (Claude, main qərarı)
- `wrangler.jsonc`: `ROOM_LIST_LIMIT` "20"-dən "2"-yə endirildi. Play-dəki client-lər (`DominoOnlineTransport.cpp:24`) 2-dən çox sətri rədd edir. Kodda default 20 olaraq qalır. Client G11-də 20-yə qaldırılıb yayımlanandan sonra server dəyəri 20 edilə bilər.

## A1–A3 review düzəlişləri

Supervisor-un `REVIEW_CODEX.md` faylındakı iki düzəlişi tətbiq edildi. Bu bölmə yuxarıdakı default 20 və köhnə shim yolu barədə qeydləri yeniləyir.

- `src/worker.ts`: `ROOM_LIST_LIMIT` default-u 20-dən **2**-yə endirildi. Buraxılmış client-lərin 2-dən çox otaq sətrini rədd etməsi barədə xəbərdarlıq `Source/Dominonline/DominoOnlineTransport.cpp:24` istinadı ilə bərpa edildi. `wrangler.jsonc` daxilində mövcud `ROOM_LIST_LIMIT: "2"` və `PILOT_MAX_ACTIVE_MATCHES: "1"` saxlanıldı.
- `test/pilot.test.ts`: mövcud default/fallback gözləntiləri 2-yə uyğunlaşdırıldı; konfiqurasiya edilmiş 2, 3 və 21 limitləri qorundu. Env olmadıqda üç joinable otaqdan yalnız ikisinin qaytarıldığını yoxlayan ayrıca regressiya testi əlavə edildi. Boş, sıfır, mənfi, kəsr və yanlış env dəyərləri də 2-yə qayıdır.
- `.test-run-output.txt` və `.test-run-output-2.txt` silindi. `.test-os-shim.cjs` məzmunu dəyişmədən `.verification/.test-os-shim.cjs` yoluna köçürüldü; `.verification/serial-os-shim.cjs` daxilində require yolu `./.test-os-shim.cjs` oldu. Serial shim-in yeni yoldan yüklənməsi ayrıca yoxlandı.
- **C9:** kod və `.gitignore` dəyişikliyi edilmədi. `.verification/` artıq `Backend/CloudflareMultiplayerPoC/.gitignore:2` daxilindədir; `git check-ignore -v` hər iki shim üçün həmin qaydanı təsdiqlədi.

Yoxlama:

- RED: yeni regressiya testi düzəlişdən əvvəl `3 !== 2`, mövcud default testi isə `20 !== 2` xətası verdi. Düzəlişdən sonra otaq siyahısı üzrə hər üç test keçdi; son test redaktəsindən sonra da təkrar yoxlandı.
- `npm.cmd run check` → exit **0** (`tsc --noEmit`).
- Standart `npm.cmd test` → exit **0**, **190 pass, 0 fail**, təxminən 48.1 saniyə. Sandbox-un məlum `os.userInfo` problemi üçün yalnız test prosesinə `$env:NODE_OPTIONS = '--require=./.verification/.test-os-shim.cjs'` verildi; npm script-i və standart paralellik dəyişdirilmədi. Tam çıxış: `.verification/a1-a3-review-npm-test.txt`.
- Pretest çıxışında `'vswhere.exe' is not recognized` xəbərdarlığı var; native runner kompilyasiyası tamamlandı və native diferensial testlər də keçdi.
- `git diff --check` dəyişən kod və test fayllarında whitespace xətası göstərmədi.

Bu düzəlişlərdə yalnız backend daxilindəki fayllar və tələb olunan bu hesabat dəyişdirildi. `Source/` dəyişdirilmədi. Commit, push və deploy edilmədi. **A4-ə başlanmadı.**

## A4

A4 (Mərhələ B) tamamlandı. A1–A3 supervisor tərəfindən qəbul edilmiş vəziyyətdə saxlanıldı. Kod/test dəyişiklikləri yalnız `Backend/CloudflareMultiplayerPoC/` daxilindədir; bu hesabat istifadəçinin tələb etdiyi istisnadır. `supabase/` və `Source/` dəyişdirilmədi. Commit, push və deploy edilmədi. C5–C9-a başlanmadı.

### Davranış

- `POST /rest/v1/rpc/verify_table_props` public wrapper-i `{ p_user, p_keys }` ilə çağırılır. Mövcud `sanitizeTableProps` slot/açar yoxlaması və `ResultForwarder`/`SocialRoster` tərəfindən istifadə edilən `serviceHeaders` təkrar istifadə edilir. Yalnız tələb olunan, sahib olunan açarlar öz slotlarında qalır; sahib olunmayan slotlar boşalır, əməliyyat rədd edilmir. Bu, həm HTTP `/action`, həm də WebSocket `set_table_props` üçün ortaq `mutate` yolundadır. Supabase yoxlaması uğursuz olarsa slotlar boşalır və assignment normal qəbul edilir. Boş seçim üçün RPC lazım deyil.
- Yoxlama state transaction-ından əvvəl aparılır. Sonra transaction auth, sessiya, üzvlük və matçın aktivliyini yenidən yoxlayır. İstifadəçi üzrə assignment sıra nömrəsi gecikmiş yoxlamanın daha yeni seçimi, o cümlədən bütün slotların təmizlənməsini geri çevirməsinə mane olur. Gameplay version/deadline və receipt budget dəyişmir.
- `POST /rest/v1/rpc/verify_table_gift` public wrapper-i `{ p_sender, p_event, p_item_key }` ilə çağırılır. Yalnız JSON boolean `true` yeni gift-in saxlanmasına və yayımına icazə verir. `false`, yanlış cavab tipi, HTTP xətası, JSON parse xətası, şəbəkə xətası və timeout zamanı gift nə yayımlanır, nə də uğurlu kimi təsdiqlənir. Snapshot və gameplay işləməyə davam edir.
- Hər iki RPC-də 3 saniyəlik abort var; konfiqurasiya/secret yoxdursa və ya URL HTTPS deyilsə yoxlama fail closed olur. JWT service key üçün `apikey` + Bearer, `sb_secret_...` üçün yalnız `apikey` mövcud helper vasitəsilə göndərilir.
- Yalnız müsbət gift nəticəsi DO yaddaşında `[sender, eventId, itemKey]` üzrə keşlənir, maksimum 256 qeyd. `false`/xəta keşlənmir. Restart/hibernation-dan sonra yenidən yoxlanılır. Köhnə lokal `social_gift_events` sətri özlüyündə ödəniş sübutu sayılmır. Təsdiqlənmiş təkrar receipt yalnız göndərənə ACK echo verir; müşahidəçilərə bubble təkrarlanmır. RPC-dən sonra sessiya, pilot və matç vəziyyəti yenidən yoxlanılır.
- `20261122120200_table_cosmetic_verification.sql`, O3 müqaviləsi və `20261122130300_gift_gate_online_only.sql` oxundu. Beş tamamlanmış online matç gift gate-i Supabase tərəfinin məsuliyyəti olaraq qalır; Worker paid receipt-i yoxlayır.

### Dəyişən fayllar

Backend qovluğuna nəzərən:

- `src/match/TableCosmeticVerification.ts` — public RPC çağırışları, service header, deadline və fail-closed cavab yoxlaması.
- `src/match/MatchDurableObject.ts` — hər iki assignment girişində ownership yoxlaması, gift yayımından əvvəl receipt yoxlaması, müsbət cache və yarış qoruması.
- `test/table-cosmetic-verification.test.ts` — real Miniflare/SQLite və TCP WebSocket üzərində owned/unowned prop, HTTP və WebSocket assignment, Supabase prop xətası, gecikmiş assignment/clear yarışı, təsdiqsiz/yanlış tipli/xətalı gift, təsdiqlənmiş gift/retry və timeout zamanı snapshot işləməsi.
- `test/table-cosmetic-rpc.test.ts` — public RPC yol/body/header müqaviləsi, iki service key formatı, olmayan konfiqurasiya, etibarsız URL, strict boolean, yanlış JSON/tip, şəbəkə/HTTP xətası, hər iki RPC üçün real abort deadline testi.
- `test/reliability.test.ts` — mövcud prop reconnect testinə ownership RPC fixture-i əlavə edildi.
- `test/social-gifts.test.ts` — mövcud paid gift reconnect testinə təsdiqlənmiş receipt RPC fixture-i əlavə edildi.

Hesabat: `Docs/Audit-2026-11-22/RESULT_CODEX_BACKEND.md` faylına yalnız bu bölmə əlavə edildi. Lokal yoxlama logları ignore edilmiş backend `.verification/` qovluğundadır.

### Test nəticəsi

Əsas inteqrasiya testləri implementasiyadan əvvəl sahib olunmayan prop-un saxlandığını və təsdiqsiz gift-in yayımlandığını göstərdi (`.verification/a4-red.txt`). Kod baxışında tapılan gecikmiş assignment yarışı da ayrıca RED göstərdi (`.verification/a4-race-red.txt`); düzəlişdən sonra tam suite-də keçir. Son read-only kod baxışında açıq material tapıntı qalmadı.

`npm.cmd run check` — exit **0** (`.verification/a4-check.txt`):

```text
> check
> tsc --noEmit
```

Standart `npm.cmd test` — exit **0**, **203 pass, 0 fail**, təxminən **47.5 saniyə**. Windows sandbox-un məlum `os.userInfo` problemi üçün mövcud test shim-i yükləndi; npm script-i və standart paralellik dəyişdirilmədi:

```powershell
$env:NODE_OPTIONS = '--require=./.verification/.test-os-shim.cjs'
npm.cmd test
```

Son çıxış (`.verification/a4-npm-test.txt`):

```text
ℹ tests 203
ℹ suites 0
ℹ pass 203
ℹ fail 0
ℹ cancelled 0
ℹ skipped 0
ℹ todo 0
ℹ duration_ms 47531.3147
TEST_EXIT=0
```

Pretest zamanı əvvəlki icrada da olan `'vswhere.exe' is not recognized` xəbərdarlığı çıxdı; native runner kompilyasiyası və native diferensial testlər uğurla tamamlandı. `git diff --check` dəyişən backend fayllarında whitespace xətası göstərmədi.

### Açıq suallar və tətbiq şərti

- A4 implementasiyası üzrə bloklayan açıq sual yoxdur.
- Verilən məlumata görə RPC miqrasiyası hələ hosted DB-yə tətbiq edilməyib. Canlı istifadədən əvvəl public wrapper-lər və service-role icazələri həmin mühitdə hazır olmalıdır; bu icrada DB push və canlı RPC yoxlaması edilmədi. RPC olmayan mühitdə gift yayımlanmayacaq, prop slotları boş qalacaq, oyun işləyəcək.
- Gift RPC müqaviləsi yalnız göndərən + receipt + item uyğunluğunu təsdiqləyir; match və target seat arqumenti yoxdur. Worker verilmiş müqaviləni olduğu kimi tətbiq edir.

## Wave 2 — C5

### İddianın yoxlanması və dəyişiklik

Audit iddiası təsdiqləndi: `MatchDurableObject.webSocketMessage` adi gameplay, snapshot və ping üçün əvvəl `lease_check`, sonra `gameplay` çağırırdı. Sosial mesajlar yalnız `lease_check` edirdi. A3 bölməsindəki birləşdirilmiş admission təklifi tətbiq edildi.

- `src/pilot/PilotGuard.ts`: yeni daxili `admit_gameplay` əməliyyatı mövcud sinxron SQL transaction daxilində canlı lease-i yoxlayır, inactivity deadline-ını yeniləyir və mövcud 120/dəqiqə + 8/saniyə gameplay limitlərini tətbiq edir. Ortaq `checkLease` həm yeni əməliyyatda, həm də `lease_check` yolunda işləyir. Lease tapılmırsa, fərqlidirsə, disconnect edilibsə və ya vaxtı bitibsə `session_superseded` qaytarılır. Lease yoxlaması budget-dən əvvəldir; köhnə sessiya 429 altında da 403 alır, budget və activity-ni yeniləmir. Etibarlı lease ilə 429 zamanı əvvəlki iki çağırışdakı kimi inactivity touch saxlanılır.
- `src/match/MatchDurableObject.ts`: adi WebSocket mesajları bir `admit_gameplay` çağırır. `social_hello`, `social` və parse olunmayan JSON əvvəlki kimi lease-only yoxlamadan keçir; onların gameplay budget davranışı saxlanılır. Admission-dan sonra lokal sessiya, auth expiry və allowlist təkrar yoxlanılır. HTTP `/action` mövcud `gameplay` əməliyyatını istifadə edir.
- Lease keşi yoxdur: hər mesaj Guard-dakı cari lease ilə yoxlanılır. Eyni vaxtda alınan yeni lease-dən sonrakı ilk köhnə mesaj TTL gözləmədən bloklanır. Testdə yalnız Guard lease-i dəyişdirilir, Match sessiyası/socket-i saxlanılır; köhnə socket-in növbəti ping-i `session_superseded` alır və pong almır.
- `test/pilot.test.ts`: üç regressiya testi və mövcud A3 ölçmə testində birləşdirilmiş yolun müqayisəsi. `test/phase3-worker.ts`: yalnız test fixture-ində, tələb üzrə aktivləşən admission trace; real Guard çağırış sayını yoxlamaq üçündür, production qrafına daxil deyil.

### Əvvəl/sonra ölçüləri

Mövcud A3 ölçməsi saxlanıldı: hər variant üçün 4 isinmə nümunəsi + 32 ardıcıl nümunə, cavab JSON-u da oxunur. Ölçü lokal Node harness → Miniflare/workerd Guard roundtrip və SQL xərcidir; production və sırf Match DO → Guard gecikməsi deyil.

- A3 tarixi nəticəsi: `lease_check` p50 **6.153 ms**, p95 **7.757 ms**; `gameplay` p50 **6.601 ms**, p95 **7.853 ms**; cütlük p50 **12.793 ms**, p95 **16.197 ms**.
- Bu icrada dəyişiklikdən əvvəl: `lease_check` p50 **4.870 ms**, p95 **6.148 ms**; `gameplay` p50 **5.004 ms**, p95 **6.078 ms**; cütlük p50 **9.951 ms**, p95 **12.017 ms**. Log: `.verification/c5-rpc-before.txt`.
- Dəyişiklikdən sonra eyni test icrasında köhnə cütlük p50 **9.909 ms**, p95 **14.224 ms**; `admit_gameplay` p50 **4.870 ms**, p95 **6.257 ms**. Eyni icrada p50 təxminən **50.9%**, p95 **56.0%** azdır. Log: `.verification/c5-rpc-after.txt`.
- Adi WebSocket mesajı üçün admission RPC sayı **2 → 1** (**50% azalma**); sosial mesajlar **1 → 1**. Real WebSocket ping/snapshot testi bu sayı test fixture trace-i ilə yoxlayır. Latency rəqəmləri üçün sərt test həddi qoyulmayıb.

`npm.cmd run load` həm əvvəl, həm sonra standart **1 matç / 4 sintetik client** ilə, ayrıca təmiz lokal state qovluqları üzərində işlədi. Hər iki işləyən icra **exit 0**: 1 yaradılmış matç, 3 join, 5 uğurlu WebSocket bağlantısı, 33 HTTP sorğusu, 13 qəbul edilmiş əməliyyat, 1 duplicate, 1 stale rəddi, 1 illegal rəddi, 1 reconnect, 4 private snapshot yoxlaması, **0 xəta / 0 privacy failure**.

- Əvvəl: wall **5069.7 ms**; action p50/p95 **146.98 / 762.86 ms**; move p50/p95 **140.26 / 140.26 ms**; WebSocket connect p50/p95 **659.76 / 660.74 ms**; reconnect **249.10 ms**; propagation p50/p95 **136.62 / 136.62 ms**. Log: `.verification/c5-load-before-retry.txt`.
- Sonra: wall **4788.7 ms**; action p50/p95 **144.65 / 589.44 ms**; move p50/p95 **165.00 / 165.00 ms**; WebSocket connect p50/p95 **617.83 / 619.23 ms**; reconnect **245.56 ms**; propagation p50/p95 **161.95 / 161.95 ms**. Log: `.verification/c5-load-after.txt`.

Load harness gameplay əməliyyatlarını əsasən HTTP `/action` ilə edir; həmin yol C5-də dəyişməyib. Bir matçlıq nəticə correctness smoke ölçüsüdür, bu latency fərqləri C5 üçün səbəb-nəticə və ya production throughput sübutu sayılmır. WebSocket admission qazancını ayrıca RPC müqayisəsi və çağırış sayı testi göstərir.

### Lokal mühit və təkrarlama

İlk `npm.cmd run load:dev` sandbox xaricindəki `%APPDATA%/xdg.config/.wrangler/` daxilində log/registry yaratmaq üçün `EPERM` aldı. Ardınca ilk `npm.cmd run load` server olmadığı üçün **exit 1**, `setup_failed=1`, yaradılmış matç **0**, latency-lər `null` qaytardı. Bu nəticə uğurlu baseline sayılmır. Loglar: `.verification/c5-load-server-before.txt`, `.verification/c5-load-before.txt`.

Wrangler konfiqurasiya yolu backend daxilinə yönəldildikdən sonra load testi işləyir; fallback ilə kifayətlənməyə ehtiyac qalmadı. Mövcud `os.userInfo` sandbox problemi üçün əvvəlki test shim-i yalnız proses env-i ilə yükləndi. Npm script-ləri, production konfiqurasiyası və paketlər dəyişdirilmədi:

```powershell
$env:NODE_OPTIONS = '--require=./.verification/.test-os-shim.cjs'
$env:XDG_CONFIG_HOME = (Join-Path (Get-Location) '.verification/c5-wrangler-config')
$env:WRANGLER_SEND_METRICS = 'false'
$env:DOMINONLINE_TEST_OUTPUT = (Join-Path (Get-Location) '.verification/<new-run-directory>')
npm.cmd run load:dev
# Ayrı terminalda, backend qovluğunda eyni NODE_OPTIONS ilə:
npm.cmd run load
```

Hər load icrasından sonra lokal server dayandırıldı. İşləyən server logları `.verification/c5-load-server-before-retry.txt` və `.verification/c5-load-server-after.txt` daxilindədir.

### Testlər

- RED: yeni iki Guard testi implementasiya olmadan `400 !== 200`, WebSocket testi isə `[lease_check, gameplay, lease_check, gameplay]` əvəzinə `[admit_gameplay, admit_gameplay]` gözləntisi ilə fail oldu (`.verification/c5-red.txt`).
- GREEN: üç yeni test keçir (`.verification/c5-green.txt`). Etibarlı/olmayan/vaxtı bitmiş/disconnect edilmiş lease, yeni lease-dən dərhal sonra köhnənin rəddi, rate-limit altında lease yoxlamasının üstünlüyü, inactivity touch, reconnect boyunca 120/dəqiqə və 8/saniyə limitləri, window reset, sosial və malformed JSON budget davranışı yoxlanılır.
- `npm.cmd run check` — **exit 0**, `tsc --noEmit` (`.verification/c5-check.txt`).
- Standart `npm.cmd test` — **exit 0**, **206 pass, 0 fail**, **50.949 saniyə** (`.verification/c5-npm-test.txt`). Mövcud OS shim-i preload edildi; npm script-i və standart paralellik dəyişdirilmədi. Pretest-də əvvəlki icralarda da olan `'vswhere.exe' is not recognized` xəbərdarlığı var; native kompilyasiya və diferensial testlər keçdi.
- `git diff --check` C5-in toxunduğu backend fayllarında whitespace xətası göstərmədi.
- Ayrı read-only C5 kod rəyində açıq Critical/Important/Minor tapıntı yoxdur; A1–A4 həmin rəyin əhatəsinə daxil edilməyib.

### Açıq suallar və əhatə

- C5 implementasiyası üzrə bloklayan açıq sual yoxdur. Production regionlararası gecikmə və böyük paralel yük bu lokal nəticələrdən müəyyən edilmir; canlı ölçmə ayrıca tələb edir. Bu işdə deploy edilmədi.
- Kod/test dəyişiklikləri yalnız `Backend/CloudflareMultiplayerPoC/` daxilindədir; bu hesabat istifadəçinin istədiyi istisnadır. Mövcud A1–A4 və digər işlər saxlanıldı. Commit, push və deploy edilmədi. **C6-ya başlanmadı.**

## Wave 2 — C6

### İddianın yoxlanması və dəyişiklik

Audit iddiası təsdiqləndi: `tools/split_venue_paks.ps1` hər venue faylı üçün yalnız `sha1` yaradırdı, `tools/upload_venue_paks.ps1` isə ölçü və SHA-1 yoxlaması edirdi. `src/venues/VenueContent.ts` manifesti yaratmır və parse etmir; R2 obyektinin body-sini olduğu kimi ötürür. Buna görə Worker məntiqini dəyişmək lazım olmadı.

- `tools/split_venue_paks.ps1`: `venues[].files[]` daxilində hər `.pak`, `.utoc` və `.ucas` faylı üçün mövcud `sha1` saxlanıldı, `sha256` əlavə edildi. SHA-256 həmin çıxış faylının baytlarından `Get-FileHash -Algorithm SHA256` ilə hesablanır və `ToLowerInvariant()` ilə lowercase hex yazılır. Sahə adı G3 müqaviləsinə uyğun dəqiq `sha256`-dır; manifestin qalan strukturu dəyişməyib.
- `tools/upload_venue_paks.ps1`: əvvəlki ölçü və SHA-1 yoxlamaları saxlanıldı. Upload planı və R2 çağırışlarından əvvəl `sha256`-nın string və dəqiq 64 lowercase hex simvol (`\A[0-9a-f]{64}\z`, case-sensitive) olması, sonra isə lokal faylın real SHA-256 dəyərinə bərabərliyi yoxlanılır. Sahə yoxdursa, format yanlışdırsa və ya hash fərqlidirsə skript dayanır. Köhnə SHA-1-only lokal manifesti gələcəkdə bu uploader ilə yükləmək üçün əvvəlcə split skripti ilə yenidən generasiya etmək lazımdır.
- `test/venue-content.test.ts`: Windows və Android_ASTC üçün yeni manifestin hər iki digest sahəsi ilə bayt-bayt ötürülməsi, `.pak/.utoc/.ucas` download-larının məlum `abc` SHA-1/SHA-256 vektorlarına uyğunluğu, manifest HEAD ölçüsü/ETag/body davranışı və köhnə SHA-1-only manifestin oxunması yoxlanılır. Miniflare yalnız lokal R2 fixture-i istifadə edir.

### Yoxlama

- Dəyişiklikdən əvvəl yeni Worker xarakterizasiya testləri ilə venue suite: **7 pass, 0 fail**, exit **0** (`Backend/CloudflareMultiplayerPoC/.verification/c6-venue-before.txt`). Bu, Workerin artıq sahələri dəyişmədən ötürdüyünü təsdiqləyir; RED → GREEN iddiası edilmir. Skriptlərin davranış testi istifadəçinin parse-only məhdudiyyətinə görə işlədilməyib.
- `npm.cmd run check`: `tsc --noEmit`, exit **0** (`.verification/c6-check.txt`, backend qovluğuna nəzərən).
- Standart `npm.cmd test`: exit **0**, **209 pass, 0 fail**, təxminən **50.869 saniyə** (`.verification/c6-npm-test.txt`). Əvvəlki sandbox `os.userInfo` problemi üçün yalnız proses env-ində `$env:NODE_OPTIONS='--require=./.verification/.test-os-shim.cjs'` istifadə edildi; npm script-ləri və standart paralellik dəyişdirilmədi. Pretest-də əvvəlki icralardakı `'vswhere.exe' is not recognized` xəbərdarlığı yenə var, native build və diferensial testlər keçdi. Venue üzrə bütün 7 test tam suite daxilində də keçdi.
- Hər iki dəyişən venue skripti yalnız `[System.Management.Automation.Language.Parser]::ParseFile(...)` ilə yoxlandı: **0 parse xətası**, exit **0**. Split və upload skriptlərinin heç biri icra edilmədi, dry-run da işlədilmədi.
- `git diff --check` dəyişən üç kod/test faylında whitespace xətası göstərmədi; Git yalnız LF → CRLF xəbərdarlığı verdi.

### Əhatə

Bu icrada yalnız iki icazəli venue skripti, backend venue testi və bu hesabat dəyişdirildi. `ArtSource/`, `Source/`, `Config/`, `Content/` və `supabase/` dəyişdirilmədi. Mövcud işlər saxlanıldı. R2-yə real yükləmə, commit, push və deploy edilmədi. **C7-yə başlanmadı.**

## Wave 2 — C7

### İddianın yoxlanması və qərar

**Audit iddiası doğrudur, lakin native/client uyğunluğu şərtinə görə C7 implementasiyası atlandı. Production kodu və mövcud testlər dəyişdirilmədi.**

- `src/match/MatchEngine.ts:443–486`: `onDeadline` qanuni daş/tərəf variantlarını, məcburi açılışı və `allowedByTieGate` filtrini tətbiq edir, sonra `opts[random(opts.length)]` seçir. Default `secureRandom` (`src/match/DominoRules.ts`) `crypto.getRandomValues` istifadə edir.
- `src/match/MatchDurableObject.ts:1250–1274`: disconnect/error ayrıca daş seçmir; bağlantını azad edib alarmı planlaşdırır. Deadline çatanda `alarm()` transaction daxilində `onDeadline(current, now)` çağırır (`:1344`). Bütün matç üçün inactivity watchdog əvvəl işə düşərsə, avtomatik gediş əvəzinə matç abandoned olur.
- Native müqayisə harness-i `test/native/runner.cpp` vasitəsilə mövcud Unreal `FDominoAutoMoveRules::Execute` qaydasını işlədir; seçim native tərəfdə də `RandomStream.RandHelper(Options.Num())` ilə edilir. `test/native/CoreMinimal.h` test üçün məcburi seçim lentini verir; bu, production PRNG-lərinin bit-bərabərliyi iddiası deyil.

Uyğunsuzluq mövcud `PASS, wrong turn, ownership, mandatory opening and timeout fixtures` testinin fixture-i ilə, kodu dəyişmədən təkrarlandı:

- Board `[1|1]`, aktiv əl `[1|2, 1|3]`, digər əllər `[2|3]`, `[3|4]`, `[4|5]`; `choice=1`.
- Hazırkı native və server hər ikisi `1|2` (3 xal), sağ tərəf seçir; uclar `[1,2]` olur.
- Ən böyük xallı uyğun daş qaydası mütləq `1|3` (4 xal) seçməlidir. Solda uclar `[3,1]`, sağda `[1,3]` olur; heç biri native nəticəyə bərabər deyil. Əldə double və xal bərabərliyi olmadığı üçün double üstünlüyü və deterministik tie-break bu ziddiyyəti aradan qaldırmır.
- Lokal probe bütün `choice=0,1,2,3` hallarında mövcud server/native nəticələrinin uyğunluğunu və ən böyük xallı seçimin `choice=1` nəticəsindən fərqini assertion-larla təsdiqlədi, exit **0**. Təkrarlama: backend daxilində `node --import tsx .verification/c7-selection-probe.ts`; çıxış `.verification/c7-selection-probe.txt`.

İstifadəçinin “Server seçimi client ilə uyğunsuz olarsa, dəyişikliyi etmə” göstərişinə əsasən server seçimi saxlanıldı. Gələcək tətbiq üçün client-in `DominoAutoMoveRules` timeout seçimi də eyni xal/double/tie-break qaydasına uyğunlaşdırılmalı, sonra native diferensial testlərlə birlikdə yoxlanmalıdır. Bu icrada client dəyişdirilmədi və mövcud test gözləntiləri zəiflədilmədi.

Server-authority və hidden-hand mexanizmləri dəyişdirilmədi: gediş DO alarmı daxilində hesablanır; public patch `publicState`-dən hazırlanır, əllər üçün yalnız saylar çıxır; `privateState` yalnız sorğu edən oyunçunun əlini verir.

### Yoxlama

`verification-before-completion` qaydasına uyğun təzə yoxlamalar aparıldı. Windows sandbox-un məlum `os.userInfo` problemi üçün yalnız test prosesinə mövcud shim verildi; npm script-ləri və standart paralellik dəyişdirilmədi:

```powershell
$env:NODE_OPTIONS='--require=./.verification/.test-os-shim.cjs'
npm.cmd run check
npm.cmd test
```

- `npm.cmd run check`: `tsc --noEmit`, **exit 0** (`.verification/c7-check.txt`).
- Standart `npm.cmd test`: **exit 0**, **209 pass, 0 fail**, təxminən **50.443 saniyə** (`.verification/c7-npm-test.txt`). Pretest native runner-i yenidən build etdi. Əvvəlki icralardakı `'vswhere.exe' is not recognized` xəbərdarlığı yenə var; build və native testlər keçdi.
- `regression: Unreal timeout selection filters forbidden tie-locks to match Cloudflare` və bütün digər diferensial testlər dəyişdirilmədən keçdi.

Tam suite çıxışının sonu:

```text
ℹ tests 209
ℹ suites 0
ℹ pass 209
ℹ fail 0
ℹ cancelled 0
ℹ skipped 0
ℹ todo 0
ℹ duration_ms 50443.2634
TEST_EXIT=0
```

Bu icrada yalnız tələb olunan hesabat bölməsi və backend-in ignore edilmiş `.verification/` qovluğunda lokal probe/log/build artefaktları yazıldı. Mövcud işlər saxlanıldı. `Source/` dəyişdirilmədi. Commit, push və deploy edilmədi. **C8-ə başlanmadı.**


## Wave 2 — C8

### Dəyişikliklər və iddianın yoxlanması

İddia təsdiqləndi: `Web/firebase.json` daxilində HSTS/CSP yox idi; 10 ictimai HTML səhifəsinin Supabase importunda və ana səhifənin Three.js importunda SRI/crossorigin yox idi. İlkin stdin yoxlaması 13 çatışmazlıq göstərdi (2 header + 11 import), exit 1.

- `Web/firebase.json`: bütün yollar üçün `Strict-Transport-Security: max-age=31536000; includeSubDomains` və sərt əsas CSP əlavə edildi. `base-uri`, `object-src`, `frame-ancestors`, HTML script atributları və worker-lər bağlıdır. Mövcud security/cache header-ləri, `cleanUrls` və `trailingSlash` saxlanıldı.
- Hər HTML səhifəsinin öz CSP qaydası əsas qaydadan sonra gəlir. Qaydalar `/`, `/index`, `/index.html`, qovluq yollarını və slash/index variantlarını əhatə edir; naməlum yollar əsas sərt siyasətdə qalır. Connect mənbələri yalnız konkret `https://cgrwidizrbruqaturueb.supabase.co` və uyğun `wss://cgrwidizrbruqaturueb.supabase.co` ünvanlarıdır; Supabase wildcard yoxdur.
- 10 ictimai HTML faylında Supabase importu `https://cdn.jsdelivr.net/npm/@supabase/supabase-js@2.45.4/dist/umd/supabase.js` oldu. İstifadəçinin verdiyi `integrity="sha256-hZaWX+kY5lZgChtWjToWj1wNPSKmAIhrtvRKZVXbAec="` və `crossorigin="anonymous"` əlavə edildi. CDN-in avtomatik minify etdiyi `.min.js` istifadə edilmir. Bu SRI stdin-dəki brauzerdə yoxlanılmış dəyərdir; bu sessiyada şəbəkədən yenidən hesablanmayıb.
- Three.js-in mövcud `r128` dəqiq versiya pini saxlanıldı, `crossorigin="anonymous"` əlavə edildi. cdnjs yalnız ana səhifənin script mənbələrindədir.

### Səhifələr üzrə CSP güzəştləri

Heç bir səhifənin `script-src`-ində `unsafe-inline` və ya `unsafe-eval` yoxdur. Inline skriptlər səhifəyə aid SHA-256 hash-ləri ilə icazələndirilib. HTML-də CRLF → LF normallaşması nəzərə alınıb; inline məzmun dəyişərsə, uyğun CSP hash-i də yenilənməlidir.

- `/`: xəbərləri göstərən inline skript və 3D səhifənin style bloku hash-lə icazəlidir; Three.js üçün cdnjs lazımdır. Style atributları bağlıdır. Canvas ölçüsünün CSSOM ilə dəyişməsi üçün `unsafe-inline` açılmayıb.
- `/account-deletion/`: hesab silmə skripti və style bloku hash-lə; `margin:0` və `color:var(--gold)` atributları dəqiq hash + `style-src-attr 'unsafe-hashes'` ilə icazəlidir.
- `/faq/`: FAQ/əlaqə skripti hash-lə; konteyner eni və siyahının üst boşluğu atributları hash-lə icazəlidir.
- `/leaderboard/`: reytinq/tab skripti hash-lə; en və panel padding atributları hash-lə icazəlidir.
- `/news/`: xəbər skripti hash-lə; en, üst boşluq və skriptin yaratdığı `white-space:pre-line` atributları hash-lə icazəlidir.
- `/privacy/`: style bloku və ayırıcı xəttin sabit style atributu hash-lə icazəlidir; inline skript yoxdur.
- `/profile/`: profil skripti və `margin-top:16px` atributu hash-lə icazəlidir. XP zolağının `.style.width` CSSOM yenilənməsi saxlanılıb; bunun üçün `unsafe-inline` tələb olunmur.
- `/reset-password/`: parol yeniləmə skripti hash-lə icazəlidir; style atributları bağlıdır.
- `/terms/`: konteynerin sabit en atributu hash-lə icazəlidir; inline skript yoxdur.
- `/login/`: giriş/qeydiyyat skripti hash-lə icazəlidir. Google Identity Services üçün script mənbəyi dəqiq `https://accounts.google.com/gsi/client`, connect/frame mənbəyi `https://accounts.google.com/gsi/`, stylesheet mənbəyi `https://accounts.google.com/gsi/style`-dır. Yalnız bu səhifədə `style-src` və `style-src-attr` üçün `unsafe-inline` saxlanılıb: Google düyməsinin üçüncü tərəf skripti tərəfindən yaradılan üslublarını dəyişməz hash-lə pinləmədən görünüşün işləməsini qorumaq üçündür. Bu güzəşt JavaScript-ə aid deyil. GIS versiyalı CDN paketi deyil; Google aktual endpoint-dən yükləməyi tələb edir, self-hosting/offline nüsxəni dəstəkləmir. Dinamik endpoint-ə saxta versiya/SRI əlavə edilməyib.
- `/admin/`: tələb olunan dəqiq `script-src 'self' https://cdn.jsdelivr.net` və konkret Supabase connect mənbələri var. `style-src 'self'` qalır. Mövcud `admin.js` rəy şablonunun yaratdığı `white-space:pre-line` atributuna dəqiq hash verilib. Admin faylları dəyişdirilməyib.

Firebase qaydaların ardıcıllığı və HSTS-in default `*.web.app` subdomenlərində platforma tərəfindən əvəzlənməsi: [Firebase Hosting konfiqurasiyası](https://firebase.google.com/docs/hosting/full-config#headers). Google mənbələri və dinamik client endpoint məhdudiyyəti: [Google Identity Services setup](https://developers.google.com/identity/gsi/web/guides/get-google-api-clientid).

### Açıq SRI qeydi

**SRI hash lazımdır:** `Web/index.html` → `https://cdnjs.cloudflare.com/ajax/libs/three.js/r128/three.min.js`.

Həm Three.js, həm Supabase faylını Python `urllib.request.urlopen(..., timeout=20)` ilə endirmək cəhdi sandbox şəbəkəsi tərəfindən `WinError 10013` ilə bloklandı. Three.js məzmunu əldə edilmədiyi üçün hash hesablanmadı və integrity uydurulmadı. Dəqiq versiya və anonymous CORS var; real fayl məzmunundan SRI hesablanıb əlavə edilməlidir. Bu, C8-də qalan açıq SRI bəndidir.

### Yoxlama və sərhədlər

- Yeni fayl yaratmadan stdin ilə Python yoxlaması: **1203 assertion keçdi, exit 0**. 11 HTML səhifəsi (admin yalnız oxuma), 65 URL variantı, 8 inline skript, 3 style bloku və 13 statik style atributu yoxlandı. Hash-lər HTML parser-in gördüyü məzmundan yenidən hesablandı. Dəyişdirilmiş script məzmununun icazəsiz qalması, naməlum yolların sərt siyasəti, Google/cdnjs mənbələrinin səhifə sərhədləri, Supabase pini/SRI/CORS, dinamik şablonların sabit style atributları və admin script mənbələri təsdiqləndi.
- Node `vm.Script` ilə bütün inline JavaScript bloklarının sintaksisi: **PASS, exit 0**; auth/RPC çağırışları icra edilmədi.
- JSON Python `json.loads` və PowerShell `Get-Content -Raw | ConvertFrom-Json` ilə parse edildi: **PASS**, 14 header qaydası.
- `git diff --check --` bu icranın 11 Web faylında: **exit 0**, whitespace xətası yoxdur; adi LF → CRLF xəbərdarlıqları var.
- Başlanğıc/son SHA-256 snapshot-u: yalnız `Web/firebase.json` və 10 ictimai HTML dəyişib. Bütün `Web/admin/`, `Web/assets/` və digər Web faylları bayt-bayt eynidir. Əvvəlcədən olan admin və digər agent dəyişiklikləri saxlanılıb.
- Canlı Firebase response header-ləri, real brauzerdə Google girişi və CDN SRI endirməsi bu sessiyada yoxlanmayıb. Yoxlamalar lokal/static-dir; deploy edilməyib.

Yalnız icazəli 11 Web faylı və bu hesabat dəyişdirildi. Commit, push, Firebase deploy və başqa deploy edilmədi. Turnir tapşırığına **O5 başlanmadı**.

## Wave 2 — C9

.verification/ artıq .gitignore:2-dədir və track olunmur

`git check-ignore -v -- Backend/CloudflareMultiplayerPoC/.verification/c8-scope-probe` mövcud `Backend/CloudflareMultiplayerPoC/.gitignore:2:.verification/` qaydasını təsdiqlədi; probe faylı yaradılmadı. `git ls-files -- Backend/CloudflareMultiplayerPoC/.verification` boş nəticə qaytardı. C9 üçün kod və `.gitignore` dəyişdirilmədi. `git rm --cached` icra edilmədi; track olunan fayl olmadığı üçün buna ehtiyac yoxdur.

### C8 sonrakı düzəliş (Claude)
- `Web/index.html` three.js r128 üçün SRI əlavə olundu: `sha384-CI3ELBVUz9XQO+97x6nwMDPosPR5XvsxW2ua7N1Xeygeh1IxtgqtCkGfQY9WWdHu`. Hash cdnjs-dən endirilmiş faylın özündən hesablanıb. Yuxarıdakı "SRI hash lazımdır" qeydi artıq bağlıdır.

### C8 review düzəlişi (Claude, Supervisor istəyi)
- `Web/firebase.json`: `^/account\-deletion…` və `^/reset\-password…` regex-lərində `\-` əvəzinə `-` yazıldı. Firebase regex-ləri `u` flag ilə compile edir və `\-` "Invalid escape" xətası verirdi. JSON parse keçir.
- Emulator (firebase-tools 12.9.0, Node 24.19.0): konfiqurasiya xətasız qalxır, amma bütün sorğular 500 qaytarır: `TypeError: Cannot read properties of undefined (reading 'getTime')` (`superstatic/lib/providers/fs.js:89`, `stat.mtime`). Xəta header konfiqurasiyasından asılı deyil, fayl provider-in Node 24 ilə uyğunsuzluğudur. curl ilə real yoxlama mümkün olmadı.
- Əvəzində superstatic-in öz `configMatcher` funksiyası ilə statik simulyasiya etdim: `/`, `/admin/`, `/login/`, `/account-deletion/`, `/reset-password/`, `/faq/` üçün iki qayda uyğun gəlir (`**` və per-page regex). Superstatic header-ləri `res.setHeader` ilə ardıcıl yazır, ona görə son CSP per-page olur. Hər birində HSTS var. `/assets/**` yalnız qlobal sərt CSP alır.
- Qalan risk: production Firebase Hosting-də eyni header bir neçə uyğun qaydada olanda nəticə yalnız preview channel-də (`firebase hosting:channel:deploy` + `curl -D -`) təsdiqlənə bilər. Bu istifadəçi addımıdır.


## Wave 2 — C7b

### İcra planı və qərar

Supervisor variantı (a): server və client birlikdə deterministik seçimə keçir. Əvvəl mövcud legality, məcburi açılış və tie-carry filtrləri; sonra ən böyük daş xal cəmi, double üstünlüyü, artan canonical tile id (`min * 7 + max`) və side (`left`, `right`). Random seçim çıxarılır; paylama/redeal RNG-si saxlanılır. Native API-də RNG arqumenti mövcud çağıranlarla uyğunluq üçün saxlanılır, seçim onu istehlak etmir. Məcburi açılış client çağıranının mövcud məsuliyyətidir; GameMode dəyişdirilmir.

- [x] Əvvəlki C7 təhlili, seçim kodu, native harness və UE build/automation skriptlərini oxu.
- [x] `[1|2, 1|3]`, double, xal/id/side sırası, dəyişən əl sırası, məcburi açılış və tie-lock fixture-larını əlavə et; ilkin native nəticə `9 != 10` ilə RED göstərildi.
- [x] Server və native qaydasını dəyiş, Unreal RNG testlərini deterministik seçim/RNG istehlak olunmaması testləri ilə əvəz et.
- [x] `npm run check` işlədi: exit 0. Server/native seçim testi GREEN oldu.
- [x] Tam `npm test` işlədi; C7b xaricindəki uğursuzluq aşağıda göstərilib. UE build cəhdləri aşağıda ayrıca qiymətləndirilir.

### Dəyişikliklər və əhatə

- `Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts`: `opts[random(opts.length)]` çıxarıldı. Yalnız mövcud filtrlərdən keçmiş gedişlər sıralanır və birinci variant seçilir. Xal cəmi prioriteti double-dan əvvəldir; `0|0` üçün əl bitirmə bonusu seçim xalına daxil deyil.
- `Source/Dominonline/DominoAutoMoveRules.cpp/.h`: eyni prioritetlə bir keçiddə ən yaxşı variant seçilir. Canonical id daşın orientasiyasından və əldəki indeksindən asılı deyil. `RandomStream` imzası mövcud çağıranları dəyişməmək üçün saxlanılıb; seçimdə `RandHelper` yoxdur. Tie-carry filtri sıralamadan əvvəl qalır. Məcburi açılışın mövcud caller filtri saxlanılıb.
- `Source/Dominonline/DominoAutoMoveTest.cpp`: təsadüfi variantların seçilməsini gözləyən testlər deterministik seçim, tərs əl sırası, tərs daş orientasiyası, 20 fərqli seed və RNG seed-in dəyişməməsi testləri ilə əvəz olundu. Mövcud validation və forbidden tie-lock testləri saxlanıldı.
- `test/differential.test.ts`: 7 seçim fixture-i × 2 əl sırası × 5 scripted choice = 70 server/native müqayisəsi əlavə olundu. Xal cəmi, double üstünlüyü, id/side sırası, legal olmayan yüksək daşın çıxarılması, məcburi açılış və yüksək xallı forbidden tie-lock-un çıxarılması yoxlanılır. Seçim RNG çağırarsa uğursuz olan ayrıca assertion var.
- C7 fixture-i `[1|2, 1|3]` indi hər choice üçün `1|3`, `left`, board ucları `[3,1]` gözləyir. Mövcud conserved tie-carry fixture-ində permitted `1|3 left` köhnə random `1|2 right` variantını üstələdiyi üçün gözlənti `[1,1]`-dən `[3,2]`-yə yeniləndi; native `selected=1`, `gateAllowed=true`, turn/count və scoring müqayisələri saxlanıldı.

Hidden-hand məxfiliyi qorunur: seçim nəticəsi mövcud server-authoritative `play` yolu ilə tətbiq edilir. Public projection-da yalnız `handCounts` qalır; yeni test timeout-dan sonra hər 4 istifadəçinin private snapshot-ında yalnız öz əlinin verildiyini və public snapshot-da `hand`/`hands` olmadığını yoxlayır. Mövcud HTTP/WSS round-end və privacy testləri də keçdi. Yeni log və ya serialization sahəsi əlavə edilmədi.

### Server/native yoxlaması

Windows sandbox-da əvvəlcə `tsx` başlanarkən `uv_os_get_passwd returned ENOMEM` təkrarlandı. Əvvəlki C7 icrasında istifadə olunan mövcud `.verification/.test-os-shim.cjs` yalnız proses mühitinə qoşuldu; package script-ləri və paralellik dəyişdirilmədi:

```powershell
$env:NODE_OPTIONS='--require=./.verification/.test-os-shim.cjs'
npm.cmd run check
npm.cmd test
node --import tsx --test test/differential.test.ts
```

- RED: implementasiyadan əvvəl yeni seçim testi native `1|2` seçdiyi üçün `9 !== 10` assertion-u ilə uğursuz oldu.
- `npm.cmd run check`: **exit 0**, təzə təkrar yoxlamanın log-u `.verification/c7b-check.txt`.
- `npm.cmd test`: **exit 1**, **210 test, 209 pass, 1 fail**, `duration_ms=50284.2589`. Pretest real Unreal domain `.cpp` fayllarını MSVC ilə yenidən compile/link etdi. Mövcud `'vswhere.exe' is not recognized` xəbərdarlığına baxmayaraq native build keçdi. Bütün 7 diferensial test və məxfilik testləri keçdi.
- Son ayrıca `node --import tsx --test test/differential.test.ts`: **exit 0**, **7 pass, 0 fail**, `duration_ms=531.0397`, `.verification/c7b-differential.txt`. Bu həm 70 yeni seçim ssenarisini, həm 1512 mövcud placement ssenarisini və digər native fixture-ları əhatə edir.
- `git diff --check` C7b-nin 5 kod/test faylı üçün xəta vermədi. Git-in mövcud LF/CRLF xəbərdarlığı var.

**Tam suite-in qalan uğursuzluğu:** `match create limits charge denied attempts and enforce ten-minute/day windows`, `test/pilot.test.ts:354`, gözlənti `429`, faktiki `200`. Ayrıca yalnız bu testlə təkrarlandı, yenə eyni assertion uğursuz oldu. Test `Date.now()` götürüb 30 dəqiqə irəliləyir; faktiki probe `2026-11-21T23:37:07.506Z` → `2026-11-22T00:07:07.506Z`, `sameDayBucket=false` göstərdi. `PilotGuard.budgets` gündəlik bucket-i `floor(now/86400000)` ilə hesabladığından bu vaxtda yeni günün limitinə keçilir. Bu test yalnız reserve/cancel və clock control istifadə edir, C7b seçimini çağırmır. Test və guard C7b çərçivəsində dəyişdirilmədi. **Ayrıca tələb:** `pilot.test.ts` həmin fixture üçün UTC gün sərhədindən uzaq sabit başlanğıc vaxtı istifadə etməlidir; bu C7b xaricində düzəlişdir. Bütün suite-in keçdiyi iddia edilmir.

### UE build və automation

Layihənin `EngineAssociation=5.8` dəyəri, `tools/package_dedicated_server.ps1`-dəki Build.bat çağırış forması, `tools/run_automation_filter.ps1`-dəki Editor yolu və engine-in öz Build.bat məzmunu oxundu; paketləmə skripti **işə salınmadı**. Build əmri:

```powershell
& 'C:/Program Files/Epic Games/UE_5.8/Engine/Build/BatchFiles/Build.bat' `
  DominonlineEditor Win64 Development `
  '-Project=D:/Games/Unreal Projects/Dominonline/Dominonline.uproject' `
  -WaitMutex -NoHotReloadFromIDE -NoUBA -NoXGE -MaxParallelActions=2
```

Hər cəhddən əvvəl `Get-Process -Name UnrealEditor,UnrealEditor-Cmd,cl,UnrealBuildTool` yoxlanıldı: həmin proseslər işləmirdi. Buna görə Gemini build-i üçün gözləmə şərti yaranmadı. İlk cəhd `03:34:48`-də başladı; bundled .NET 10 UBT çağırışında təxminən 3 dəqiqə çıxış/progress olmadı, bizim `dotnet` PID 6240 üçün CPU `0.171875s` qaldı, `cl.exe` başlamadı və UBT log-u yenilənmədi. Yalnız özümüzün həmin prosesi dayandırıldı; çağırış **exit -1** ilə qayıtdı. `.verification/c7b-ue-build.txt` bu cəhdin log-udur.

Təkrar cəhddə eyni build parametrlərinə workspace daxilində `-Log=.../.verification/c7b-ubt-retry.txt`, `DOTNET_CLI_HOME`, `DOTNET_EnableDiagnostics=0`, `DOTNET_SKIP_FIRST_TIME_EXPERIENCE=1`, `DOTNET_CLI_TELEMETRY_OPTOUT=1` verildi. `03:38:04`-də başlayan bizim PID 17956 yenə təxminən 2 dəqiqə bundled .NET/UBT girişində qaldı: CPU `0.15625s`, UBT log faylı yaranmadı, compiler başlamadı. Yalnız özümüzün həmin prosesi dayandırıldı; təkrar çağırış da **exit -1** qaytardı. Log `.verification/c7b-ue-build-retry.txt`-dir. Digər proseslər dayandırılmadı. `cl.exe` ilişməsi müşahidə olunmadığı üçün PCH cache workaround-u tətbiq edilmədi.

**UE Editor build yoxlanmadı: mühitdə bundled .NET/UBT başlanğıcında irəliləyiş alınmadı.** Native MSVC diferensial build-in keçməsi tam UE Editor build-in sübutu deyil. Client kodu və automation testləri yazılıb, lakin yeni Editor DLL-i təsdiqlənmədiyi üçün UE automation işlədilmədi; uğur iddia edilmir. Mövcud testin adı `Dominonline.DominoAutoMove`-dur; stdin-dəki `Dominonline.AutoMove` filtrinə uyğun düzəliş budur. Mühit işlək olanda build-dən sonra ayrıca yoxlama əmri:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/run_automation_filter.ps1 `
  -Filter 'Dominonline.DominoAutoMove' -Name C7bAutoMove
```

### Review və məhdudiyyətlər

`requesting-code-review` üzrə ayrıca read-only reviewer beş kod/test diff-ini yoxladı: Critical/Important və əhəmiyyətli Minor tapılmadı; comparator parity, RNG istehlak olunmaması, caller compatibility, məcburi açılış, məxfilik və test API-ləri uyğun qiymətləndirildi. Reviewer UE build/automation icrasını, test nəticələrinin müstəqil icrasını, digər paralel dəyişiklikləri və pilot limit testini yoxlamadığını bildirdi; bunlar yuxarıda ayrıca sübut və məhdudiyyət kimi göstərilir. Deploy, paketləmə və O5 icra dairəsindən kənardadır.

Bu işdə yalnız icazəli beş kod/test faylı və bu RESULT bölməsi redaktə olundu. `.verification/` daxilində ignore olunan lokal yoxlama/build log-ları yaradıldı. `DominoGameMode.cpp` və `Source/` altındakı digər fayllar redaktə olunmadı. Mövcud paralel işlər saxlanıldı. **Commit, push, deploy, paketləmə edilmədi; O5-ə başlanmadı.**


### C7b UE yoxlaması (Claude)
- Codex sandbox-unda UBT ilişdiyi üçün build-i sandbox-dan kənarda özüm işə saldım: `Build.bat DominonlineEditor Win64 Development -NoUBA -NoXGE -MaxParallelActions=2`. Build-dən əvvəl PCH keşə alındı. Nəticə: **Result: Succeeded**, 17 action, 121 s. Build zamanı başqa UE/UBT/cl prosesi işləmirdi. İşçi ağacdakı Gemini `Source/` dəyişiklikləri də build-ə daxil idi.
- `tools/run_automation_filter.ps1 -Filter 'Dominonline.DominoAutoMove'`: **1 keçdi, 0 uğursuz**.
- `npm test` 210 testdən 209-u keçdi. Yeganə uğursuz test `pilot.test.ts:354` idi və 23:41 UTC-də işlədi. Bu, yuxarıda yazılan UTC gün sərhədi ilə bağlı köhnə qeyri-sabitlikdir və C7b ilə əlaqəsi yoxdur.

## Wave 2 — O5 Tournament Host

### Əhatə və dəyişən fayllar

`TASK_CODEX_O5_TOURNAMENT_HOST.md` tam oxundu. Supabase müqaviləsi `RESULT_OPUS_ECONOMY.md`-nin O5 və 1x1 bağlanması bölmələri, `20261122130000`, `20261122130200`, dedicated-session və encrypted-transport miqrasiyaları ilə tutuşduruldu. İcra yalnız **2x2 / `expected_player_count === 4`** üçündür.

- Yeni `Backend/CloudflareMultiplayerPoC/src/tournaments/TournamentHost.ts`: pending yoxlaması, service RPC-ləri, deterministik DO adı, davamlı claim/register, qoşulma, heartbeat, disconnect intent-ləri və turnir nəticəsi/ACK.
- `Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts`: turnirin sabit roster ilə yaradılması, yalnız dörd real WebSocket-dən sonra avtomatik start, lifecycle serializasiyası, alarm retry və ayrıca turnir outbox təsdiqi.
- `Backend/CloudflareMultiplayerPoC/src/worker.ts`: `scheduled` handler və autentifikasiyalı `/tournament-sessions/<session_uuid>/...` gateway yolu.
- `Backend/CloudflareMultiplayerPoC/wrangler.jsonc`: hər dəqiqə cron; `TOURNAMENT_HOSTING`, `TOURNAMENT_TICK_FALLBACK` default `off`, `TOURNAMENT_WORKER_HOST` boşdur. Mövcud pilot secret-only konfiqurasiyası saxlanılıb.
- Yeni `Backend/CloudflareMultiplayerPoC/test/tournament-host.test.ts` və `test/tournament-worker.ts`: real lokal Miniflare/SQLite DO + yalnız sintetik Supabase cavabları. Clock, inspection və completion fixture-ləri yalnız test entrypoint-indədir.

Bu altı kod/config/test faylı və tələb olunan bu hesabat bölməsi redaktə edildi. Əvvəlcədən olan digər dəyişikliklər saxlanıldı. `supabase/`, `Source/`, `Web/` redaktə edilmədi; canlı Supabase sorğusu, commit, push və deploy edilmədi.

### İcra planı və axın

1. Əvvəl cron testləri yazıldı: mövcud Worker `scheduled` handler olmadığı üçün `501 !== 200` ilə RED verdi. Sonra lifecycle və regressiya testləri əlavə edilərək GREEN alındı.
2. Cron aktiv pilot siyasəti, `TOURNAMENT_HOSTING=on`, service key və Worker hostname olduqda `list_pending_tournament_sessions({p_limit:20})` çağırır. İstəyə bağlı `TOURNAMENT_TICK_FALLBACK=on` əvvəl `tournament_tick({})` çağırır. Bir sessiyanın xətası növbətini dayandırmır.
3. Dörddən fərqli count, təkrarlanan user/seat, yanlış team və köhnəlmiş pending sessiya claim edilmir. Count uyğun gəlməyəndə `TOURNAMENT_PENDING_SKIPPED` log-u var. Seat sırası normallaşdırılır; team həmişə `seat % 2`-dir.
4. DO adı session UUID-sinin tiresiz 32 hex formasıdır. Təsadüfi `instance_id`, `startup_nonce`, 32 bayt/64 hex `server_proof` və retry alarmı **ilk service çağırışından əvvəl** storage-ə yazılır. Claim cavabı itərsə eyni credential-lar təkrarlanır. Claim edilmiş sessiya pending siyahısından çıxsa da onun öz alarmı register-i tamamlayır.
5. `claim_match_server` → `match_server_command('register')`. Qeydiyyat cavabındakı user/seat/team, turnir matçı, instance, result reference və team UUID-ləri SQL roster ilə yoxlanır. Roster yaratmaq və dəyişmək client-ə verilmir. `join_match`, `select_seat`, `set_ready`, `start_match`, `leave_match` turnirdə rədd edilir. Mövcud engine default hədəfi 6 və adi oyun/extension qaydaları istifadə olunur.
6. Join: server JWT-dən user-i götürür, `encryption_key` reference gate-ni keçir, sonra həmin user və sabit seat/team ilə `validate_join` çağırır. Admission storage-ə yazılır; SQL `connected` yalnız real WebSocket upgrade zamanı icra olunur. Dörd live, cari socket və dörd SQL connected assignment olduqda oyun avtomatik başlayır. Heartbeat üçün 30 saniyəlik alarm gameplay timer-ləri ilə birlikdə planlaşdırılır.
7. Disconnect niyyəti I/O-dan əvvəl yazılır. İtmiş ACK-dən qalan köhnə disconnect yeni admission-dan **əvvəl** tamamlanır. Socket generation queue daxilində yenidən yoxlanır və ilk close/error-da silinir; təkrar köhnə close yeni admission-u ləğv etmir.
8. Tamamlanmış oyun `match_server_command('result')` ilə göndərilir: authoritative session/instance/reference, SQL-dən gələn qalib team UUID-si və engine xalları. `accepted` receipt və `completion_ack` təsdiqindən sonra mövcud `pendingFinalizations`/`forwarded_finalizations` outbox-u bağlanır. **Turnir heç vaxt `record_online_match_result`-a yönləndirilmir, o cümlədən `RESULT_FORWARDING=on` olduqda.** Elo/adi online coin axınına düşmür; turnirin öz mükafatları mövcud SQL-in məsuliyyətidir.
9. Abandoned oyun `failure` göndərir; qalib uydurulmur. SQL session expiry nəticə qəbulunu bağlayır: təsdiqlənməmiş nəticə expiry log-u ilə saxlanma müddətinin sonunda təmizlənir, sıx alarm dövrünə və ya online fallback-ə çevrilmir. Adi matçların mövcud retry axını saxlanılıb.

`ResultForwarder`-in outbox helper-i, `SocialRoster`-un UUID/roster helper-ləri və ortaq `serviceHeaders` yenidən istifadə olunur. Yeni `sb_secret_...` yalnız `apikey`-ə, legacy JWT service key isə mövcud helper-in qaydası ilə hər iki header-ə gedir. RPC timeout-u 5 saniyədir; redirect izlənmir. Proof, nonce, encryption key və join token client snapshot/log-a çıxarılmır. WSS açar daşıyan query qəbul etmir.

### Gemini / G7 üçün routing müqaviləsi

`get_match_routing({tournament_match_id})` cavabında **`session.host` Worker hostname-dir**, **`session.port = 8443` Worker transport markeridir**. Bu legacy SQL sütunu 443-ü qəbul etmədiyindən 8443 marker seçildi; real HTTPS/WSS **standart 443** portundadır. Client bu cütü Worker transport kimi tanımalı, `:8443`-ə və UE UDP serverinə qoşulmamalıdır. DO/game `matchId` isə `session.id`-nin tiresiz formasıdır.

1. Routing `ready` / `players_connecting` / `in_progress` olduqda `request_match_join({match_session_id: session.id})` çağır.
2. `POST https://<session.host>/tournament-sessions/<session.id>/join`, `Authorization: Bearer <user JWT>`, body: `{"join_token":"<RPC join_token>","encryption_token":"<RPC encryption_token>"}`. Seat/team/body user göndərilmir; bunları server roster və JWT-dən götürür.
3. Eyni URL kökündə `POST /ticket` (`{}`) et. Sonra `wss://<session.host>/tournament-sessions/<session.id>/ws` ünvanına JWT və `X-WebSocket-Ticket` header-ləri ilə qoşul. Join → ticket → upgrade SQL admission-un 30 saniyəlik müddəti içində tamamlanmalıdır.
4. `GET /snapshot`, `POST /action`, `GET /result` və WebSocket mesajları mövcud v1 Worker protokoludur. Snapshot `payload.public`, `payload.seat`, yalnız həmin oyunçunun `payload.hand` sahələrini saxlayır. Lobby-də seat/ready/start göndərmə; server başlayır.
5. Bu transport TLS/WSS-dir. Legacy SQL register-i üçün `dominonline-2`, protocol 2, `aes-256-gcm` metadata-sı saxlanılır və SQL encryption reference həqiqətən consume edilir; UE packet AES key istifadə olunmur və client onu Worker-ə göndərməməlidir. `encryption_key` cavabı Worker-də saxlanılmadan atılır.

İtmiş validate_join cavabı və ya gecikmiş admission zamanı SQL-in 30 saniyəlik admitting timeout-undan sonra yeni `request_match_join` tələb oluna bilər. Normal disconnect üçün mövcud SQL reconnect pəncərəsi 120 saniyədir. Bunlar Worker tərəfindən genişləndirilmir.

### Yoxlama və review

```powershell
cd Backend/CloudflareMultiplayerPoC
$env:NODE_OPTIONS='--require=./.verification/.test-os-shim.cjs'
npm.cmd run check
npm.cmd test
node --import tsx --test test/tournament-host.test.ts
node scripts/pilot-build-check.mjs wrangler.jsonc
```

Mövcud ignore edilmiş shim yalnız Windows sandbox-dakı `uv_os_get_passwd ... ENOMEM` problemi üçün proses mühitinə qoşuldu; package script-ləri və test paralelliyi dəyişdirilmədi. Pretest real native qaydaları yenidən compile/link etdi. Mövcud `vswhere.exe` xəbərdarlığı native build-i dayandırmadı.

- `npm.cmd run check`: **exit 0**.
- Turnir suite-i: **14 pass, 0 fail**. Pending → claim → register; qeyri-4 count; itmiş claim/register ACK; roster/admission; dörd WebSocket; heartbeat/result/ACK; qadağan online finalizer; uğursuz dördüncü connection; disable və expiry; failure; tick fallback; public JWT gateway; disconnect retry və duplicate close yoxlanılır.
- Tam `npm.cmd test`: **224 pass, 0 fail, exit 0**. Son təsdiq `RESULT_FORWARDING=on` turnir fixture-i ilə də keçdi (`duration_ms=47804.4312`). Birinci keçiddə 221 testdən 220-si keçmiş, yalnız məlum `pilot.test.ts:354` — `match create limits charge denied attempts and enforce ten-minute/day windows` — `200 !== 429` vermişdi. Həmin test dəyişdirilmədi; son tam keçiddə o da keçdi.
- Production build/config guard: **exit 0**, `testImports:0`, bundle `169422` bayt. Yeni cron ilə production entrypoint `src/worker.ts` qalır; test entrypoint-i production graph-a daxil deyil.
- Ayrı read-only reviewer SQL müqaviləsini və turnir kodunu yoxladı. Tapdığı disconnect ACK/reconnect race və claim-dən sonra qısa disable zamanı recovery boşluğu RED→GREEN regressiya testləri ilə düzəldildi. Startup credential-only obyekt hosting sönülü ikən service I/O etmir; maksimum üç dəqiqəlik startup pəncərəsində yalnız məhdud alarm saxlayır və yenidən aktivləşəndə eyni claim ilə davam edir. Qeydiyyatdan keçmiş obyektlər adi park qaydasını saxlayır. Əlavə duplicate-close regressiyası da düzəldilib.
- Canlı PostgREST, Cloudflare cron/deploy və UE/G7 end-to-end qoşulma bu işdə icra edilmədi; testlər sintetik RPC sərhədi və real lokal DO/engine ilədir.

### İstifadəçinin addımları

1. Əvvəl Opus-un yeni miqrasiyalarını nəzərdən keçir və özün tətbiq et, xüsusilə `20261122130000_tournament_scheduler_tick.sql` və `20261122130200_tournaments_team_2v2_only.sql`. Bu sessiyada `db push` edilməyib.
2. Hədəf Worker konfiqurasiyasında real `SUPABASE_URL` və public/publishable key-ni qoy; `SUPABASE_SERVICE_ROLE_KEY`-ni **Wrangler secret** kimi ver (`npx wrangler secret put SUPABASE_SERVICE_ROLE_KEY`). Service key-ni vars və client-ə yazma.
3. Mövcud pilot secret-ləri hazır olmalıdır: `PILOT_ENABLED=true`, ən az 32 simvolluq `PILOT_IP_HASH_KEY`, etibarlı `PILOT_ALLOWLIST` JSON-u. Dörd test hesabı allowlist-də olmalı və ya mövcud `PILOT_OPEN_ACCESS=true` siyasəti seçilməlidir. Allowlist yoxlaması open rejimdə də etibarlı JSON tələb edir.
4. `TOURNAMENT_WORKER_HOST`-a real Worker hostname-ni sxemsiz/path-siz/portsuz yaz. `TOURNAMENT_HOSTING=on` et. Default `off` saxlanıldığı üçün hazırkı faylı deploy etmək turnir hosting-i öz-özünə aktivləşdirmir.
5. `wrangler.jsonc` artıq `* * * * *` cron ehtiva edir. pg_cron-da `dominonline-tournament-tick` işləyirsə `TOURNAMENT_TICK_FALLBACK=off` saxla; pg_cron yoxdursa `on` et. Başqa Wrangler config/environment ilə deploy edilərsə trigger və vars həmin konfiqurasiyada da verilməlidir.
6. G7-də yuxarıdakı Worker transport yolunu qoşduqdan sonra Worker-i **özün deploy et** və dörd test hesabı ilə pending → ready → in_progress → completed axınını staging-də yoxla. Bu işdə deploy əmri icra olunmayıb.

### Açıq suallar və Supabase tələbləri

- Hazırkı SQL ilə yuxarıdakı marker müqaviləsi işləyir; uzunmüddətli Supabase tələbi: routing üçün ayrıca `transport='cloudflare_wss'` və `worker_url` sahələri, real 443 portuna icazə. Beləliklə G7 port markerinə və UE encryption metadata-sına görə transport seçməz. Bu sessiyada miqrasiya dəyişdirilmədi.
- Pending RPC-də matçın hədəf qələbə sayı yoxdur. İndiki qərar mövcud engine default-u **6**-dır; turnirə görə 3/5/6 lazımdırsa, Supabase etibarlı qaydanı pending/register cavabına əlavə etməlidir. Client seçimi qəbul edilmir.
- Turnirlər public room registry/listing-ə daxil edilmir. Buna görə `PILOT_MAX_ACTIVE_MATCHES` turnirlər üçün concurrency cap deyil; cron batch-i 20 və mövcud account/IP/gameplay/connection guard-ları qalır. Ayrı turnir host sayı limiti lazımdırsa ayrıca operator siyasəti müəyyən edilməlidir.
- Hosting-in uzun müddət söndürülməsi SQL-in heartbeat/start timeout-unu dayandırmır: 90 saniyəlik heartbeat, üç dəqiqəlik startup/start və session expiry qaydaları qalır. SQL artıq sessiyanı failed/expired edibsə, start olunmamış matç üçün mövcud `replace_pre_match_session` operator recovery-si, başlamış matç üçün insan review-su tələb olunur. Worker nəticə uydurmur və recovery sessiyasını özbaşına açmır.

## Wave 2 — pilot test UTC sərhədi
Codex bu işi başlamamış ChatGPT usage limitinə çatdı. Düzəlişi Claude etdi, yalnız bir test sətri dəyişdi.
- `test/pilot.test.ts:326` ("match create limits … ten-minute/day windows"): `const start = Date.now()` əvəzinə cari UTC günün 12:00-ı götürülür: `Math.floor(Date.now()/86400000)*86400000 + 12*3600000`. Saxta clock 30 dəqiqə irəliləsə də eyni gün bucket-ində qalır.
- `src/` dəyişmədi. `npm run check` keçdi. `npm test` 00:12 UTC-də işlədi: **224/224 keçdi**. Əvvəllər bu test 23:30–00:00 UTC aralığında uğursuz olurdu.

## Wave 4 — C10/C11

### Nə edildi

- **C10 — Quick Play.** JWT ilə qorunan join, status və cancel endpoint-ləri tək `QuickPlayQueue` Durable Object-inə gedir. O10 profili reytinqi və ban vəziyyətini verir. Axtarış ±150-dən başlayır, hər 5 saniyədə hər iki namizəd üçün 100 xal genişlənir və 15 saniyə sonra boş oturacaqlar botlarla doldurulur. PilotGuard limiti dolanda `busy` qaytarılır. Profil sorğusu gecikəndə ləğv edilmiş join növbəyə yazılmır. Yarımçıq rezervasiya eyni otaq ID-si ilə təkrarlanır və daimi imtinada slot buraxılır.
- İnsanlar mövcud join → ticket → WebSocket axını ilə qoşulur. Bütün təyin edilmiş insanlar WebSocket-ə qoşulanda otaq 2×2 formatında başlayır. Botlar C7 auto-move seçimindən istifadə edir və botun növbəsi üçün alarm 600–1800 ms aralığında qurulur. Snapshot sxemi v1 olaraq qalır və yalnız qoşulan oyunçunun əli göndərilir. `bot_seats` `matched` cavabına və final nəticəyə əlavə olunur. O9 mükafat və reytinq qaydasını tətbiq edir. Adi otaqlar mövcud join və siyahı müqaviləsini saxlayır.
- **C11 — Push göndərici.** Dəqiqəlik cron `claim_push_batch` vasitəsilə 20-yə qədər sətri götürür, FCM HTTP v1 ilə göndərir və `complete_push_batch`-ə hər sətrin nəticəsini ötürür. OAuth JWT WebCrypto vasitəsilə RS256 ilə imzalanır. Access token Worker instansında keşlənir. FCM `UNREGISTERED` → `invalid_token`, 429, 5xx və şəbəkə xətaları → `retry`, uğurlu cavab → `sent`. Limitlər, sakit saatlar və tokenin silinməsi O8-də icra olunur. Android kanalları `friends`, `tournaments` və `daily` olaraq xəritələnir. [FCM HTTP v1](https://firebase.google.com/docs/cloud-messaging/send/v1-api), [FCM xəta kodları](https://firebase.google.com/docs/cloud-messaging/error-codes)
- `QUICKPLAY=off` olduqda HTTPS Quick Play endpoint-ləri 404 qaytarır. `PUSH_SENDING=off` olduqda push üçün xarici sorğu getmir. Hər iki flag Wrangler konfiqurasiyalarında `off`-dur.
- Təyinat cavabı 3 dəqiqə saxlanılır. Bir qrupun rezervasiya cəhdi müvəqqəti xətalarda 30 saniyəyədək təkrarlanır. Bot olan otaqlarda ödənişli masa hədiyyələri bağlıdır, çünki mövcud Supabase roster RPC-si dörd real hesab tələb edir.

### Fayllar

- `src/worker.ts`, `src/quickplay/QuickPlayQueue.ts` və `src/pilot/PilotGuard.ts`
- `src/match/MatchDurableObject.ts`, `src/match/MatchEngine.ts` və `src/match/SocialRoster.ts`
- `src/push/PushSender.ts` və `src/supabase/ServiceRpc.ts`
- `wrangler.jsonc`, `wrangler.staging.jsonc` və `wrangler.pilot.example.jsonc`
- `test/quickplay.test.ts` və `test/push-sender.test.ts`

### Yoxlamalar

- `npm run check` və `npm run pilot:check` keçdi. Production bundle-da test fixture importu yoxdur.
- `npm run pretest` native qaydaları yığdı. Tam serial suite `node --import tsx --test --test-concurrency=1 test/*.test.ts` ilə **235/235** keçdi.
- Əvvəlki tam icralardan birində `test/pilot.test.ts:1060` lokal Miniflare sorğusu `ECONNRESET` ilə kəsildi. Son tam icrada həmin test də keçdi.
- Wave 4 üzrə 11 test keçdi. Dörd insan, bir insanla üç bot, reytinq pəncərəsi, gecikmiş join zamanı cancel və ban, PilotGuard `busy`, imtina edilmiş rezervasiyadan sonra bərpa, C7 gedişi, əllərin məxfiliyi, legacy otaq axını, flag-lər, OAuth imzası və FCM nəticələri yoxlanıldı.
- O8/O9/O10 miqrasiyaları iş zamanı checkout-a gəldi. Worker onların service-role PostgREST interfeyslərinə uyğun işləyir. Testlərdə O8/O10 RPC-ləri və FCM mock edildi. Canlı Supabase, Cloudflare cron və telefona göndəriş bu lokal testlərlə təsdiqlənməyib.

### Yük testi

- Əvvəl `npm run load` lokal fixture serveri hazır olmadan `setup_failed` verdi. Server təmiz lokal state ilə başladıldıqdan sonra baza ölçümü keçdi.
- **Əvvəl** 1 matç, 4 müştəri, 13 qəbul edilmiş əməl, 1 təkrar qoşulma, 4 şəxsi snapshot, 0 xəta. Ümumi vaxt **1476.5 ms**, əməl gecikməsi p95 **140.27 ms**.
- **Sonra** eyni ssenari üzrə 1 matç, 4 müştəri, 13 qəbul edilmiş əməl, 1 təkrar qoşulma, 4 şəxsi snapshot, 0 xəta. Ümumi vaxt **577.8 ms**, əməl gecikməsi p95 **30.4 ms**. Bu ölçümlər tam test suite-indən ayrı işlədilən bir lokal sintetik matça aiddir. Serial testlə paralel işlədilən əlavə sonrakı keçid də 0 xəta verdi və 10362 ms çəkdi.

### İstifadəçi addımları

1. Quick Play-i açmazdan əvvəl O9 və O10 miqrasiyalarını hədəf Supabase mühitində tətbiq et. Push üçün O8-i tətbiq et və Worker-də mövcud `SUPABASE_SERVICE_ROLE_KEY` secret-inin həmin layihəyə aid olduğunu yoxla.
2. Hədəf layihədə FCM HTTP v1 API-ni aktiv et. Firebase Console → Project settings → Service accounts → **Generate new private key** yolu ilə hədəf FCM layihəsinin service account JSON faylını götür. Worker qovluğunda `wrangler secret put FCM_SERVICE_ACCOUNT` əmrini hədəf Worker konfiqurasiyası ilə işlət və tam JSON-u daxil et. [Firebase service account təlimatı](https://firebase.google.com/docs/cloud-messaging/send/v1-api)
3. Hədəf Wrangler konfiqurasiyasında `v3-quickplay` miqrasiyası və dəqiqəlik cron aktiv olduqdan, G14/G15 client inteqrasiyası hazır olduqdan sonra staging-də müvafiq flag-i ayrıca `on` et. C11 üçün Android cihazında bildirişin gəlməsini və toxunduqda düzgün ekranın açılmasını yoxla.
