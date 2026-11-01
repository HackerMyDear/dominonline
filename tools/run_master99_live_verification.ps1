param([switch]$PrivacyOnly,[switch]$Master101)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'master92_private_stdin.ps1')
. (Join-Path $PSScriptRoot 'master92_acceptance_evidence.ps1')
. (Join-Path $PSScriptRoot 'master99_safe_evidence.ps1')
$projectRoot=Split-Path -Parent $PSScriptRoot
$backendRoot=Join-Path $projectRoot 'Backend\CloudflareMultiplayerPoC'
$runRoot=Join-Path $projectRoot ('Saved\Master9_9\Live-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+[guid]::NewGuid().ToString('N'))
$report=Join-Path $projectRoot 'MASTER_9_9_LIVE_VERIFICATION_REPORT.md'
if($Master101){
    $runRoot=Join-Path $projectRoot ('Saved\Master10_1\Live-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+[guid]::NewGuid().ToString('N'))
    $report=Join-Path $projectRoot 'Saved\Master10_1\LIVE_VERIFICATION_REPORT.md'
}
$result=[ordered]@{schemaVersion=99;utc=[DateTime]::UtcNow.ToString('o');status='NOT TESTED';mode=if($PrivacyOnly){'privacy-only'}else{'combined'};failureCode='run_not_completed';acceptance=$null;privacy=$null}
$credentials=@();$payload=$null;$bytes=$null;$child=$null;$phase='launcher_configuration';$started=$false
try{
    $config=Get-Content -LiteralPath (Join-Path $backendRoot 'wrangler.staging.jsonc') -Raw|ConvertFrom-Json
    $target=Get-Content -LiteralPath (Join-Path $backendRoot 'staging\targets.json') -Raw|ConvertFrom-Json
    $users=@('be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3','2308e948-989f-4ff3-b23e-ddec67334fdb','1c640cfc-da3e-40dc-825b-196dddb51056','338026bb-c9a2-499b-bc06-31bf3a6adf5d')
    if($config.name -cne 'dominonline-multiplayer-staging' -or $config.account_id -cne '2626ba6ac36db4e82f6338fb8b4b56d3' -or
       $config.vars.SUPABASE_URL -cne 'https://hlqwjmijgnodkrzsabpm.supabase.co' -or
       $config.vars.SUPABASE_PUBLISHABLE_KEY -cne 'sb_publishable_xciZZNlip84FKQ4kqjUmyQ_kqRfEdII' -or
       $target.projectRef -cne 'hlqwjmijgnodkrzsabpm' -or $target.workerName -cne $config.name -or
       $target.cloudflareAccountId -cne $config.account_id -or ($target.intendedUsers -join ',') -cne ($users -join ',')){throw 'launcher_configuration_invalid'}
    $node=(Get-Command node -CommandType Application -ErrorAction Stop|Select-Object -First 1).Source
    foreach($path in @('scripts\master99-live-verification.ts','scripts\master99-live-round-privacy.ts','node_modules\tsx\package.json')){if(-not(Test-Path -LiteralPath (Join-Path $backendRoot $path))){throw 'launcher_configuration_invalid'}}
    New-Item -ItemType Directory -Path $runRoot|Out-Null
    Write-Master99Report -Result $result -Path $report
    Write-Host 'Review Cloudflare usage before/after this private staging run. Close other staging clients first.'
    Write-Host 'Enter four accounts once. Combined mode creates two sequential rooms and temporary auth sessions; it may take up to 20 minutes to complete the privacy match.'
    $phase='credential_input'
    for($i=0;$i -lt 4;$i++){
        Write-Host ('Staging account '+($i+1)+' of 4. Both inputs are hidden; never paste them in chat.')
        $email=$null;$password=$null;$ep=[IntPtr]::Zero;$pp=[IntPtr]::Zero
        try{
            $email=Read-Host 'Email (hidden)' -AsSecureString
            $password=Read-Host 'Password (hidden)' -AsSecureString
            $ep=[Runtime.InteropServices.Marshal]::SecureStringToBSTR($email);$pp=[Runtime.InteropServices.Marshal]::SecureStringToBSTR($password)
            $credentials+=@{expectedUserId=$users[$i];email=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($ep);password=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($pp)}
        }finally{
            if($ep -ne [IntPtr]::Zero){[Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ep)}
            if($pp -ne [IntPtr]::Zero){[Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pp)}
            if($email){$email.Dispose()};if($password){$password.Dispose()}
        }
    }
    $payload=@{projectRef=$target.projectRef;supabaseUrl=$config.vars.SUPABASE_URL;workerUrl='https://dominonline-multiplayer-staging.poslandika.workers.dev';publishableKey=$config.vars.SUPABASE_PUBLISHABLE_KEY;credentials=$credentials}|ConvertTo-Json -Depth 5 -Compress
    $bytes=(New-Object Text.UTF8Encoding($false,$true)).GetBytes($payload);$payload=$null
    foreach($c in $credentials){$c.email='';$c.password=''}
    $arguments='--import tsx scripts/master99-live-verification.ts';if($PrivacyOnly){$arguments+=' --privacy-only'}
    if($Master101){$arguments+=' --master101'}
    $phase='private_process';$started=$true
    $child=Invoke-Master92PrivateProcess -NodePath $node -Arguments $arguments -WorkingDirectory $backendRoot -InputBytes $bytes -TimeoutMilliseconds 1800000
    $bytes=$null
    if($child.TimedOut){throw 'private_process_timeout'}
    $phase='child_output'
    $result=ConvertTo-Master99SafeResult -ChildText $child.StdOut -PrivacyOnly:$PrivacyOnly
    if($Master101 -and $result.status -ceq 'PASS' -and $result.privacy.priorRoomCleanup -cne 'PASS'){throw 'child_result_invalid'}
    if(($result.status -ceq 'PASS' -and $child.ExitCode -ne 0) -or ($result.status -ceq 'FAIL' -and $child.ExitCode -eq 0)){throw 'child_exit_mismatch'}
}catch{
    $code=switch($phase){'launcher_configuration'{'launcher_configuration_invalid'};'credential_input'{'credential_input_failed'};'private_process'{'private_process_failed'};default{'child_result_invalid'}}
    $result=[ordered]@{schemaVersion=99;utc=[DateTime]::UtcNow.ToString('o');status='FAIL';mode=if($PrivacyOnly){'privacy-only'}else{'combined'};failureCode=$code;acceptance=$null;privacy=$null}
    if($started){$result.failureCode+='-cleanup_unresolved'}
}finally{
    foreach($c in $credentials){$c.email='';$c.password=''}
    if($bytes -is [byte[]]){[Array]::Clear($bytes,0,$bytes.Length)}
    if($child){$child.StdOut=$null};$credentials=$null;$payload=$null;$bytes=$null;$child=$null
}
try{
    if(-not(Test-Path -LiteralPath $runRoot)){New-Item -ItemType Directory -Path $runRoot -Force|Out-Null}
    $result|ConvertTo-Json -Depth 12|Set-Content -LiteralPath (Join-Path $runRoot 'verification.json') -Encoding utf8
    Write-Master99Report -Result $result -Path $report
    Copy-Item -LiteralPath $report -Destination (Join-Path $runRoot 'MASTER_9_9_LIVE_VERIFICATION_REPORT.md')
}catch{Write-Host 'Sanitized evidence could not be written.';exit 1}
Write-Output ('MASTER 9.9 status: '+$result.status)
Write-Output ('Sanitized report: '+$report)
Write-Output ('Run evidence: '+$runRoot)
if($result.status -cne 'PASS'){exit 1}
