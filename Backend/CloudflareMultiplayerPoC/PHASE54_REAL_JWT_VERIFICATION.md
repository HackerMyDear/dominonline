# Phase 5.4 — real Supabase JWT üçün təhlükəsiz lokal yoxlama

15 oktyabr 2026, Bakı. **Lokal iş axını: PASS. Real hesab testi: BLOCKED — operator girişi gözlənilir.** Sintetik nəticələr real production JWT yoxlaması kimi təqdim edilmir. Cloudflare gameplay aktivləşdirilməyib; `PILOT_ENABLED=false` və mövcud dörd UUID dəyişdirilməyib.

## Gizli girişdən sonrakı `credentials_invalid` xətasının düzəlişi

Operator e-poçt/parol üsulunu təsdiqlədi və düzgün girişdən sonra lokal `credentials_invalid`, `realJwtTested=false` nəticəsini bildirdi. Səbəb **lokal stdin encoding qüsurudur**: bu Windows PowerShell/.NET Framework mühitində `Process.Start()` child stdin üçün konsolun UTF-8 encoding-indən AutoFlush writer yaradır və ilk JSON simvolundan əvvəl **EF BB BF** BOM yaza bilir. Köhnə receiver `JSON.parse(buffer.toString('utf8'))` istifadə etdiyindən BOM-u rədd edir və parse xətasını ümumi `credentials_invalid` kimi göstərirdi. Bu yol Supabase Auth sorğusundan əvvəldir; cavab parolun Supabase tərəfindən səhv sayıldığını göstərmirdi.

Səbəb yalnız sintetik düzgün formalı girişlə təkrarlandı: köhnə writer üçün `utf8Bom=true`, `jsonParsed=false`. Layihə URL-i və public key-in Unreal/Wrangler uyğunluğu yenidən yoxlanıb; istifadə olunan rəsmi password endpoint-i dəyişdirilməyib. İstifadəçinin parolu/tokeni oxunmayıb və onun adından təkrar login edilməyib.

Düzəliş:

- `pilot-login-input.ps1` child proses **başlamazdan əvvəl** BOM-suz strict UTF-8 seçir. .NET Framework-də olmayan `StandardInputEncoding` əvəzinə konsol input encoding-i yalnız start müddətində dəyişdirilir və dərhal bərpa edilir. Sonra JSON byte-ları birbaşa daxili stdin kanalına yazılır; konsolun OEM/ANSI code page-i parolu dəyişdirmir.
- Node receiver strict UTF-8 decoder istifadə edir; əvvəlki writer-dən gələn bir leading BOM-u qəbul edir, zədələnmiş UTF-8-i rədd edir. Parola trim/normalization tətbiq edilmir.
- `credential_transport_invalid`, `credential_input_too_large`, `email_format_invalid`, `password_input_invalid` ayrı lokal səbəblərdir. Auth rəddi ayrıca `login_rejected_or_additional_auth_required` qalır.
- Normal child report-da `authRequestSent` boolean-ı sorğunun başladılıb-başladılmadığını göstərir. Heç bir input dəyəri, uzunluğu, credential hash-i və ya server error mətni çıxarılmır.
- Əvvəlki interaktiv smoke yalnız səhv sintetik e-poçt vermişdi; ümumi error kodu parse xətasını format xətasından ayırmadığından qüsuru tutmamışdı. Yeni testlər düzgün formalı və Unicode daxil olan məlumatın tam PowerShell → stdin → Node gediş-gəlişini yoxlayır.

Operatorun növbəti addımı aşağıdakı **eyni əmri öz terminalında yenidən işlətməkdir**. Agent real login etməyib; nəticə hələ pending/BLOCKED olaraq saxlanılır. Yalnız sanitizasiya olunmuş JSON paylaşılmalıdır.

## Operatorun işlədəcəyi əmrlər

Windows-da özünüzün idarə etdiyi adi, interaktiv PowerShell terminalını açın. E-poçt və parolu chat-a, əmr sətrinə, skriptə, `.env`-ə və ya fayla yazmayın. Bu əmrlərdə heç bir credential yoxdur:

```powershell
Set-Location -LiteralPath 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Backend\CloudflareMultiplayerPoC'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-pilot-login.ps1
```

