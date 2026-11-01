# DOMINONLINE — Phase 2 yoxlama hesabatı

Tarix: 14 oktyabr 2026. Əhatə: yalnız `Backend/CloudflareMultiplayerPoC/` daxilində qayda yoxlaması, təsdiqlənmiş düzəlişlər və lokal sınaqlar. Deploy, canlı Supabase dəyişməsi, ödənişli resurs, Unreal adapteri, Android build, Git staging və commit edilməyib. Mövcud Unreal C++, oyun aktivləri, brend və şəbəkə implementasiyası dəyişdirilməyib. Əvvəldən mövcud dirty/untracked fayllar saxlanılıb.

## 1. Yoxlamanın üsulu və sərhədləri

Unreal qayda mənbələri və GameMode çağırış ardıcıllığı birbaşa oxunub; TypeScript implementasiyası ilə müqayisə edilib. `scripts/build-native.ps1` MSVC vasitəsilə **17 mövcud Unreal domain `.cpp` faylını dəyişmədən** test executable-a bağlayır. `test/native/CoreMinimal.h` yalnız test üçün `TArray`, `TOptional`, enum/UHT makroları və idarə olunan təsadüfi seçim təmin edir. Yaradılan executable və compiler faylları `.verification/native/` daxilindədir.

Bu, C++ qaydalarının ayrıca TypeScript tərcüməsi ilə müqayisə deyil: həqiqi domain C++ kodu icra olunur. Lakin tam Unreal Engine, UHT, world, replication və `ADominoGameMode` obyektinin runtime icrası aparılmayıb. Native runner GameMode-un seçim-sonra-qadağa axınını təkrarlayır; həmin axın ayrıca mənbədə yoxlanıb. Testdəki `FRandomStream` əvəzləyicisi Unreal PRNG-si deyil. Eyni seçim ardıcıllığı ilə dealer və seçim davranışı yoxlanır; eyni Unreal seed-in bit səviyyəsində eyni nəticə verməsi iddia edilmir.

SQLite, rollback, restart, alarm, ticket və WebSocket testləri həqiqi `MatchDurableObject` sinfini lokal Miniflare/workerd üzərində işlədir. Production Worker ayrıca yerli imzalanmış JWT və mock JWKS ilə yoxlanır. Hosted Supabase layihəsinin real açarları, real hesabları və revocation konfiqurasiyası yoxlanmayıb.

## 2. Dəqiq qayda müqayisəsi

### Daşların paylanması

Unreal: `DominoSet.h`, `FDominoDealer::DealStandardSet/Deal`, `DominoHandRules.h`. Cloudflare: `deck`, `deal`, `redeal` (`src/match/DominoRules.ts`). Hər ikisi double-six dəstində 28 unikal daş, 4 yer və hər yerə 7 daş verir. Fisher–Yates qarışdırması və ardıcıl 7-lik hissələr tətbiq olunur. Bir pipi daşıyan 6+ daş, həmin pipin dubleti olmadan 5 daş və ya 5+ dublet olduqda bütün dəst yenidən paylanır; limit 100 cəhddir. 32 idarə olunan seçim ardıcıllığı və 4 ayrıca əl yoxlaması uyğun gəldi. Production TS kriptoqrafik təsadüfilik, Unreal isə çağıranın `FRandomStream`-indən istifadə edir; təsadüfi generatorların özü eyni deyil.

### Açılış və növbəti raundun başlanğıcı

Unreal: `FDominoStartRule`, `FDominoHandStartRules`, `FDominoFirstResponseRules` və `ADominoGameMode::ResolveNextHandStartingPlayer`. Cloudflare: `beginRound`, `play`, `settle`. İlk 101-lik setin ilk raundu 1–1 ilə başlayır; sonrakı fiziki setlərdə dublet 1→2→3→4→5→6→0→1 irəliləyir. Set daxilində sonrakı raund əvvəlki başlanğıc qalib yerindən başlayır və məcburi dublet yoxdur.

