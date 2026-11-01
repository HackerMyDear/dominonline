# Phase 5.5 Stage B — Cloudflare secret update preflight

Tarix: 15 oktyabr 2026 (Bakı). **Preflight read-only aparılıb. Secret yazısı, versiya upload-u, trafik promotion-u və Worker deploy-u edilməyib.**

## Yekun status

- **PASS — Stage A hesabatı:** [PHASE55_STAGE_A_REPORT.md](./PHASE55_STAGE_A_REPORT.md) oxunub. Lokal yoxlamalar 81/81 backend test, TypeScript, production build guard və Wrangler dry-run nəticələrini qeyd edir.
- **PASS — lokal allowlist:** `config/pilot-authorized.local.json` içində 4 unikal, UUID formatlı ID var. Sıralanmış ID-lərin LF (`\n`) ilə, sonda newline olmadan birləşdirilmiş UTF-8 məzmununun SHA-256 hash-i `f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3`-dür.
- **PASS — UID dəyişikliyi:** admin UID `b169a368-5062-4484-99f6-968eecd8e5a5` mövcuddur; çıxarılmış UID `a492ffd5-1c7b-4b0c-927e-2ecd2f7b8838` yoxdur.
- **PASS — Cloudflare hesabı və Worker identikliyi:** `wrangler whoami` hesabı `Poslandika@gmail.com's Account`, ID `2626ba6ac36db4e82f6338fb8b4b56d3` kimi göstərdi. `wrangler.pilot.local.jsonc`-dəki account ID və Worker adı `dominonline-secure-pilot` uyğundur.
- **PASS — canlı versiya baseline-i:** yalnız oxunan `wrangler deployments list` nəticəsində cari 100% trafik `0b9b7a8f-fbf2-4061-b519-78efcf782d36` versiyasındadır. Bu, Phase 5.1 data-preservation düzəlişini saxlayan təsdiqlənmiş disabled baseline-dır. Versiya tarixçəsində əvvəlki Phase 4 `Secret Change` ayrıca, 100% trafikdə versiya yaratmışdı; Stage A-dan sonra əlavə deployment yoxdur.
- **PASS — secret adları:** `wrangler secret list` yalnız ad/tip göstərdi; `PILOT_ALLOWLIST`, `PILOT_ENABLED`, `PILOT_IP_HASH_KEY` `secret_text` binding-ləri mövcuddur. Secret dəyərləri oxunmayıb.
- **PASS — deaktiv vəziyyətin davamlılığı:** lokal `PILOT_ENABLED` literal `"false"`-dır; Wrangler config-də `PILOT_ENABLED` dəyişəni yoxdur. [policy.ts](./src/pilot/policy.ts) yalnız literal `"true"` olduqda pilotu aktiv sayır. Cloudflare-də secret adı və cari versiyanın davamlılığı təsdiqlənib. Phase 4 və Phase 5.2-dəki canlı disabled smoke nəticələri `503 pilot_disabled` göstərir; hazırkı 100% versiya həmin yoxlanmış disabled baseline-dır. Bu read-only preflight zamanı yeni Worker endpoint sorğusu göndərilməyib. Secret dəyəri Cloudflare-dən geri oxuna bilmədiyi üçün cari literal dəyər ayrıca readback edilə bilməz.
- **PASS — Durable Objects:** lokal config-də yalnız `MATCHES → MatchDurableObject` və `PILOT_GUARD → PilotGuard` binding-ləri, `v1` və `v2-pilot-guard` migration tag-ləri var; bunlar Phase 5.2 remote deployment sübutu ilə eynidir. Allowlist secret-only dəyişməsi üçün yeni binding və migration tələb olunmur.
- **BLOCKED — secret-in uzaq dəqiq məzmunu:** Cloudflare secret API dəyəri göstərmir. Bu preflight remote allowlist-in dörd ID-sini və ya onun hash-ini müstəqil readback edə bilməz; local hash input-i yoxlayır, Cloudflare-ə yazıldığına dair yeni sübut deyil.
- **BLOCKED — yazma icazəsinin təsdiqi:** `whoami` read-only identity yoxlaması keçdi və `workers_scripts:write` scope-u göstərdi, amma Wrangler ümumi scope xəbərdarlığı verdi (`workers:write` daxil olmaqla bəzi gözlənilən scope-lar yoxdur). Secret yazısı qəsdən sınanmadı; gələcək əməliyyatda icazə xətası çıxarsa dayanmaq, yenidən login və ya scope genişləndirməmək lazımdır.