1. `E-poct (gizli)` sorğusunda dörd əvvəlcədən təsdiqlənmiş pilot hesabından **öz hesabınızın qeydiyyat e-poçtunu** daxil edib Enter basın. Yazılan simvollar göstərilmir.
2. `Parol (gizli)` sorğusunda həmin hesabın **mövcud parolunu** daxil edib Enter basın. Simvollar və parol uzunluğu göstərilmir. Backspace işləyir; Esc və Ctrl+C ləğv edir.
3. Alət lokal input yoxlamaları keçdikdən sonra bir normal Supabase login cəhdi edir və yalnız sanitizasiya olunmuş JSON nəticəsini stdout-a çıxarır. `authRequestSent=false` lokal dayanmaya, `true` isə Auth sorğusunun başladılmasına işarədir. Promptlar stderr-dədir; e-poçt, parol, access/refresh token, UUID, user profile və authorization header çıxarılmır.
4. Lazım gələrsə yalnız bu JSON nəticəsini paylaşın. `PASS` bir real hesabın lokal JWT/allowlist yoxlamasının keçdiyini bildirir. `FAIL` təhlükəsizlik yoxlamasının rəddini, `BLOCKED` isə giriş və ya texniki önşərtin tamamlanmadığını bildirir. Exit code müvafiq olaraq 0, 1, 2-dir.

Giriş məlumatlarını Codex tool/exec sorğusuna daxil etməyin. Skript sizin öz terminalınızda interaktiv işləməlidir. Redirect/pipeline vasitəsilə credential qəbul edilmir. Hazırda heç bir real hesab credential-ı əldə edilməyib və Auth login sorğusu icra edilməyib.

## Giriş üsulu və sərhədlər