Sonrakı raundun açılışından sonra növbəti oyunçu və onun komanda yoldaşı hər ikisi bloklanıbsa redeal edilir. İlk set-raundunun məcburi açılışı bundan istisnadır. Native test həqiqi `FDominoFirstResponseRules::Evaluate`-ı çağırır. Redeal nəticəsində boş masa və raund sayının dəyişməməsi müqayisə olunur; həmin scenario üçün yeni paylanmış əllər C++ ilə müqayisə edilmir, dealer ayrıca yoxlanır.

Normal qələbə və kilidli heç-heçə üçün acting seat; kilidli qələbədə acting seat-in komandası qalibdirsə həmin yer, əks halda acting seat-in yoldaşı seçilir. Bu qeyri-adi son seçim hər iki mənbədə eynidir; onu ümumi domino adətinə əsaslanaraq dəyişmədim. GameMode-un bu hissəsi mənbə üzrə müqayisə olunub, tam GameMode runtime testi deyil.

### Növbə, yerləşdirmə və PASS

Unreal: `FDominoBoard`, `FDominoTurnState`, GameMode-un açılış yoxlamaları. Cloudflare: `place`, `play`, `pass`. Növbə `(seat+1)%4` irəliləyir. Daş oyunçunun əlində olmalı, seçilən sol/sağ uc ilə uyğunlaşmalıdır. Açılış PASS mümkün deyil; digər PASS yalnız həmin əldə heç bir qanuni yerləşdirmə olmadıqda qəbul olunur. Səhv növbə, olmayan daş, məcburi dubletə zidd açılış və qanuni gediş olan PASS rədd edilir.

1,512 yerləşdirmə scenario-su 28 ilk daş × 27 fərqli namizəd × 2 tərəfi yoxlayır. Bunlar kiçik domain fixture-ləridir, bütün 28 daşı və bütün real matç tarixçələrini hər scenario-da modelləşdirmir. Aktiv raundda qəbul/rədd, uclar, növbə, əl sayları və hesab uyğun gəldi. Terminal raundda TS `turn=null` verir, Unreal domain TurnState isə irəliləmiş növbəni saxlayır; bu sahə terminal fazada eyni deyil və müqayisə testi bunu açıq istisna edir. Boş masa üçün Unreal ayrıca `PlaceFirstTile` istifadə edir; TS `canPlace` boş masanı qəbul edir. Adapter bu API/faza fərqlərini nəzərə almalıdır.

### Tie-carry

Unreal: `FDominoTieCarryState`, `FDominoImmediateLockRules`, `FDominoHandOutcomeRules`. Cloudflare: `allowedByTieGate`, `settle`. Kilidli heç-heçədə dərhal xal verilmir; carry `max(əvvəlki carry, iki komandanın qalıq cəmi)` olur, hər dəfə toplanmır. Sonrakı qalib baza xalını və carry-ni alır; carry sıfırlanır. Carry aktivdirsə masanı dərhal kilidləyən gediş, hər hansı kilidləməyən qanuni alternativ mövcud olduğu halda qadağandır. Bütün qanuni variantlar kilidləyirsə kilidləmə qəbul edilir. Əl ilə verilən niyyətlərdə bu qayda uyğun gəldi; timeout seçimi fərqi aşağıda göstərilir.

### Timer və avtomatik gediş

Unreal: `FDominoTurnTimerRules`, `FDominoAutoMoveRules`, `FDominoAutoPassRules`, `ResolveMoveTimeout`. Cloudflare: `timer`, `onDeadline`. Qanuni gediş və 4+ daş üçün 15 saniyə, 1–3 daş üçün 30 saniyə, gediş yoxdursa 5 saniyə. Aktiv scenario-larda timer müddətləri müqayisə olunur; real lokal 15 saniyəlik alarm da icra edilib.

