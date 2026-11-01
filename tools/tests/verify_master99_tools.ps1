$ErrorActionPreference='Stop'
$tools=Split-Path -Parent $PSScriptRoot
$root=Split-Path -Parent $tools
. (Join-Path $tools 'master92_acceptance_evidence.ps1')
. (Join-Path $tools 'master99_safe_evidence.ps1')
. (Join-Path $tools 'android_verification_helpers.ps1')
$count=0
function Assert-Fixture([bool]$Condition,[string]$Name){if(-not $Condition){throw ('Offline fixture failed: '+$Name)};$script:count++}
foreach($name in @('master99_safe_evidence.ps1','run_master99_live_verification.ps1','run_master99_live_round_privacy_check.ps1','android_verification_helpers.ps1','install_and_verify_android.ps1','tests\verify_master99_tools.ps1')){
    $tokens=$null;$errors=$null
    [Management.Automation.Language.Parser]::ParseFile((Join-Path $tools $name),[ref]$tokens,[ref]$errors)|Out-Null
    Assert-Fixture ($errors.Count -eq 0) ('syntax '+$name)
}
$marker='NON_SECRET_MASTER99_FIXTURE'
$safeCases=@{
    'LogTemp: DominonlineGuest: button clicked'='GUEST_CLICKED'
    'LogTemp: DominonlineGuest: offline entry ready; no account session'='GUEST_READY'
    'LogTemp: Android Development account readiness: staging_worker_pin=1 staging_provider_pin=1 oauth_redirect_pin=1 password_policy_valid=1'='ACCOUNT_PINS_1111'
    'LogTemp: DominonlineAccount: provider_initialized configured=1 transport=1 session_store=1 oauth_store=1 browser=1'='ACCOUNT_PROVIDER_11111'
    'LogHttp: error unlabelled-opaque-data'='HTTP_ERROR_OBSERVED'
    'AndroidRuntime: FATAL EXCEPTION: main'='ANDROID_FATAL_EXCEPTION'
}
foreach($line in $safeCases.Keys){Assert-Fixture ((ConvertTo-AndroidSafeEvent $line) -ceq $safeCases[$line]) 'fixed diagnostic code'}
foreach($line in @("LogHttp: error Bearer $marker","password=$marker", "LogNet: error refresh_token=$marker", "LogTemp: $marker",'LogHttp: error user@example.invalid',('X'*5000))){Assert-Fixture ($null -eq (ConvertTo-AndroidSafeEvent $line)) 'raw log dropped'}
Assert-Fixture ((ConvertTo-AndroidSafeEvent 'LogHttp: error OPAQUE_FIXTURE_DATA') -ceq 'HTTP_ERROR_OBSERVED') 'unlabelled text never retained'
Assert-Fixture ((ConvertTo-AndroidObservation 'P') -ceq 'PASS') 'manual pass'
Assert-Fixture ((ConvertTo-AndroidObservation $marker) -ceq 'UNTESTED') 'unknown observation never pass'
Assert-Fixture ((Select-AndroidAuthorizedSerial -DeviceText "List of devices attached`nFIXTURE device product:test" ) -ceq 'FIXTURE') 'one device'
Assert-Fixture ((Select-AndroidAuthorizedSerial -DeviceText "ONE device`nTWO device" -RequestedSerial 'TWO') -ceq 'TWO') 'explicit device'
foreach($deviceText in @("ONE unauthorized","ONE device`nTWO device",'')){
    $rejected=$false;try{Select-AndroidAuthorizedSerial -DeviceText $deviceText|Out-Null}catch{$rejected=$true};Assert-Fixture $rejected 'ambiguous/unavailable device refused'
}

$check99=[ordered]@{};foreach($name in $script:Master99Checks){$check99[$name]='PASS'}
$check92=[ordered]@{};foreach($name in $script:Master92CheckNames){$check92[$name]='PASS'}
$value=[ordered]@{schemaVersion=99;mode='combined';status='PASS';failureCode='';endpoint='https://dominonline-multiplayer-staging.poslandika.workers.dev';projectRef='hlqwjmijgnodkrzsabpm';password=$marker
    acceptance=[ordered]@{schemaVersion=2;status='PASS';phase='complete';endpoint='https://dominonline-multiplayer-staging.poslandika.workers.dev';projectRef='hlqwjmijgnodkrzsabpm';checks=$check92;loginProgress=@{attempted=4;succeeded=4};cleanupState='PASS';cleanupFailures=@();token=$marker}
    privacy=[ordered]@{status='PASS';phase='complete';checks=$check99;cleanupState='PASS';cleanupFailures=@();roundsVerified=1;httpSnapshotsVerified=4;websocketBroadcastsVerified=4;actionsAccepted=30;loginCount=4;hand=@($marker);message=$marker}}