Mövcud Unreal kodunda `DominonlineAccountServices.cpp` login üçün `POST /auth/v1/token?grant_type=password`, `DominonlineAccountTypes.cpp` isə `email` və `password` JSON sahələrindən istifadə edir. Yeni lokal alət məhz bu mövcud üsulu təkrarlayır. Bu, [rəsmi Supabase Auth REST API](https://github.com/supabase/auth/blob/master/openapi.yaml) və [parol ilə giriş sənədi](https://supabase.com/docs/guides/auth/passwords) ilə uyğundur.

Hesabınız **yalnız Google** ilə işləyirsə və ayrıca mövcud parolu yoxdursa, parol yaratmayın, reset və ya yeni hesab açmayın. Bu vəziyyəti credential soruşmadan qeyd etmək üçün:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-pilot-login.ps1 -Method GoogleOnly
```

Bu rejim `BLOCKED` qaytarır və şəbəkə sorğusu etmir. Android-in mövcud Google PKCE callback-i tətbiqin custom URI-sidir; lokal workaround, yeni redirect, browser session oxunması və login bypass əlavə edilməyib. CAPTCHA/MFA tələb olunarsa, mövcud alət onu keçmir. Verified MFA faktorları olan password sessiyası `mfa_required` ilə dayanır. Auth rəddi, CAPTCHA, provider uyğunsuzluğu və ya yanlış parol server mətnini göstərməyən ümumi `BLOCKED` nəticəsi verir; avtomatik retry yoxdur.

Normal uğurlu login Supabase-də standart Auth sessiyası/audit və giriş metadatası yarada bilər. Single-session siyasəti varsa, əvvəlki sessiyaya təsir edə bilər. Bu, operatorun başlatdığı adi giriş əməliyyatıdır; alət production istifadəçisi yaratmır, parol/profil/tabel/settings dəyişmir. Refresh, signup, reset, admin API, gameplay/RPC və avtomatik logout çağırılmır. Yeni sessiyanın refresh tokeni istifadə olunmadan yaddaşdan buraxılır; serverdə sessiya dərhal revoke edilmiş sayılmır. [Supabase session davranışı](https://supabase.com/docs/guides/auth/sessions).

## Public konfiqurasiya və real JWT yoxlaması

- Yalnız mövcud `Config/DefaultAccount.ini` və `wrangler.pilot.local.jsonc` daxilindəki eyni public publishable key istifadə edilir. Secret/service-role key tələb olunmur və əlavə edilmir.
- Sabit layihə: `https://cgrwidizrbruqaturueb.supabase.co`.
- Dəqiq issuer: `https://cgrwidizrbruqaturueb.supabase.co/auth/v1`; audience və role: `authenticated`.
- Rəsmi JWKS: `https://cgrwidizrbruqaturueb.supabase.co/auth/v1/.well-known/jwks.json`.
- Yerli `config/pilot-authorized.local.json` üçün `PILOT_ENABLED` yalnız `"false"`, allowlist isə əvvəl təsdiqlənmiş dörd UUID setinin SHA-256 hash-i ilə eyni olmalıdır. Başqa set, beşinci UUID və ya flag dəyişikliyi konfiqurasiya xətasıdır.
- Uğurlu Auth cavabındakı real access token **mövcud production `src/auth/SupabaseTokenVerifier.ts`** ilə yoxlanır. ES256 məcburidir; əvvəlki HS256 yoluna keçilmir. İmza, rəsmi JWKS-də uyğun qeyri-boş kid, dəqiq issuer/audience/role, expiration, varsa nbf və UUID subject yoxlanır. Token-in göstərdiyi başqa JWKS ünvanına etibar edilmir.
- Auth cavabındakı user ID verified JWT subject ilə eyni olmalıdır. Daha sonra subject dörd UUID içində yoxlanır. Report yalnız `approvedSlot: 1..4` verir; xaricdəki signed identity `FAIL`, slot 0 alır.
- Əvvəl Dashboard-da təsdiqlənmiş kid `34eef361-356e-42a0-b73a-25bfa956bce0` ilə uyğunluq yalnız `recordedKidMatched` boolean-ıdır. Rəsmi JWKS-də qanuni key rotation sərt kid pin-i ilə pozulmur. Public JWKS açarın Dashboard `Current` statusunu ayrıca sübut etmir. [Supabase JWT/JWKS](https://supabase.com/docs/guides/auth/jwts).

Real JWT yalnız lokal verifier-də yoxlanır. Deployed Worker-in HTTP/WebSocket auth, membership və ticket uçdan uca testi bu nəticədən çıxarılmamalıdır: pilot deaktiv qalır, Worker-ə token göndərilmir. Lokal imza yoxlaması serverdəki session revocation statusunu hər dəfə ayrıca soruşmur.

## Credential-ların işlənməsi

PowerShell girişləri `SecureString` ilə toplayır; credential-ları child Node prosesinin **daxili stdin pipe** kanalına verir. Credential argv, environment, shell history və ya fayla yazılmır. Access token yalnız Node RAM-ındadır. Refresh token parse-dən dərhal sonra buraxılır; SDK session persistence, storage və auto-refresh yoxdur.

Child prosesin environment-i yalnız OS/runtime path-lərindən qurulur: inherited tokenlər, `NODE_OPTIONS`, inspector/debug, TLS tracing, proxy və diagnostic report seçimləri ötürülmür. Node diagnostic report flag-ləri söndürülür; raw child stderr istifadəçiyə çıxarılmır. PowerShell child report-u sabit enum/boolean/0–4 slot schema-sı ilə yenidən qurur. Exception və server error mətnləri göstərilmir. Auth HTTP redirects rədd edilir, TLS yoxlaması söndürülmür, cəhd və vaxt ölçüsü məhduddur.

Mutable input buffer-ləri təmizlənir, BSTR sıfırlanıb azad edilir və secure string-lər dispose olunur. .NET/JavaScript immutable string-lərinin fiziki RAM-dan dərhal silinməsi və OS paging/dump davranışı üçün zəmanət verilmir. Alət crash report yaratmır; operator onu debugger/memory capture altında işlətməməlidir. Android yaddaşı, private browser storage, Windows-dakı mövcud refresh token faylı və credential store oxunmur.

## İcra edilmiş yoxlamalar

- **PASS — 81/81 mövcud test:** JWT, allowlist, rate limit, WebSocket, persistent state və rollback/alarm regression-ları daxil olmaqla `npm.cmd test`.
- **PASS — əvvəlki 8/8 sintetik JWT ssenarisi** və Phase 5.3 PowerShell invalid-input sanitizasiya testi.
- **PASS — yenilənmiş workflow üçün 32/32 ssenari:** valid ES256, signed nonallowlisted identity, expired, malformed, tampered signature, wrong issuer/audience/role, missing/unknown kid, future nbf, Auth/JWT subject mismatch, MFA, Auth rəddi, 429/5xx, network error, malformed/oversized response, anonymous identity, invalid input, GoogleOnly və redirect edilmiş stdin-in rəddi; əlavə BOM-lu/BOM-suz Unicode, malformed UTF-8/JSON/shape/size və boş parol regression-ları.
- **PASS — workflow daxilində tam PowerShell pipe regression-u:** köhnə BOM xətası təkrarlandı; düzəliş UTF-8, OEM 866 və ANSI 1252 konsol rejimlərində işləyir. Sintetik paroldakı Azərbaycan/kiril simvolları, emoji, xüsusi simvollar və kənar boşluqlar byte/JSON ötürməsində dəyişmir. Test credential-ları da fayla/çıxışa yazılmır.
- Sintetik key və JWT-lər yalnız RAM-da yaradılır; fetch test daxilində intercept edilir, xarici şəbəkə sorğusu yoxdur. Bu testlər real Supabase user yaratmır və dəyişmir.
- **PASS — TypeScript:** `npm.cmd run check`.
- **PASS — production build guard:** `npm.cmd run pilot:check -- wrangler.pilot.local.jsonc`; 99,272 bayt, test import-u 0. Worker source/config dəyişdirilməyib; yeni lokal alət bundle dependency graph-ına daxil deyil.
- **PASS — düzəlişdən sonrakı interaktiv terminal smoke:** yalnız etibarsız sintetik e-poçt və placeholder daxil edildi; input ekrana çıxmadı, parent–stdin–Node–sanitizasiya zənciri bu dəfə dəqiq `email_format_invalid` / `BLOCKED`, `authRequestSent=false` qaytardı. Auth sorğusu yoxdur.
- **Faylların qorunması:** düzəliş yalnız aşağıdakı lokal verifier/test faylları və bu sənədlə məhdudlaşdırılıb. Unreal source/config/assets, Worker source, Wrangler və allowlist konfiqurasiyası dəyişdirilmir. Lokal flag `false`, allowlist 4 olaraq qalır.
- İlkin sandbox test cəhdi Windows `spawn EPERM` ilə dayandı; lokal subprocess icazəsi ilə təkrar tam icra uğurlu oldu. Bu, authentication bypass deyil və cloud əməliyyatı icra etmir.
- **BLOCKED — real hesabın nəticəsi:** operator gizli interaktiv girişini hələ icra etməyib. Uğurlu real ES256, issuer/audience/expiry/kid və allowlist nəticəsi əvvəlcədən iddia edilmir.

Təkrar lokal test əmrləri (heç biri real credential istəmir):

```powershell
npm.cmd test
node .verification/phase53-2026-10-15T15-19-21-168Z/verifier-fixture-check.mjs
node --import tsx scripts/verify-pilot-login-fixtures.mjs
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-pilot-input-fixtures.ps1
npm.cmd run check
npm.cmd run pilot:check -- wrangler.pilot.local.jsonc
```

## Əlavə edilmiş fayllar və nəticə

- `scripts/verify-pilot-login.ps1` — operator üçün gizli giriş və schema ilə süzülmüş JSON.
- `scripts/verify-pilot-login.ts` — rəsmi password Auth login və mövcud JWT verifier.
- `scripts/verify-pilot-login-fixtures.mjs` — yalnız sintetik, xarici şəbəkəsi intercept edilmiş regression-lar.
- `scripts/pilot-login-input.ps1` — BOM-suz UTF-8 child stdin start/ötürmə helper-i.
- `scripts/verify-pilot-input-fixtures.ps1` — köhnə xətanın və üç düzəlmiş konsol encoding rejiminin sintetik regression-u.
- `PHASE54_REAL_JWT_VERIFICATION.md` — bu sənəd.

**Lokal password workflow operatorun istifadəsinə hazırdır. Real hesab yoxlaması operatorun girişindən asılıdır.** Yalnız Google hesabı, CAPTCHA və MFA bu workflow üçün BLOCKED qalır. Bir hesabın PASS nəticəsi dörd hesabın hamısının və ya canlı multiplayer pilotunun GO icazəsi sayılmır. Phase 5.3-dəki ingress/quota/monitoring və tam dörd oyunçulu real-network test blokerləri ayrıca qalır.

Bu mərhələdə Cloudflare deploy/resource/secret/settings/billing, Supabase settings/tables/users, Unreal/Android və Git stage/commit əməliyyatı edilməyib. `PILOT_ENABLED=false` saxlanılıb.

## Əlavə — 15 oktyabr 2026: lokal təsdiqlənmiş set yeniləməsi

Yerli `config/pilot-authorized.local.json` allowlist-i bir hesabın əvəzlənməsi ilə yenilənib; dörd unikal UUID saxlanılıb. Yeni sıralanmış ID setinin SHA-256 dəyəri:
`f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3`.
Lokal verifier-in hash pin-i bu dəyərə uyğunlaşdırılıb və regression testi yeni təsdiqlənmiş UUID-nin signed identity yoxlamasından keçməsini, çıxarılmış UUID-nin isə rədd edilməsini yoxlayır.

Bu dəyişiklik əvvəlki Stage A uyğunluq/evidence nəticələrini yeni set üçün təsdiq etmir. Yeni setlə real hesab yoxlaması aparılmayıb; Cloudflare `PILOT_ALLOWLIST` secret-i yenilənməyib və Stage B icra edilməyib. Operator tərəfindən ayrıca icazə və yeni sübut tələb olunur. Tarixi test nəticələri və `.verification` snapshot-ları dəyişdirilməyib.