## Dəyişiklik trafikə necə təsir edir?

Cloudflare-in rəsmi [Secrets sənədi](https://developers.cloudflare.com/workers/configuration/secrets/) açıq bildirir ki, `wrangler secret put` yeni Worker versiyası yaradır və onu **dərhal deploy edir**. Hədəf Worker-in müşahidə olunan tarixçəsində də `Secret Change` versiyası trafikə **100%** təyin olunmuşdu. Buna görə adi `secret put` yalnız konfiqurasiya yazısı deyil: yeni versiya və dərhal trafik keçidi əməliyyatıdır.

Rəsmi sənədə görə `wrangler versions secret put` yalnız yeni versiya yaradır; bu versiya `wrangler versions deploy` ilə promotion edilməyənədək deploy olunmur. Tövsiyə olunan gələcək axın əvvəl candidate versiyanı yaratmaq, baseline deployment-in dəyişmədiyini yoxlamaq və **ayrıca təsdiqdən sonra** promotion etməkdir. Versiyalar və deployment-lər fərqli obyektlərdir ([Cloudflare Versions & deployments](https://developers.cloudflare.com/workers/versions-and-deployments/)).

Cloudflare secret readback olmadığından promotion-dan sonra secret-in remote məzmun hash-ini təsdiqləmək mümkün deyil. Yoxlama lokal input hash-i + Wrangler uğurlu candidate creation + deployment/version metadata + secret binding adları + disabled smoke nəticələrinə əsaslanmalıdır. `PILOT_ENABLED`-ə toxunulmur; allowlist dəyişməsi özü pilotu aktivləşdirməməlidir.

## Əvvəlki allowlist və təhlükəsiz bərpa

Phase 5.5 Stage A-dan dərhal əvvəl lokal təsdiqlənmiş set aşağıdakıdır:

```json
[
  "a492ffd5-1c7b-4b0c-927e-2ecd2f7b8838",
  "97bc7431-c327-4661-8226-2948cc8dd9b4",
  "ea7b1644-a1af-4ec5-b3d1-b1acb1fb8daa",
  "4f8bc507-0395-45a6-a4bb-59eaa2ebb93d"
]
```

Onun canonical hash-i `8ea4cb55640a7b8e503a620997f8f6056c0aba4af02248280f931eb49285013f`-dir. Phase 4-də bu setin `PILOT_ALLOWLIST` kimi tətbiq edildiyi və Phase 5.2 read-only evidence-də allowlist/local continuity göstəricilərinin `true` olduğu qeydə alınıb. Cari secret-in dəqiq dəyəri yenə də Cloudflare-dən oxunmayıb. Bu əvvəlki təsdiqlənmiş set bərpa üçün yerli, məlum mənbədir; bərpa zamanı cloud secret readback tələb olunmur.

**Rollback strategiyası:** yeni allowlist səhv çıxarsa, köhnə qüsurlu Worker versiyasına rollback etmək əvəzinə, cari düzgün Phase 5.1 kodunu saxlayan yeni versiyaya əvvəlki allowlist dəyərini yazıb həmin versiyanı ayrıca təsdiqlə promotion edin. `1e7f01bf-4cc5-454e-933b-de405b4f8382` (Phase 4) və `2f3cf4ee-d3bc-4e50-8a7c-6e43606b6f96` versiyalarına qayıtmayın; [PHASE51_ROLLBACK_FIX.md](./PHASE51_ROLLBACK_FIX.md) köhnə disabled alarm data-preservation qüsurunu təsvir edir. `wrangler rollback` əmrindən bu allowlist geri dönüşü üçün istifadə etməyin.

## Gələcək ayrıca icazəli prosedur — hazırda icra edilməyib

Əmrlər PowerShell üçündür və backend qovluğunda işlədilməlidir. Aşağıdakı heç bir yazma əmri bu preflight zamanı işlədilməyib. **Stage B üçün ayrıca açıq təsdiq almadan secret upload və ya promotion etməyin.**

### 1. Dəyişməyən preflight gate

```powershell
Set-Location -LiteralPath 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Backend\CloudflareMultiplayerPoC'
$ErrorActionPreference = 'Stop'

node --input-type=module -e "import{createHash}from'node:crypto';import{readFileSync}from'node:fs';const x=JSON.parse(readFileSync('config/pilot-authorized.local.json','utf8'));const a=x.PILOT_ALLOWLIST;const u=/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;const h=createHash('sha256').update([...a].sort().join(String.fromCharCode(10))).digest('hex');const ok=x.PILOT_ENABLED==='false'&&a.length===4&&new Set(a).size===4&&a.every(v=>typeof v==='string'&&u.test(v))&&a.includes('b169a368-5062-4484-99f6-968eecd8e5a5')&&!a.includes('a492ffd5-1c7b-4b0c-927e-2ecd2f7b8838')&&h==='f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3';console.log(JSON.stringify({pass:ok,count:a.length,unique:new Set(a).size,hash:h,pilotEnabled:x.PILOT_ENABLED}));if(!ok)process.exit(1)"
if ($LASTEXITCODE -ne 0) { throw 'Local allowlist gate failed; stop.' }

node node_modules/wrangler/bin/wrangler.js whoami
node node_modules/wrangler/bin/wrangler.js versions list --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot
node node_modules/wrangler/bin/wrangler.js deployments list --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot
node node_modules/wrangler/bin/wrangler.js secret list --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot
```

Dayanın, əgər hesab ID-si, Worker adı və ya aktiv 100% baseline gözlənilənlə uyğun gəlmirsə; baseline bu hesabat yazılan vaxt `0b9b7a8f-fbf2-4061-b519-78efcf782d36` idi. Secret list yalnız adları göstərir, dəyərləri yox.

### 2. Candidate versiyaya secret yazısı — ayrıca icazə tələb edir

Bu, Cloudflare-də yeni **staged version** yaradır, lakin öz-özlüyündə trafikə deploy etmir. Windows PowerShell-in `ConvertTo-Json | native-command` pipeline-ı BOM əlavə edə bildiyi üçün aşağıdakı Node wrapper JSON-u child stdin-ə BOM-suz UTF-8 kimi ötürür; secret value terminala çap edilmir:

```powershell
node --input-type=module -e "import{createHash}from'node:crypto';import{readFileSync}from'node:fs';import{spawnSync}from'node:child_process';const x=JSON.parse(readFileSync('config/pilot-authorized.local.json','utf8'));const a=x.PILOT_ALLOWLIST;const h=createHash('sha256').update([...a].sort().join(String.fromCharCode(10))).digest('hex');const ok=x.PILOT_ENABLED==='false'&&a.length===4&&new Set(a).size===4&&a.includes('b169a368-5062-4484-99f6-968eecd8e5a5')&&!a.includes('a492ffd5-1c7b-4b0c-927e-2ecd2f7b8838')&&h==='f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3';if(!ok){console.error('Local allowlist gate failed');process.exit(1)}const r=spawnSync(process.execPath,['node_modules/wrangler/bin/wrangler.js','versions','secret','put','PILOT_ALLOWLIST','--config','wrangler.pilot.local.jsonc','--name','dominonline-secure-pilot','--message','Phase 5.5 Stage B allowlist candidate'],{input:JSON.stringify(a),stdio:['pipe','inherit','inherit']});if(r.error)throw r.error;process.exit(r.status??1)"
if ($LASTEXITCODE -ne 0) { throw 'Candidate secret upload failed; do not promote.' }

node node_modules/wrangler/bin/wrangler.js versions list --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot
node node_modules/wrangler/bin/wrangler.js deployments list --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot
```

Candidate version ID-sini output-dan qeyd edin. Bu nöqtədə current deployment hələ disabled baseline olmalıdır; ID/traffic dəyişibsə dayanıb araşdırın. Secret dəyəri output-a echo etməyin. **Candidate promotion ayrıca təsdiq tələb edir**:

```powershell
$candidateVersionId = '<reviewed-candidate-version-id>'
node node_modules/wrangler/bin/wrangler.js versions deploy "$candidateVersionId@100%" --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot --durable-objects-code-update-mode immediate --message "Phase 5.5 Stage B approved allowlist rollout"
if ($LASTEXITCODE -ne 0) { throw 'Version promotion failed; inspect deployment history before retrying.' }
```

`@100%` bütün trafiki candidate-ə keçirir. Bu canlı rollout-dur; dry-run deyil.

### 3. Promotion-dan sonrakı verification

```powershell
node node_modules/wrangler/bin/wrangler.js versions list --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot
node node_modules/wrangler/bin/wrangler.js deployments list --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot
node node_modules/wrangler/bin/wrangler.js secret list --config wrangler.pilot.local.jsonc --name dominonline-secure-pilot
curl.exe --silent --show-error --include --request POST --header "Content-Type: application/json" --data "{}" https://dominonline-secure-pilot.poslandika.workers.dev/matches
```

Son `curl` yalnız ayrıca icazəli post-update smoke üçündür, bu read-only preflight-da işlədilməyib. Deaktiv policy təsdiqi üçün `POST /matches` cavabı `503` və `pilot_disabled` olmalıdır; health yoxlaması təkbaşına kifayət deyil. Başqa cavab alındıqda pilotu aktivləşdirməyin və əlavə rollout/rollback addımlarından əvvəl dayanın. Bu sorğu Worker request sayılır.

### 4. Əvvəlki allowlist-ə bərpa — yalnız ayrıca rollback icazəsi ilə

Köhnə dəyəri secret readback-dən yox, yuxarıda göstərilən əvvəlki, təsdiqlənmiş ID setindən yığın. Əvvəl canonical hash-i yoxlayın; sonra bərpa secret-i staged versiyaya yazın və traffic promotion-u ayrıca təsdiqləyin:

```powershell
node --input-type=module -e "import{createHash}from'node:crypto';import{spawnSync}from'node:child_process';const a=['a492ffd5-1c7b-4b0c-927e-2ecd2f7b8838','97bc7431-c327-4661-8226-2948cc8dd9b4','ea7b1644-a1af-4ec5-b3d1-b1acb1fb8daa','4f8bc507-0395-45a6-a4bb-59eaa2ebb93d'];const h=createHash('sha256').update([...a].sort().join(String.fromCharCode(10))).digest('hex');if(h!=='8ea4cb55640a7b8e503a620997f8f6056c0aba4af02248280f931eb49285013f'){console.error('Rollback allowlist hash mismatch');process.exit(1)}const r=spawnSync(process.execPath,['node_modules/wrangler/bin/wrangler.js','versions','secret','put','PILOT_ALLOWLIST','--config','wrangler.pilot.local.jsonc','--name','dominonline-secure-pilot','--message','Phase 5.5 restore previous approved allowlist'],{input:JSON.stringify(a),stdio:['pipe','inherit','inherit']});if(r.error)throw r.error;process.exit(r.status??1)"
if ($LASTEXITCODE -ne 0) { throw 'Rollback candidate upload failed; do not promote.' }
```

Candidate ID-ni yeni `versions list` nəticəsindən ayrıca yoxlayıb, yalnız icazə alındıqdan sonra §3-dəki `versions deploy "$candidateVersionId@100%" ...` əmrindən istifadə edərək promotion edin. Bərpa da secret readback tələb etmir. Köhnə `wrangler rollback` versiyasını seçməyin.

## Risklər və bloklayıcılar

1. **Yüksək təsir:** adi `wrangler secret put` yeni versiyanı dərhal 100% trafikə verir. Səhv allowlist anında qəbul/rədd davranışını dəyişə bilər. Tövsiyə olunan staged `versions secret put` istifadə edin; candidate upload və promotion üçün ayrıca icazələri ayırın.
2. **Readback yoxdur:** remote dəyər hash-i yoxlanıla bilməz. Uğurlu upload və secret adının görünməsi exact allowlist sübutu deyil.
3. **Disabled flag-in dəyəri də oxunmur:** cari baseline və tarixi disabled smoke continuity sübutudur, secret dəyərinin müstəqil cloud readback-i deyil. Rollout sonrası ayrıca `503 pilot_disabled` smoke tələb olunur.
4. **OAuth scope warning:** hesab/Worker oxunuşları keçdi, secret write sınaqdan keçirilmədi. Əlavə login/scope/billing tələb olunarsa dayanın və ayrıca qərar alın.
5. **Staged candidate traffic-i:** secret upload candidate version yaratsa belə, `versions deploy` verilməyənədək baseline deployment dəyişməməlidir. Version/deployment list output-unu promotion-dan əvvəl yoxlayın.
6. **Rollback:** köhnə defect-li code version-a qayıtmaq qadağandır. Bərpa yalnız əvvəlki allowlist-i cari sağlam Phase 5.1 kodlu yeni version-a yazmaq və ayrıca promotion etməkdir.

## İcra sərhədləri

Cloudflare əməliyyatları yalnız identity, versions/deployments metadata və secret adlarının **read-only** oxunuşu olub. Secret dəyərləri oxunmayıb; secret dəyişdirilməyib, version upload/promote edilməyib, deploy edilməyib. `PILOT_ENABLED` dəyişdirilməyib və `false` saxlanılıb. Supabase production, billing, Unreal və Android-ə toxunulmayıb; Git faylları stage/commit edilməyib.