Phase 2-də təsdiqlənmiş Cloudflare uyğunsuzluğu düzəldildi: boş masada TS əvvəllər hər daşı həm sol, həm sağ variant kimi siyahıya salırdı, Unreal yalnız bir sol variant yaradır. Eyni seçim indeksi fərqli daş seçə bilirdi. İndi boş masa avtomatik siyahısında hər daş bir dəfədir. Carry aktiv olduqda Unreal seçib sonra qadağan edə bilər; TS yalnız icazəli variantlardan seçir. Bu fərq davam edir və Unreal bug-u ilə izah olunur.

### Kilidli raund, raund və komanda hesabı

Unreal: `FDominoNormalHandRules`, `FDominoLockRules`, `FDominoHandOutcomeRules`, `FDominoSetScoreState`. Cloudflare: `scoreHand`, `settle`. Komanda A yerlər 0+2, B 1+3-dür. Əl boşalanda qalib komanda rəqib komandanın qalıq xalını alır. Kilid bütün əllərdə qanuni gediş olmadıqda müəyyən edilir; aşağı qalıqlı komanda qalibdir və rəqibin qalıq xalını alır. Tək qalan 0–0 10 xal, digər əllərdə 0–0 isə 0 xal sayılır. Bərabər qalıq tie-carry yaradır. Normal/locked/tie, təkrar carry və məcburi kilid fixture-ləri uyğun gəldi.

### 101 xal və matçın tamamlanması

**101 xal bütün matçı avtomatik bitirmir: fiziki seti bitirir.** `FDominoSetResultRules`, `FDominoMatchState` və TS `settle` eyni şəkildə ən azı 101 xal toplayan komandanın setini təsnif edir. Rəqibin set xalı 0-dırsa iki match win, əks halda bir win verilir. Matç hədəfi 3, 5 və ya 6 win-dir; win sayı hədəfə clamp edilir. Hədəfə çatan komanda matç qalibidir. Hər iki komanda hədəf−1 olduqda extension vote mənbə üzrə uyğunlaşdırılıb; deadline sonrası cavabsız səs yes qəbul olunur. Tam native extension/GameMode lifecycle testi yoxdur.

Phase 2-də ikinci təsdiqlənmiş TS uyğunsuzluğu düzəldildi: set tamamlanan kimi `setScores` sıfırlanırdı. Unreal yekun hesabı review müddətində saxlayır və yalnız `StartPreparedNextSet` zamanı sıfırlayır. İndi TS hesabı review-da və final nəticədə saxlayır, yeni setin `beginRound` çağırışında sıfırlayır. 100–2 və 100–0 sərhəd fixture-ləri, carry, iki-win və matç qalibi müqayisəsi keçir.

Unreal-ın 1.8 saniyəlik vizual nəticə saxlaması, bağlı oyunçulara görə continue davranışı, bot/disconnect təqdimatı və replication Cloudflare prototipində tam təkrarlanmır. Mövcud dörd continue və 30 saniyəlik deadline bunların tam ekvivalenti deyil.

## 3. Tie-carry discrepancy: səbəb və dəqiq təkrar nümunəsi

Qadağan olunan namizədi seçə bilən dəqiq funksiya `Source/Dominonline/DominoAutoMoveRules.cpp:6` — **`FDominoAutoMoveRules::Execute`**-dır. Board-legal variantlar 86/90-cı sətirlərdə əlavə olunur, `RandomStream.RandHelper(Options.Num())` seçimi 105-ci sətirdə edilir. Bu helper carry qəbul etmir.

`ADominoGameMode::ResolveMoveTimeout` (`DominoGameMode.cpp:534`) seçimi board/hand/turn surətlərində işlədir, sonra 585-ci sətirdə **orijinal** vəziyyətə görə `FDominoImmediateLockRules::Evaluate` çağırır. Qadağan olunarsa 589-cu sətirdə `ImmediateLockMoveForbidden` qaytarır və surətləri tətbiq etmir. `HandleTurnTimeout` 1543/1554-cü sətirlərdə bu yolu bir dəfə çağırır; uğursuz namizəddən sonra alternativ seçim və timer-in yenidən qurulması yoxdur. Bu yolun gedişi dayana bilər.

