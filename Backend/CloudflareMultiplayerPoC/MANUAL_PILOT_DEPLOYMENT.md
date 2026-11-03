# Qapalı pilot — manual deploy və rollback

**Phase 5.1 yeniləməsi:** əvvəlki Phase 3/4 deaktiv versiyalarında alarm data-preservation qüsuru var. Onları həmin zəmanət üçün rollback hədəfi seçməyin. Lokal düzəliş, gələcək yeni deaktiv versiyanın qeydə alınması və timer resume qaydası üçün [PHASE51_ROLLBACK_FIX.md](PHASE51_ROLLBACK_FIX.md) və [PHASE5_OPERATOR_RUNBOOK.md](PHASE5_OPERATOR_RUNBOOK.md) əsas götürülsün. Aşağıdakı köhnə Phase 3 rollback placeholder-i bu düzəlişi saxlayan **yeni, ayrıca deploy olunmuş və yoxlanmış** versiya ilə əvəz edilməlidir. Bu mərhələdə cloud yazısı aparılmayıb.

**Phase 4 yeniləməsi:** ilk deaktiv deploy və üç Worker secret binding-inin tətbiqi açıq istifadəçi icazəsi ilə tamamlanıb. Canlı nəticələr, aktiv deaktiv versiya ID-si və qalan bloklayıcılar [PHASE4_DISABLED_DEPLOYMENT.md](PHASE4_DISABLED_DEPLOYMENT.md) sənədindədir. Aşağıdakı “icra edilməyib” qeydləri ilkin hazırlıq mərhələsinin tarixçəsidir; canlı pilotun aktivləşdirilməsinə icazə verilmir.

Tarix: 15 oktyabr 2026. **Bu təlimat hazırlandı, canlı əmrlər icra edilmədi.** Cloudflare Worker/namespace yaratmaq, secret yazmaq, pilotu aktivləşdirmək və rollback etmək canlı infrastruktur dəyişiklikləridir. Aşağıdakı canlı addımlar üçün ayrıca açıq istifadəçi təsdiqi lazımdır. Billing/plan dəyişməsi bu təlimata daxil deyil. Mövcud Unreal multiplayer və Supabase cədvəlləri dəyişmir.

## A. Lokal hazırlıq — canlı dəyişiklik etmir

15 oktyabr 2026 hazırlıq yeniləməsi: Cloudflare hesab girişi tamamlanıb və `wrangler.pilot.local.jsonc` mövcud Unreal public Supabase məlumatları ilə hazırlanıb. Faylı yenidən kopyalayıb əvəz etməyin. Issuer/JWKS üzrə yalnız oxuma nəticələri və istifadəçinin Dashboard-da təsdiqlədiyi aktiv **ES256 Current**, əvvəlki **HS256 Previous** rejimi [SUPABASE_AUTH_SETUP.md](SUPABASE_AUTH_SETUP.md) sənədindədir. ES256 `kid`: `34eef361-356e-42a0-b73a-25bfa956bce0`; rəsmi JWKS ilə uyğunluğu yoxlanıb. Real istifadəçi JWT doğrulaması hələ aparılmayıb. Hələ heç bir deploy və secret upload edilməyib.

Prototip qovluğunda Windows + Node 24 + MSVC ilə:

```powershell
npm ci
npm run check
npm test
npm run pilot:check
```

İstifadəçi tərəfindən verilən dörd UUID `config/pilot-authorized.local.json`-dadır. Fayl Git ignore olunur; UUID-lər token deyil və source/bundle-a daxil edilmir. `config/pilot-authorized.example.json` və `.dev.vars.pilot.example` boş, deaktiv şablonlardır. Real JWT, password, signing secret və service-role key bu fayllara yazılmamalıdır.

Şablondan yeni, izolə olunmuş Worker konfiqurasiyası yaradın; mövcud lokal faylı əvəz etməyin:

```powershell
if (Test-Path -LiteralPath wrangler.pilot.local.jsonc) { throw 'Pilot config already exists; inspect it before editing.' }
Copy-Item -LiteralPath wrangler.pilot.example.jsonc -Destination wrangler.pilot.local.jsonc
```

`wrangler.pilot.local.jsonc` daxilində `name`-i ayrı pilot adı olaraq saxlayın; mövcud production Worker adı və routing-i ilə qarışdırmayın. `SUPABASE_URL`-i həmin dörd hesabın həqiqi layihəsinə, `SUPABASE_PUBLISHABLE_KEY`-i həmin layihənin public publishable key-inə dəyişin. Placeholder-lar canlı yoxlama üçün yararsızdır. Bunlar public konfiqurasiyadır; secret/service-role/signing key istifadə etməyin.

Dəqiq public variables:

- `SUPABASE_URL`: `https://<real-project>.supabase.co`, query/hash və credentials olmadan.
- `SUPABASE_PUBLISHABLE_KEY`: həmin layihənin public publishable key-i.
- `PILOT_MAX_ACTIVE_MATCHES`: **`1`**. Parser yalnız 1 və ya 2-ni qəbul edir; dörd oyunçulu pilotda 1 saxlanmalıdır.

