# Supabase autentifikasiya hazırlığı

**Phase 4 yeniləməsi:** bu auth hazırlığından sonra ilk deaktiv Cloudflare deploy açıq istifadəçi icazəsi ilə tamamlanıb; `PILOT_ENABLED=false` saxlanılır. Faktiki status [PHASE4_DISABLED_DEPLOYMENT.md](PHASE4_DISABLED_DEPLOYMENT.md) sənədindədir. Aşağıdakı deploy edilməməsi qeydləri əvvəlki auth hazırlığı mərhələsinə aiddir. Real istifadəçi JWT-si ilə uçdan uca test hələ qalıb.

Tarix: 15 oktyabr 2026. Bu mərhələ lokal konfiqurasiya və yalnız oxuma yoxlamalarıdır. Cloudflare deploy, secret upload, billing dəyişikliyi və Supabase production yazısı edilməyib.

## Hazır konfiqurasiya

Deploy üçün nəzərdə tutulan izolə olunmuş fayl: `wrangler.pilot.local.jsonc`. Bu fayl Git ignore olunur və `wrangler.pilot.example.jsonc` əsasında yaradılıb.

- Worker adı: `dominonline-secure-pilot`.
- Cloudflare account ID: `2626ba6ac36db4e82f6338fb8b4b56d3`; əvvəl təsdiqlənmiş `poslandika.workers.dev` hesabına bağlanıb.
- Public Supabase URL: `https://cgrwidizrbruqaturueb.supabase.co`.
- Project ref: `cgrwidizrbruqaturueb`.
- Public publishable key: mövcud `Config/DefaultAccount.ini` faylındakı `PublishableKey` dəyərindən götürülüb. Dəyər bu sənəddə təkrarlanmır.
- `PILOT_MAX_ACTIVE_MATCHES="1"`, raw observability deaktivdir.
- `MATCHES → MatchDurableObject`, `PILOT_GUARD → PilotGuard`; `v1` və `v2-pilot-guard` SQLite migrations saxlanılıb.

`wrangler.jsonc`, `wrangler.pilot.example.jsonc` və `.dev.vars.pilot.example` public Supabase placeholder-ləri saxlayan ümumi şablonlardır. Hazırlanmış pilot üçün gələcəkdə məhz `--config wrangler.pilot.local.jsonc` seçilməlidir.

## JWT doğrulama parametrləri

Mövcud `src/auth/SupabaseTokenVerifier.ts` issuer və JWKS ünvanını `SUPABASE_URL` əsasında yaradır; ayrıca, istifadə olunmayan env dəyişənləri əlavə edilməyib. Yeni lokal konfiqurasiya ilə faktiki ünvanlar:

- Issuer: `https://cgrwidizrbruqaturueb.supabase.co/auth/v1`.
- Tələb edilən access-token audience: `authenticated`.
- Tələb edilən role: `authenticated`.
- JWKS: `https://cgrwidizrbruqaturueb.supabase.co/auth/v1/.well-known/jwks.json`.
- Hazırkı ES256 açarın `kid`-i: `34eef361-356e-42a0-b73a-25bfa956bce0`; Dashboard statusu **Current**.
- HS256 üçün server doğrulaması: `https://cgrwidizrbruqaturueb.supabase.co/auth/v1/user`.

ES256/RS256 imzası `jose` və real layihənin public JWKS-i ilə yoxlanır. Asimmetrik tokenlərdə boş/yox `kid` rədd edilir; `kid` rəsmi JWKS-də uyğun açarı seçməlidir. Naməlum `kid`, yanlış imza və ya JWKS problemi HS256 yoxlamasına fallback etmir. Token daxilindəki `jku`/`jwk` verifier-in etibar mənbəyini dəyişmir. Hazırkı `kid` source-da tək icazəli açar kimi sabitlənməyib: normal rotasiyada rəsmi JWKS-dəki uyğun yeni açar işləyə bilər.