Cloudflare ekvivalenti `src/match/MatchEngine.ts::onDeadline`-dır. `allowedByTieGate` seçim siyahısı qurularkən işləyir, sonra təsadüfi namizəd seçilir. Qaydanın özü `DominoImmediateLockRules.cpp:137`-də və mövcud `DOMINO_RULES_CONTRACT.md`-də açıqdır. **Təsnifat: mövcud Unreal orchestration bug-u; qayda qeyri-müəyyən deyil.** TS qayda müqaviləsinə uyğundur, lakin bug-un müşahidə edilən timeout nəticəsini təkrarlamır.

Minimal qərar vəziyyəti: uclar `[1,2]`, acting/turn 0, carry 12; əllər 0=`[1–2,1–3]`, 1=`[3–4]`, 2=`[1–4]`, 3=`[0–0]`; boş olmayan masa və timeout; random seçim indeksi 0. Test fixture-i bütün 28 unikal daşı qoruyur. `tileId=min*7+max` ilə dəqiq məlumat `test/fixtures/tie-carry.json`-dadır. Masanın placement ardıcıllığı:

```text
8 sol; sonra hamısı sağ:
1,2,16,17,3,4,18,19,5,6,13,12,26,24,27,34,32,33,40,41,48,20
Əllər: [9,10], [25], [11], [0]
```

Unreal board-legal siyahısı: 1–2 sol (index 0, qadağan), 1–2 sağ (icazəli), 1–3 sol (icazəli). İlk seçimdən sonra qəbul=false, uclar `[1,2]`, növbə 0, əl sayları `[2,1,1,1]` qalır. TS qadağan variantı çıxarıb index 0 ilə 1–2 sağ seçir: qəbul=true, uclar `[1,1]`, növbə 1, saylar `[1,1,1,1]` olur. Eyni vəziyyətdə əl ilə 1–2 sol hər iki tərəfdə rədd, sağ hər iki tərəfdə qəbul edilir. Ayrıca bütün variantlar kilidləyən scenario-da hər iki tərəf gedişi qəbul edir.

Ən kiçik təhlükəsiz gələcək Unreal düzəlişi: avtomatik seçimdən **əvvəl** carry gate-dən keçən tile+side variantlarını süzmək, təsadüfi seçimi yalnız həmin siyahıda etmək. Helper-ə carry state və ya əvvəlcədən hesablanmış variantlar ötürülməlidir; məcburi açılış və auto-PASS saxlanmalıdır. Məhdud təkrar random seçim sonsuz/riskli retry və qərəzli seçim yarada bilər. Bu düzəliş Unreal-da edilməyib; ayrıca istifadəçi təsdiqi tələb olunur.

Təkrar icra:

```powershell
npm test
node --import tsx --test --test-name-pattern="regression:" test/differential.test.ts
```

İkinci əmr öncə `npm test` native executable-ı qurduqdan sonra işləyir.

## 4. Təhlükəsizlik və etibarlılıq nəticələri

### Təsdiqlənib prototipdə düzəldilənlər