Dəqiq server secret/config bindings:

- `PILOT_ALLOWLIST`: dörd UUID-nin JSON array string-i. Boş array bütün hesabları rədd edir; wildcard yoxdur.
- `PILOT_IP_HASH_KEY`: ən azı 32 təsadüfi simvol; IP-nin fixed bucket HMAC-ı üçün. Auth JWT imzası üçün istifadə edilmir.
- `PILOT_ENABLED`: yalnız literal `true` pilotu açır. Yoxdursa, `false`-dırsa və ya başqa dəyərdirsə sistem deaktivdir. Production vars-a yazmayın; secret binding kimi idarə olunur ki, build-in deaktiv default-u dəyişməsin.

DO bindings: `MATCHES → MatchDurableObject`, `PILOT_GUARD → PilotGuard`. Migrations: `v1` SQLite Match sinfi; `v2-pilot-guard` SQLite Guard sinfi. Guard yalnız private service binding üzərindən çağırılır; onun idarəetmə endpoint-i public Worker routing-ində yoxdur. SQLite Free plan imkanını hesabınızda ayrıca yoxlayın. Dəyişmiş konfiqurasiyanı lokal yoxlayın:

```powershell
npm run pilot:check -- wrangler.pilot.local.jsonc
```

Build guard `src/worker.ts` tələb edir, test import-larını və bypass marker-lərini rədd edir. Production raw observability deaktiv qalmalıdır. `wrangler.test.jsonc`-i deploy etməyin: normal deploy build-i bloklanır. Lokal fixture yalnız əlavə arqument qəbul etməyən `npm run fixture:dev` wrapper-i ilə açılır və loopback `dev --local` işləyir.

## B. Canlı addımlar — yalnız ayrıca təsdiqdən sonra

1. Cloudflare hesabının istifadəçi tərəfindən seçildiyini, mövcud planın uyğunluğunu, başqa Worker-lərin quota istifadəsini və private ingress/edge qorumasını yoxlayın. Pullu plan tələb olunursa **dayanın** və ayrıca qərar alın. Public internet hücumu Worker/Guard request quota-sını sərf edə bilər; app rate limiti billing hard cap deyil.
2. Ayrı pilot Worker adını istifadə edin. Cloudflare auth setup-u lazım olduqda `npx wrangler login` və hesabı yoxlamaq üçün `npx wrangler whoami` istifadə edin. Bu əmrlər bu tapşırıqda icra edilməyib.
3. Operator üçün private giriş siyasəti və metric müşahidəsi hazırlanmalıdır. `workers.dev` endpoint-inə zone WAF qaydasının avtomatik tətbiq olunduğunu fərz etməyin. Mövcud hesab imkanlarını yoxlayın; yeni ödənişli təhlükəsizlik xidməti yaratmayın. Dörd hesabdan başqa heç kimin backend access almadığı test edilməlidir.
4. İlk deploy-u **deaktiv** edin. Secret-lər hələ yoxdur; auth/create/join/action/ticket/upgrade girişləri 503 almalıdır. Bu əmr Worker və SQLite namespace-ləri yarada bilər:

```powershell
npx wrangler deploy --config wrangler.pilot.local.jsonc
```

5. Aşağıdakı secret-ləri həmin izolə olunmuş Worker-ə yerləşdirin. UUID array-ni tokenə çevirməyin; yalnız server konfiqurasiyasıdır. Secret-ləri əmr sətrində literal yazmayın və terminal output-a çıxarmayın:

```powershell
$pilotAuthorizations = Get-Content -LiteralPath config/pilot-authorized.local.json -Raw | ConvertFrom-Json
ConvertTo-Json -InputObject @($pilotAuthorizations.PILOT_ALLOWLIST) -Compress | npx wrangler secret put PILOT_ALLOWLIST --config wrangler.pilot.local.jsonc

$pilotRandomBytes = New-Object byte[] 32
[System.Security.Cryptography.RandomNumberGenerator]::Fill($pilotRandomBytes)
[Convert]::ToHexString($pilotRandomBytes) | npx wrangler secret put PILOT_IP_HASH_KEY --config wrangler.pilot.local.jsonc
Remove-Variable pilotRandomBytes

'false' | npx wrangler secret put PILOT_ENABLED --config wrangler.pilot.local.jsonc
npx wrangler versions list --config wrangler.pilot.local.jsonc
```