Əvvəlki HS256 açarı Dashboard-da **Previous** statusundadır. Onunla verilmiş, vaxtı bitməmiş sessiyalar ola biləcəyi üçün mövcud təhlükəsiz keçid qolu saxlanılıb: yalnız HS256 tokeni təqdim edildikdə public publishable key və yalnız yaddaşda olan bearer token ilə Supabase Auth `/user` yoxlaması aparılır. Yalnız Auth həmin tokeni qəbul etdikdə, qaytarılan user ID `sub` ilə eyni olduqda və issuer/audience/role/expiration yoxlamaları keçdikdə giriş verilə bilər. Auth tokeni rədd etdikdə və ya əlçatan olmadıqda giriş bağlı qalır. Keçid qolunun çıxarılması real sessiya ehtiyacı yoxlanandan sonra ayrıca qiymətləndirilməlidir; token ömrü və keçid bitmə vaxtı təxmin edilməyib.

Bu dizayn üçün Supabase JWT signing secret, private key və service-role key lazım deyil. Yanlış issuer/audience/role, vaxtı bitmiş və ya etibarsız imza rədd edilir; Auth problemi zamanı doğrulama fail-closed qalır.

## Real layihədə yalnız oxuma nəticələri

- `GET /auth/v1/settings`: HTTP 200; Unreal layihəsindəki public key bu layihə tərəfindən qəbul edildi.
- `GET /auth/v1/.well-known/openid-configuration`: HTTP 200; issuer və `jwks_uri` yuxarıdakı ünvanları təsdiqlədi. Metadata RS256, HS256 və ES256 dəstəyini elan edir; bu siyahı hazırkı signing mode deyil.
- `GET /auth/v1/.well-known/jwks.json` yenidən yoxlandı: HTTP 200; `kid=34eef361-356e-42a0-b73a-25bfa956bce0`, `alg=ES256`, `kty=EC`, `crv=P-256` uyğun gəlir.
- **Aktiv production imzalama rejimi: ES256, Current. Əvvəlki HS256: Previous.** Lifecycle statuslarının mənbəyi istifadəçinin 15 oktyabr 2026 tarixində Supabase Dashboard-da şəxsən yoxlayıb verdiyi son təsdiqdir. Public JWKS açarın mövcudluğunu və alqoritmini ayrıca təsdiqləyir; bu, real istifadəçi JWT-sinin yoxlanması kimi təqdim edilmir.
- Real istifadəçi access tokeni əldə edilməyib, fayla yazılmayıb və terminala çıxarılmayıb. Buna görə real tokenin audience/role/sub və imza uyğunluğu hələ canlı təsdiqlənməyib.

## Deaktiv vəziyyət və secret-lər

`config/pilot-authorized.local.json` dəyişdirilməyib: əvvəl verilən dörd unikal UUID və `PILOT_ENABLED="false"` qorunub. Bu lokal siyahı avtomatik deploy olunmur.

Production Wrangler vars-a `PILOT_ENABLED`, `PILOT_ALLOWLIST` və `PILOT_IP_HASH_KEY` daxil edilməyib. Mövcud policy yalnız literal `"true"` olduqda pilotu açır; enable binding-in yoxluğu da deaktiv (`false`) deməkdir. Buna görə ilk, secret-siz deploy-da `/matches` girişləri 503 `pilot_disabled` qaytarmalıdır. `/health` liveness yoxlaması açıq qalır.

Gələcək ayrıca icazəli mərhələdə `PILOT_ALLOWLIST`, təsadüfi `PILOT_IP_HASH_KEY` və `PILOT_ENABLED=false` Wrangler Worker secrets vasitəsilə stdin-dən ötürülməlidir; literal secret-lər komanda sətrinə, source-a və adi config faylına yazılmamalıdır. Bu mərhələdə secret yaradılmayıb və upload edilməyib.

## İstifadəçi iştirakı və qalan yoxlamalar

