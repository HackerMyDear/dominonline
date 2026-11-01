# Azərbaycan — dörd hesab üçün real şəbəkə test planı

Bu plan hazırlanıb; real internet/Supabase testləri **icra edilməyib**. Unreal adapteri və Android paket tələb etmir. Standalone `scripts/pilot-probe.mjs` backend test vasitəsidir; hazırkı Unreal şəbəkəsinə bağlanmır.

## Hazırlıq

- İstifadəçi tərəfindən icazə verilən dörd test hesabı; hər hesabın öz mövcud Supabase login token-i. Server allowlist JWT `sub`-una əsaslanır, UUID string təkbaşına credential deyil.
- Dörd fərqli fiziki şəbəkə: ən azı iki fərqli Bakı ev ISP-si və iki mobil operator; mümkün olduqda Bakıdan kənarda bir yer. Eyni NAT-dan test də ayrıca qeyd edilir.
- Yeni pilot endpoint-i, private ingress qaydası və operator. Bütün kompüterlərdə saat sync. Protokolda WSS `Authorization` və `X-WebSocket-Ticket` header-ləri var; standart browser WebSocket API-si bunları sərbəst qura bilmir. Node probe və gələcək ayrıca təsdiqlənəcək Unreal client istifadə edə bilər.
- Eyni account üçün başqa matçda açıq socket olmasın. Bir active match, dörd approved account. Hər run-un operatoru və müddəti qabaqcadan qeyd edilsin.

## Token-i process yaddaşına daxil etmək

Token-i chat, əmr sətri literalı, fayl və ya transcript/log-da saxlamayın. Lokal PowerShell-də legitim test token-i maskalı daxil etmək nümunəsi:

```powershell
$pilotSecureToken = Read-Host 'Own Supabase access token' -AsSecureString
$pilotTokenPointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($pilotSecureToken)
try {
  $env:PILOT_ACCESS_TOKEN = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($pilotTokenPointer)
} finally {
  [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pilotTokenPointer)
  Remove-Variable pilotSecureToken, pilotTokenPointer
}
```

Probe JWT/ticket/hand-ləri output-a çıxarmır; error object-ləri stringify etmir. Müvəqqəti process environment yalnız test üçün istifadə edilir. Run sonunda `Remove-Item Env:PILOT_ACCESS_TOKEN -ErrorAction SilentlyContinue` edin.

## Bir matçı hazırlamaq

İlk hesab owner-dir. Hər tester öz token-i ilə əmrləri işlədər. Endpoint placeholder-i manual deploy-dən sonra real HTTPS URL ilə əvəz edin. `--allow-remote` tələb olunur; bu əmrlər burada icra edilməyib.

Owner seat 0 yaradır və hazır olur:

```powershell
node scripts/pilot-probe.mjs --base https://PILOT_HOST/ --allow-remote --create --seat 0 --ready --samples 2
```

Çıxışdakı `matchId` yalnız həmin dörd tester-ə ötürülür. Digər üç hesab ayrı token-lə join, seat 1/2/3 və ready edir:

```powershell
node scripts/pilot-probe.mjs --base https://PILOT_HOST/ --allow-remote --match MATCH_ID --join --seat 1 --ready --samples 2
```

Seat qiymətini hər tester üçün dəyişin. Dördü ready olduqdan sonra owner:

```powershell
node scripts/pilot-probe.mjs --base https://PILOT_HOST/ --allow-remote --match MATCH_ID --start --samples 20
```

Digər üç hesab setup flag-lərini təkrar vermədən həmin matçda parallel probe işlədə bilər:

```powershell
node scripts/pilot-probe.mjs --base https://PILOT_HOST/ --allow-remote --match MATCH_ID --samples 20
```

Probe 2 saniyə aralı application `ping/pong` RTT-si, HTTP RTT-si, public event sayı və version gap sayı verir. Private əl və access token göstərmir. Avtomatik server timer-ləri real gedişlər edəcək. Probe interaktiv oyun client-i və tam matç validator-u deyil; manual insan gedişi/renderer testi bundan ayrı lazımdır. Yeni ready/start flag-i eyni state-də təkrarlamaq `no_state_change`/`invalid_phase` verə bilər.