6. Deaktiv Phase 3 version ID-ni rollback üçün qeyd edin. `/health` yalnız liveness-dir, pilot GO göstəricisi deyil. Authenticated `POST /matches`-in 503 `pilot_disabled` verdiyini təsdiqləyin. Raw request/header/body log-ları açmayın.
7. Real Supabase layihəsinin signing mode-u, issuer/JWKS və dörd hesabın UUID-si read-only olaraq yoxlanmalıdır. JWT-lər legitim mövcud login-dən əldə edilir. Auth/table settings dəyişməyin. Asymmetric token-lər public JWKS ilə yoxlanır; legacy HS256 üçün server `/auth/v1/user`-a müraciət edir. Hosted Auth və real JWT testləri bu mərhələdə yerinə yetirilməyib.
8. Private ingress, rollback version-u, account quotası, operator və dört tester hazır olduqdan sonra **pilot activation üçün ayrıca təsdiq** alın. Aktivləşdirmə:

```powershell
'true' | npx wrangler secret put PILOT_ENABLED --config wrangler.pilot.local.jsonc
```

9. `REAL_NETWORK_TEST_PLAN.md` üzrə dörd hesabı yoxlayın. Allowlist xaricində valid JWT üçün 403; unsigned header üçün 401; artıq matç və sürət üçün 429; digər hesabın əl məlumatı üçün 403 olmalıdır. İmzalı JWT testini yalnız UUID string göndərməklə əvəz etməyin.
10. `PILOT_MONITORING.md` hədlərini müşahidə edin. Secret upload/version update-dən sonra deaktiv statusu yoxlamadan pilotu yenidən açmayın. Statistika, coin, XP, leaderboard və real mükafat Supabase yazıları bu pilotun məqsədi deyil.

## C. Rollback və fövqəladə dayandırma

Əvvəl tətbiq girişini bağlayın, tester-lərin client-lərini dayandırın və yeni request-lərin 503 olduğunu yoxlayın:

```powershell
'false' | npx wrangler secret put PILOT_ENABLED --config wrangler.pilot.local.jsonc
```

Əvvəlki **Phase 3**, eyni DO sinifləri/migrations və SQLite schema ilə uyğun version-u seçin:

```powershell
npx wrangler versions list --config wrangler.pilot.local.jsonc
npx wrangler rollback <RECORDED_DISABLED_PHASE51_VERSION_ID> --config wrangler.pilot.local.jsonc --message 'Pilot stopped after failed verification'
```

Placeholder-i real qeydə alınmış version ID-si ilə dəyişmək lazımdır. Rollback-dən sonra `PILOT_ENABLED=false`-ı yenidən tətbiq edib 503-ü yoxlayın: köhnə versiyanın secret/binding vəziyyətinin avtomatik təhlükəsiz olacağını fərz etməyin. İlk pilotda Phase 2-yə rollback etməyin — orada bu allowlist və Guard yoxdur.

Cloudflare rollback SQLite məlumatlarını geri çevirmir; DO lifecycle/migration dəyişməsi əvvəlki versiyaya rollback-i bloklaya bilər. Buna görə v2 Guard olan deaktiv başlanğıc versiyası saxlanmalıdır. Namespace/migration/SQLite cədvəllərini silərək rollback etməyin. [Cloudflare rollback məhdudiyyətləri](https://developers.cloudflare.com/workers/versions-and-deployments/rollbacks/).

Şəbəkə bağlanarkən köhnə TCP socket bir müddət CLOSING qala bilər. Server session/lease fence köhnə socket-in authenticated əməl etməsini rədd edir; tam remote close/drain davranışı ayrıca test edilməlidir. TTL cleanup və alarm-lar saxlanır. Manual alarm trigger, storage edit/delete və resurs ləğvi ayrıca canlı dəyişiklikdir və bu təlimat onları avtomatik icazələndirmir.

**Burada dayanırıq:** heç bir deploy, secret upload, billing və ya canlı Supabase dəyişikliyi aparılmayıb.

## D. Bütün hesablar üçün açıq rejim (2026-11-04)

- `PILOT_OPEN_ACCESS` secret-i literal `true` olanda daxil olmuş hər Supabase hesabı onlayn oyuna buraxılır. Bu halda `PILOT_ALLOWLIST` nəzərə alınmır. Secret silinsə və ya başqa dəyər alsa, sistem allowlist rejiminə qayıdır.
- `PILOT_MAX_ACTIVE_MATCHES` 1–50 aralığını qəbul edir. Production-da dəyəri 20-dir. Bütün oyunçular üçün gündəlik limit 500 yeni otaqdır.
- Otaq siyahısı ən çox 2 qoşula bilən otaq qaytarır, çünki buraxılmış klientlər daha uzun siyahını rədd edir. Klient yenilənəndən sonra bu limit artırıla bilər.
- Secret-ləri `printf 'true' | wrangler secret put …` ilə yaz. PowerShell `'true' |` dəyərin sonuna sətir sonu əlavə edir və secret `true` kimi tanınmır.
- Deploy `efb08dd6-ac0e-4f3f-9a8a-7a6f3440a887`-dir (masa əşyaları və açıq rejim). Ondan əvvəlki versiya `51eb54af-e617-4125-b2ff-0e979cef81d3`-dir.
- Açıq rejimi geri almaq üçün: `wrangler secret delete PILOT_OPEN_ACCESS --config wrangler.pilot.local.jsonc`.