1. Aktiv signing mode üçün Dashboard yoxlaması tamamlanıb: **ES256 Current**, əvvəlki **HS256 Previous**. Rəsmi JWKS təsdiqlənmiş ES256 `kid`-i qaytarır. Keçid HS256 qolu yalnız təqdim edilən HS256 tokenlərinə Auth `/user` doğrulaması tətbiq edir. Açar rotasiyası və ya migration edilməyib.
2. Pilot aktivləşdirilməzdən əvvəl legitim login-dən alınan tokenlə real doğrulama və dörd UUID-nin həmin layihədəki hesablara aidliyi yoxlanmalıdır. Token chat-a və fayla göndərilməməlidir; mövcud probe onu proses mühitindən qəbul edir. Bu yoxlama hazırda aparılmayıb.
3. İlk **deaktiv** deploy üçün ayrıca istifadəçi icazəsi lazımdır. Aktiv signing mode artıq istifadəçinin Dashboard təsdiqi əsasında qeyd edilib; real istifadəçi tokeni ilə hosted Auth doğrulaması aktiv pilot üçün açıq məsələ olaraq qalır.
4. Aktivləşdirmədən əvvəl `MANUAL_PILOT_DEPLOYMENT.md` sənədindəki private ingress, quota, monitoring və rollback şərtləri tamamlanmalıdır. Cloudflare billing planının ayrıca API oxunması əvvəlki mərhələdə məhdud OAuth icazələri ilə 403 verib; bu məsələ həll olunmuş kimi təqdim edilmir.

## Lokal yoxlamalar və ilk deploy qərarı

- `npm.cmd run check`: keçdi.
- `npm.cmd run pilot:check`: keçdi; production bundle-da test import-u yoxdur.
- `npm.cmd run pilot:check -- wrangler.pilot.local.jsonc`: keçdi.
- `npm.cmd test`: bütün 60 test keçdi; HS256 `/user`, ES256/RS256 imzası, issuer/audience/role/expiry, allowlist, fail-closed, rate limits, SQLite və WebSocket testləri daxildir. Üç yeni test `kid` seçimini və rotasiyanı, token daxilindəki yad key URL-lərinin etibarsızlığını, JWKS xətasında HS256 fallback edilməməsini və Previous HS256 tokeninin yalnız Auth qəbul etdikdə keçməsini yoxlayır. JWT-lər lokal sintetik test tokenləridir. Native differential harness yalnız backend test çıxışlarını yaradır; Unreal source-u dəyişdirmir və Unreal/Android build-i yaratmır.
- `wrangler deploy --dry-run --config wrangler.pilot.local.jsonc --outdir .pilot-dist`: yalnız lokal bundle və binding yoxlaması keçdi; upload/deploy edilmədi.
- Hazırlanmış real public konfiqurasiya ilə əlavə lokal smoke yenidən keçdi: enable binding həm yox ikən, həm `false` ikən 10 HTTP sorğusu və 2 real WebSocket handshake cəhdi 503 `pilot_disabled` verdi; `/health` 200 qaldı. Runtime-dan xarici şəbəkəyə çıxış bloklandı, real istifadəçi tokeni istifadə edilmədi. Handshake yoxlaması `ws` client-i ilə aparıldı.

**Konfiqurasiya və lokal yoxlamalar baxımından ilk deaktiv deploy üçün hazırdır.** Deploy icazəsi verilməyib və deploy aparılmayıb. Bu qərar aktiv pilot, real Supabase user JWT doğrulaması və ya production şəbəkə qəbul testi üçün GO deyil. Real ES256 istifadəçi JWT-si ilə uçdan uca yoxlama, dörd hesabın real login doğrulaması və mümkün HS256 keçid sessiyalarının ehtiyacı ayrıca qalan testlərdir.

Rəsmi izahlar: [Supabase JWT signing keys](https://supabase.com/docs/guides/auth/signing-keys), [JWT verification](https://supabase.com/docs/guides/auth/jwts), [public API keys](https://supabase.com/docs/guides/getting-started/api-keys).