## Ölçmələr və qəbul meyarları

Hər tester üçün tarix/saat, yalnız tester ordinalı (1–4), şəhər, ISP/operator, Wi-Fi/4G/5G, run müddəti, HTTP sample sayı, WS RTT sample sayı, p50/p95/max, socket connect vaxtı və reconnect vaxtı qeyd edin. JWT, ticket, UUID, IP, raw snapshot və əl siyahısı evidence-ə daxil edilmir. Probe-də HTTP kiçik sample count-dur; statistik sabit p95 üçün ayrı uzun run-da kifayət qədər nümunə toplanmalıdır.

Təklif edilən pilot qəbul hədəfləri — **ölçülmüş nəticə deyil**:

- Hər account-da ən azı 100 WS RTT nümunəsi bir neçə run üzrə; ən azı 95% RTT <500 ms, p95 <750 ms, davamlı timeout olmasın. RTT application+server processing+network cəmidir, tək radio latency deyil.
- Authorized 4/4 connect; digər valid account 403; imza/expiry problemi 401; 2-ci active match 429.
- Qanuni açılış, səhv turn, PASS, timer, round/set nəticələri əvvəlki deterministic rule suite ilə eyni olmalıdır. İnteqrasiya olunmamış Unreal renderer barədə parity iddia etməyin.
- Event `stateVersion` monoton irəliləyir. Gap varsa HTTP/WS snapshot ilə sync olunur; reconnect-dən sonra rəqib əli görünmür. Probe gap sayını bildirir, özü bütün gameplay state-i yenidən qurmur.
- Server-side acceptance→receive müddətini ayrıca clock-offset metodu ilə ölçün. `Date.now()-serverTime`-ı sync/offset olmadan network latency kimi təqdim etməyin. p50/p95 üçün sample sayını və clock uncertainty-ni göstərin.

## Reconnect matrisi

1. Graceful close → fresh ticket → same match connect. Eyni hesabdan köhnə session niyyəti rədd edilir.
2. Process/TCP qəfil kəsilir; Wi-Fi-dən mobilə keçilir; 5 və 20 saniyəlik offline fasilə. Fresh signed JWT + ticket ilə reconnect edin. Server eyni matçda köhnə lease-i əvəz edə bilir; köhnə session artıq snapshot/action ala bilməməlidir.
3. Başqa matça eyni account ilə parallel connection 429 almalıdır; eyni matçda yeni connection köhnəni əvəz edir. Bir active authenticated lease saxlanılır; closing TCP handshakes müvəqqəti üst-üstə düşə bilər.
4. Token expiry və yenilənmiş login token-i; 401/4001-dən sonra refresh + yeni ticket. Ticket-issuing JWT köhnədirsə onun expiry-si də tətbiq olunur.
5. Bir neçə sürətli reconnect cəhdi: 6/min və 20/hour limitlərinə görə 429/backoff; normal tester bunu sonsuz loop-a çevirməməlidir. 5→10→20 saniyə exponential backoff, `Retry-After` varsa ona əməl edin.
6. Eyni ticket-in parallel replay-i: yalnız bir upgrade. Gecikmiş duplicate move eyni ID ilə idempotent; yeni ID/stale version rədd edilir. Köhnə snapshot replay-i başqa hesabın əlini vermir.

Reconnect üçün hədəf bağlantı mövcud olduqdan sonra <10 saniyədə authenticated snapshot-dır; mobile radio/NAT hərəkəti üçün ayrıca ölçün. TCP close handshake müddətini application recovery ilə qarışdırmayın. Probe-ni yenidən başlatmaq yalnız backend ölçməsidir; Android app resume/suspend bu mərhələdə yoxlanmır.

## Dayandırma meyarları

Private məlumat sızması, unauthorized access, iki active lease, state/version pozulması, təkrar finalization, təkrarlanan 5xx, quota həddinə sürətli yaxınlaşma və ya operatorun qayda nəticəsinə etirazı olduqda pilotu deaktiv edin. `MANUAL_PILOT_DEPLOYMENT.md` rollback proseduru tətbiq edilir. İnternet ölçmələri lokal Phase 2/3 nəticələri ilə ayrıca saxlanmalıdır.