- **JWT claim sərhədləri:** `exp` üçün olmayan, string, qeyri-sonlu və ya təhlükəsiz integer olmayan dəyərlər etibarlı expiry yaratmamalıdır. Numeric `exp`, təhlükəsiz millisaniyə, `nbf`, issuer, audience, role və UUID subject yoxlamaları sərtləşdirildi. ES256/RS256 imzası JWKS ilə, HS256 isə Auth `/user` nəticəsi ilə təsdiqlənir; sadəcə decode qəbul deyil. Auth timeout/network/429/5xx artıq `auth_unavailable`/503-dür, səhv credential kimi göstərilmir. HS çağırışında 5 saniyə timeout və redirect rəddi var.
- **Anonim WebSocket resurs amplifikasiyası:** əvvəllər düzgün formalı təsadüfi match ID/ticket ilə DO-ya auth-dan əvvəl çatmaq və constructor-da SQL cədvəlləri yaratmaq mümkün idi. Upgrade indi Worker-də JWT yoxlamasından sonra ötürülür; naməlum matçın read yolu oyun cədvəlləri yaratmır. Bu global abuso limitini əvəz etmir.
- **Ticket identity və saxlanma:** ticket yalnız onu yaradan verified account ilə işləyir; başqa hesab nonce-u yandıra bilmir. Eyni account/matç üçün yeni ticket əvvəlkini ləğv edir, expired ticket-lər təmizlənir. Socket expiry ticket-issuance və upgrade JWT expiry-lərinin minimumudur. Üzvlük upgrade zamanı təkrar yoxlanır.
- **Session/expiry race:** preflight-dən sonra sırada qalan köhnə socket əməli yeni session açıldıqdan sonra tətbiq oluna bilərdi. İndi session fence və expiry SQLite mutasiya transaction-ının daxilində yenidən yoxlanır; create/upgrade sərhədlərində də expiry yoxlanır.
- **Idempotency sabitliyi:** action obyektinin key sırası dəyişən eyni retry əvvəl fərqli input kimi görünə bilərdi. İndi action key-ləri canonical sıra ilə müqayisə edilir. Eyni user/moveId və action əvvəlki ack-i qaytarır; fərqli action conflict olur.
- **Lazımsız yazı və message limit:** eyni seat/ready və active `leave_match` əvvəl vəziyyət dəyişmədən yeni versiya/SQL yazısı yaradırdı. Bunlar rədd edilir. Action envelope-da naməlum key-lər rədd olunur; WS limit simvol yox, UTF-8 byte sayıdır.
- **Public event-in köhnə faza sahələri:** `undefined` olan `continued/vote` JSON patch-də yoxa çıxırdı və client köhnə məlumatı saxlaya bilərdi. İndi faza bitəndə `null` ilə açıq təmizlənir; real WS regression var.
- **Server xətası təsnifatı:** daxili SQL failure artıq gizli məlumat verməyən HTTP 500 `internal_error` qaytarır. Fault-injection rollback testi bunu da yoxlayır.

### İcra edilmiş təhlükəsizlik/etibarlılıq sübutları

- Yerli ES256 və RS256 açarları ilə düzgün imza qəbul edildi; dəyişdirilmiş imza, yanlış issuer/audience/role, expired/missing exp və gələcək nbf rədd edildi. Production girişinin unsigned `x-user` saxtalaşdırması verified JWT subject-i əvəz etmədi. Gateway mock şəbəkəsi hosted trafiki qadağan edir.
- Yad account snapshot/action üçün 403 aldı. Başqa user/seat action key-i rədd edildi. İki socket-in initial/private snapshot-larında yalnız öz əli vardı; public event-lərdə hands və account UUID yoxdur. Bu yoxlanmış serializer yollarında sızma tapılmadı; bütün gələcək protocol dəyişiklikləri üçün avtomatik təminat deyil.
- Ticket expiry, one-use replay, yanlış verified identity, təkrar ticket issuance və yeni session-un köhnəni əvəz etməsi yoxlandı.
- Eyni expectedVersion ilə paralel iki əməl: yalnız biri qəbul, digəri stale. Semantik retry duplicate oldu və ikinci receipt yaranmadı. Deadline-dən keçmiş əməl/alarm yarışı və təkrar alarm yalnız bir növbə irəlilətdi.
- Real SQLite `BEFORE INSERT events` fault trigger-i state və receipt yazılarından sonra transaction-ı abort etdi: state, request, event və alarm əvvəlki vəziyyətdə qaldı. Trigger götürüləndən sonra normal əməl uğurlu oldu. Yalnız JSON serialize testi deyil.
- Lokal workerd tam dayandırılıb eyni disk storage ilə yenidən yaradıldı: state, duplicate receipt və reconnect zamanı özəl əl bərpa olundu. Windows uzun SQLite yol məhdudiyyəti test storage üçün qısa 8.3 yol ilə həll edildi; production data-loss hadisəsi deyildi.
- Matç bitəndə `finalizations` cədvəlində bir row yarandı; duplicate retry ikinci row yaratmadı. Completed expiry cleanup bütün SQL-i sildi; sonrakı read 404 oldu və cədvəlləri yenidən yaratmadı.