$json=$value|ConvertTo-Json -Depth 12 -Compress
$sanitized=ConvertTo-Master99SafeResult -ChildText $json
Assert-Fixture ($sanitized.status -ceq 'PASS') 'valid evidence accepted'
Assert-Fixture (-not (($sanitized|ConvertTo-Json -Depth 12).Contains($marker))) 'untrusted fields removed'
$bad=($json|ConvertFrom-Json);$bad.privacy.websocketBroadcastsVerified=3
$rejected=$false;try{ConvertTo-Master99SafeResult -ChildText ($bad|ConvertTo-Json -Depth 12)|Out-Null}catch{$rejected=$true};Assert-Fixture $rejected 'missing fourth WS cannot pass'
$bad=($json|ConvertFrom-Json);$bad.privacy.cleanupState='UNRESOLVED'
$rejected=$false;try{ConvertTo-Master99SafeResult -ChildText ($bad|ConvertTo-Json -Depth 12)|Out-Null}catch{$rejected=$true};Assert-Fixture $rejected 'unresolved cleanup cannot pass'

# Test copied launchers, not the real project evidence. No Node/HTTP/ADB is invoked.
$fixtureId=[guid]::NewGuid().ToString('N')
$tempParent=[IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$fixtureRoot=Join-Path $tempParent ('dominonline-master99-fixture-'+$fixtureId)
$owner=Join-Path $fixtureRoot '.fixture-owned'
$engine=[Diagnostics.Process]::GetCurrentProcess().MainModule.FileName
$stub=@'
function Invoke-Master92PrivateProcess {
 param($NodePath,$Arguments,$WorkingDirectory,[byte[]]$InputBytes,$TimeoutMilliseconds)
 try{
  $v=[Text.Encoding]::UTF8.GetString($InputBytes)|ConvertFrom-Json
  if($global:FixturePrompts -ne 8 -or $Arguments -cnotin @('--import tsx scripts/master99-live-verification.ts','--import tsx scripts/master99-live-verification.ts --privacy-only','--import tsx scripts/master99-live-verification.ts --master101') -or $v.credentials.Count -ne 4){throw 'fixture_boundary_failed'}
  foreach($c in $v.credentials){if($c.password -cne 'NON_SECRET_MASTER99_FIXTURE' -or $c.email -cne 'fixture@example.invalid'){throw 'fixture_input_failed'};$c.email='';$c.password=''}
  $text=Get-Content -LiteralPath (Join-Path $WorkingDirectory 'fixture-response.json') -Raw
  if($env:MASTER99_FIXTURE_CASE -ceq 'badjson'){$text='NON_SECRET_MASTER99_FIXTURE'}
  [pscustomobject]@{ExitCode=0;TimedOut=$false;StdOut=$text}
 }finally{[Array]::Clear($InputBytes,0,$InputBytes.Length)}
}
'@
$wrapper=@'
$global:FixturePrompts=0
function Read-Host {
 param([string]$Prompt,[switch]$AsSecureString)
 if(-not $AsSecureString){throw 'fixture_hidden_input_required'}
 $global:FixturePrompts++
 $v=if($global:FixturePrompts%2 -eq 1){'fixture@example.invalid'}else{'NON_SECRET_MASTER99_FIXTURE'}
 ConvertTo-SecureString $v -AsPlainText -Force
}
$global:LASTEXITCODE=0
if($env:MASTER99_FIXTURE_CASE -ceq 'privacy'){& (Join-Path $PSScriptRoot 'run_master99_live_round_privacy_check.ps1')}elseif($env:MASTER99_FIXTURE_CASE -like 'master101*'){& (Join-Path $PSScriptRoot 'run_master99_live_verification.ps1') -Master101}else{& (Join-Path $PSScriptRoot 'run_master99_live_verification.ps1')}
exit $LASTEXITCODE
'@
try{
    New-Item -ItemType Directory -Path $fixtureRoot|Out-Null
    Set-Content -LiteralPath $owner -Value $fixtureId
    foreach($scenario in @('combined','privacy','badjson','master101','master101-missing-cleanup')){
        $case=Join-Path $fixtureRoot $scenario;$caseTools=Join-Path $case 'tools';$backend=Join-Path $case 'Backend\CloudflareMultiplayerPoC'
        foreach($dir in @($caseTools,(Join-Path $backend 'staging'),(Join-Path $backend 'scripts'),(Join-Path $backend 'node_modules\tsx'))){New-Item -ItemType Directory -Path $dir -Force|Out-Null}
        foreach($name in @('run_master99_live_verification.ps1','run_master99_live_round_privacy_check.ps1','master99_safe_evidence.ps1','master92_acceptance_evidence.ps1')){Copy-Item -LiteralPath (Join-Path $tools $name) -Destination $caseTools}
        Copy-Item -LiteralPath (Join-Path $root 'Backend\CloudflareMultiplayerPoC\wrangler.staging.jsonc') -Destination $backend
        Copy-Item -LiteralPath (Join-Path $root 'Backend\CloudflareMultiplayerPoC\staging\targets.json') -Destination (Join-Path $backend 'staging')
        foreach($name in @('master99-live-verification.ts','master99-live-round-privacy.ts')){Set-Content -LiteralPath (Join-Path $backend ('scripts\'+$name)) -Value '// not executed'}
        Set-Content -LiteralPath (Join-Path $backend 'node_modules\tsx\package.json') -Value '{}'
        Set-Content -LiteralPath (Join-Path $caseTools 'master92_private_stdin.ps1') -Value $stub -Encoding utf8
        Set-Content -LiteralPath (Join-Path $caseTools 'fixture.ps1') -Value $wrapper -Encoding utf8
        $caseValue=$json|ConvertFrom-Json
        if($scenario -ceq 'privacy'){$caseValue.mode='privacy-only';$caseValue.acceptance=$null}
        if($scenario -ceq 'master101'){$caseValue.privacy|Add-Member -NotePropertyName priorRoomCleanup -NotePropertyValue 'PASS'}
        $caseValue|ConvertTo-Json -Depth 12|Set-Content -LiteralPath (Join-Path $backend 'fixture-response.json') -Encoding utf8
        $p=New-Object Diagnostics.Process
        try{
            $s=New-Object Diagnostics.ProcessStartInfo;$s.FileName=$engine
            $s.Arguments=ConvertTo-AndroidProcessArguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',(Join-Path $caseTools 'fixture.ps1'))
            $s.UseShellExecute=$false;$s.CreateNoWindow=$true;$s.RedirectStandardOutput=$true;$s.RedirectStandardError=$true;$s.EnvironmentVariables['MASTER99_FIXTURE_CASE']=$scenario
            $p.StartInfo=$s;[void]$p.Start();$out=$p.StandardOutput.ReadToEndAsync();$err=$p.StandardError.ReadToEndAsync()
            if(-not $p.WaitForExit(20000)){$p.Kill();throw 'fixture_timeout'}
            if(-not $out.Wait(5000) -or -not $err.Wait(5000)){throw 'fixture_drain_failed'}
            Assert-Fixture (-not ($out.Result+$err.Result).Contains($marker)) 'launcher output contains no fixture input'
            $is101=$scenario -like 'master101*'
            $reportPath=if($is101){'Saved\Master10_1\LIVE_VERIFICATION_REPORT.md'}else{'MASTER_9_9_LIVE_VERIFICATION_REPORT.md'}
            $savedRoot=if($is101){'Saved\Master10_1'}else{'Saved\Master9_9'}
            $report=Get-Content -LiteralPath (Join-Path $case $reportPath) -Raw
            Assert-Fixture (-not $report.Contains($marker)) 'report contains no fixture input'
            $saved=Get-ChildItem -LiteralPath (Join-Path $case $savedRoot) -Recurse -Filter verification.json|Select-Object -First 1
            $savedValue=Get-Content -LiteralPath $saved.FullName -Raw|ConvertFrom-Json
            if($scenario -cin @('badjson','master101-missing-cleanup')){Assert-Fixture ($p.ExitCode -ne 0 -and $savedValue.failureCode -ceq 'child_result_invalid-cleanup_unresolved') 'invalid child output fails closed'}
            else{Assert-Fixture ($p.ExitCode -eq 0 -and $savedValue.status -ceq 'PASS') 'eight hidden prompts, one private process, sanitized report'}
        }finally{$p.Dispose()}
    }
    Write-Output ('PASS: PowerShell '+$PSVersionTable.PSVersion+', '+$count+' offline checks; no live authentication, ADB or external network.')
}finally{
    if(Test-Path -LiteralPath $fixtureRoot){
        $resolved=[IO.Path]::GetFullPath((Resolve-Path -LiteralPath $fixtureRoot).Path)
        if(-not $resolved.StartsWith($tempParent.TrimEnd([char[]]'\/')+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase) -or
           [IO.Path]::GetFileName($resolved) -cne ('dominonline-master99-fixture-'+$fixtureId) -or (Get-Content -LiteralPath $owner -Raw).Trim() -cne $fixtureId){throw 'fixture_cleanup_path_invalid'}
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