Auth üçün istifadə olunan yanaşma [Supabase JWT sənədi](https://supabase.com/docs/guides/auth/jwts) ilə, SQL/hibernation modeli isə [Cloudflare SQLite storage](https://developers.cloudflare.com/durable-objects/api/sqlite-storage-api/) və [WebSocket hibernation](https://developers.cloudflare.com/durable-objects/best-practices/websockets/) API-ləri ilə tutuşdurulub. Bu sənədlər konkret layihənin canlı işləməsini sübut etmir.

## 5. Faktiki test nəticələri

Əvvəlki suite yenidən işləndi: **16/16 keçdi**. Yekun suite: **35 test, 35 keçdi, 0 failed, 0 skipped**. Köhnə 16 saxlanılıb; 19 yeni group: 6 differential, 9 DO reliability, 2 əlavə auth/security, 2 production gateway. `npm run check` keçir. Native build ayrıca Unreal oyun build-i deyil.

Differential group-lar: 32 deal/starter, 4 əl/redeal/score, 1,512 placement, 13 PASS/açılış/timer/first-response, 22 score/locked/carry/set/match və tie regression daxilində 3 uyğun manual/mandatory-lock müqayisəsi. Cəmi **1,586 uyğun müqayisə və 1 gözlənilən timeout fərqi** təsdiqləndi. Bunlar 1,587 ayrıca test case adı deyil, 6 test group-un daxili müqayisələridir. Tam parity və bütün mümkün oyun vəziyyətləri iddia edilmir.

Lokal Wrangler üzərində dörd fixture account-u real SQLite-backed DO matçını tamamladı: **678 qəbul edilmiş əməl, 23 raund, matchWins `[0,3]`, qalib komanda 1**, tie-gate rəddi 0. Bu matç tie bug-un əlavə sübutu deyil; onu deterministic fixture sübut edir. Production deal kriptoqrafik olduğuna görə tam simulyasiyanın nəticəsi hər icrada dəyişə bilər.

Real alarm smoke: 15 saniyəlik açılış deadline-dən sonra version **12→13**, masa **1 daş**, passed=true.

50 matç / 200 eyni vaxtda açılan lokal WebSocket: **50 create, 150 join, 650 sayılan qəbul edilmiş əməl, 50 duplicate retry, 50 stale rəddi, 50 qanunsuz əməl rəddi, 50 reconnect, paralel yarışda 1 qəbul/1 stale, 0 harness xətası**. Latency: move p50 **18.17 ms**, p95 **24.86 ms**, p99 **45.93 ms**; dörd client-ə public event propagation p50 **17.05 ms**, p95 **22.35 ms**, p99 **40.93 ms**. Ölçülmüş müddət **10.8811 saniyə**. `acceptedActions` counter yarışdakı əlavə bir qəbulu saymır; race ayrıca nəticədir.

Bu yük testi hər matçda bir əsas measured move edir, 50 tam matç deyil. Lokal loopback, eyni kompüter, fixture UUID-lər və hosted Auth bypass istifadə edir. Yük başlamazdan əvvəl təxminən 5 GB boş RAM vardı; batch ölçüsü 5 matçdır. Test serveri sonra dayandırılıb. WAN, Azərbaycan ISP-ləri, radio dəyişməsi, edge placement, billing və sustained kapasitet ölçülməyib. Snapshot/reconnect və event-count assertion-ları mövcuddur, bütün mümkün event ordering-i sübut etmir.

Machine-readable nəticələr `PHASE2_RESULTS.json`-dadır. `TEST_REPORT.md`-dəki Phase 1 16-test/yük ölçmələri tarixi qeyd kimi saxlanılıb; bu nəticələr aktualdır. Lokal environment: Node 24.19.0, npm 11.17.0, MSVC 14.44.35207, Wrangler 4.151.0. In-process reliability/gateway suite pinned Miniflare 4.20260730.0/workerd 2026-07-30 istifadə edir; Wrangler simulyasiyası October runtime/compatibility_date 2026-10-14 istifadə edir. Remote Cloudflare eyniliyi bununla təsdiqlənmir.

## 6. Dəyişmiş fayllar

Dəqiq Phase 2 siyahısı `PHASE2_CHANGED_FILES.md`-dədir. Bütün kod, fixture, dependency və sənəd dəyişiklikləri izolə olunmuş prototip daxilindədir. `node_modules`, `.wrangler`, `.verification` lokal byproduct-lardır və Git ignore olunur. Mövcud Git dirty vəziyyətindən əlavə staging/commit edilməyib.

## 7. Qalan production və pilot maneələri

1. **Abuse/cost control:** hesab üzrə match create, ticket/reconnect və HTTP action sürəti üçün global limit yoxdur. Socket limiti reconnect ilə yenilənə bilər; çox verified account və naməlum ID resurs sərf edə bilər. Account/edge quota, qapalı invitation/allowlist siyasəti və xərc monitorinqi pilotdan əvvəl lazımdır. Bir-user ticket limiti bütün room/account churn-u sərt dörd row ilə məhdudlaşdırmır.
2. **Canlı Auth:** real Supabase signing mode, JWKS rotation və dörd real account testi aparılmayıb. HS256 hər HTTP/ticket/upgrade üçün remote Auth çağırışı edir. Aktiv session təcili account ban/revocation-u avtomatik öyrənmir, token expiry-yə qədər etibar edir.
3. **Finalization:** yalnız lokal idempotent outbox var; Supabase delivery/retry/ack və unikal trusted RPC yoxdur. Yeddi günlük cleanup çatdırılmamış outbox-u da silə bilər. End-to-end statistika/mükafat exactly-once deyil; pilot real mükafat yazmamalıdır.
4. **Unreal parity:** timeout bug-u və təqdimat/connected-seat faza fərqləri qalır. GameMode engine runtime differential, real UE adapter və renderer yoxdur. Mövcud bug-un gələcək düzəlişi ayrıca təsdiq və Unreal regression tələb edir.
5. **Cloud reliability:** deployed hibernation, alarm retry/eviction, backup/restore, uzunmüddətli full-match yük, key rotation, observability və billing ölçülməyib. Lokal Miniflare restart cloud disaster recovery-ni sübut etmir.
6. **Protocol client:** WSS indi ticket ilə yanaşı Authorization header tələb edir. Gələcək Unreal client bunu dəstəkləməlidir; standart browser WebSocket API-si özbaşına header qura bilmir. Browser transport dəyişməsi bu tapşırıqda edilməyib.

## 8. Kiçik canlı pilot üçün tövsiyə

**Hazırkı vəziyyətdə canlı pilotu başlatmağı tövsiyə etmirəm.** Lokal prototip qayda və persistence yoxlamalarında irəliləyib, lakin ən azı qapalı giriş/abuse limitləri, real Auth konfiqurasiya sınağı və yuxarıdakı qayda/faza fərqlərinin qəbul edilmiş qərarı lazımdır. Bunlardan sonra ayrıca deploy icazəsi ilə az sayda dəvətli hesab üçün, real mükafat və statistika yazmadan backend pilotu məqsədəuyğundur. Unreal-ın dəyişdirilməsi və inteqrasiyası bu qərarla avtomatik icazələnmir. Production hazırlığı və tam Unreal uyğunluğu təsdiqlənmir.
