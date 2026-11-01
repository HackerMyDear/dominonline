param(
    [string]$ApkPath='',
    [string]$Serial='',
    [ValidateRange(30,900)][int]$CollectSeconds=300,
    [switch]$PreflightOnly
)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'android_verification_helpers.ps1')
$projectRoot=Split-Path -Parent $PSScriptRoot
if(-not $ApkPath){$ApkPath=Join-Path $projectRoot 'Saved\Master10_7_TranslucentMenu\AndroidDevelopment_20261030\Dominonline-arm64.apk'}
$expectedHash='0515C699B47F332B0CB5AA9027AC5468BA888AF9577CA57038F42ACC500F1593'
$package='com.poslandika.dominonline'
$runRoot=Join-Path $projectRoot ('Saved\Master10_6_MobileLightingBalance\Android-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot|Out-Null
$result=[ordered]@{utc=[DateTime]::UtcNow.ToString('o');status='BLOCKED';apkIntegrity='UNTESTED';packageMetadata='UNTESTED';signature='UNTESTED';stagingSourceIsolation='UNTESTED';installation='UNTESTED';launch='UNTESTED';logCapture='UNTESTED';failureCode='';operatorObservations=[ordered]@{login='UNTESTED';guest='UNTESTED';dragPreview='UNTESTED';onlineReconnect='UNTESTED'};observationSource='operator attestation, not automatic proof';eventCounts=[ordered]@{}}
$phase='apk_preflight';$logcat=$null;$writer=$null
try{
    if(-not(Test-Path -LiteralPath $ApkPath -PathType Leaf)){throw 'apk_missing'}
    $ApkPath=(Resolve-Path -LiteralPath $ApkPath).Path
    $hash=(Get-FileHash -LiteralPath $ApkPath -Algorithm SHA256).Hash
    if($hash -cne $expectedHash){throw 'apk_hash_mismatch'}
    $result.apkIntegrity='PASS';$result.apkSha256=$hash;$result.apkBytes=(Get-Item -LiteralPath $ApkPath).Length
    # The byte pin above is the audited Autonomous Perfection staging artifact (23/23 verifier checks). A new
    # build must be audited and this pin reviewed before this helper will install it.
    $sdkRoots=@($env:ANDROID_HOME,$env:ANDROID_SDK_ROOT,(Join-Path $env:LOCALAPPDATA 'Android\Sdk'),'D:\Game\Android\Sdk')|Where-Object {$_ -and (Test-Path -LiteralPath (Join-Path $_ 'build-tools'))}
    $aapt=$null
    foreach($sdk in $sdkRoots){$aapt=Get-ChildItem -LiteralPath (Join-Path $sdk 'build-tools') -Directory|Sort-Object Name -Descending|ForEach-Object {Join-Path $_.FullName 'aapt.exe'}|Where-Object {Test-Path -LiteralPath $_}|Select-Object -First 1;if($aapt){break}}
    if(-not $aapt){throw 'android_build_tools_missing'}
    $badging=Invoke-AndroidTool -File $aapt -ToolArgs @('dump','badging',$ApkPath)
    if($badging.ExitCode -ne 0 -or $badging.Text -notmatch "package: name='com\.poslandika\.dominonline' versionCode='1' versionName='1\.0\.0-beta\.1'" -or
       $badging.Text -notmatch "native-code: 'arm64-v8a'" -or $badging.Text -notmatch "targetSdkVersion:'36'" -or
       $badging.Text -notmatch "launchable-activity: name='([A-Za-z0-9_.]+)'" ){throw 'apk_metadata_mismatch'}
    $activity=$Matches[1]
    if($activity -cne 'com.epicgames.unreal.SplashActivity'){throw 'apk_activity_mismatch'}
    $result.packageMetadata='PASS';$result.package=$package;$result.versionName='1.0';$result.versionCode=1
    $java=if($env:JAVA_HOME -and (Test-Path -LiteralPath (Join-Path $env:JAVA_HOME 'bin\java.exe'))){Join-Path $env:JAVA_HOME 'bin\java.exe'}else{(Get-Command java -ErrorAction Stop).Source}
    $signerJar=Join-Path (Split-Path -Parent $aapt) 'lib\apksigner.jar'
    if(-not(Test-Path -LiteralPath $signerJar)){throw 'apk_signer_missing'}
    $sig=Invoke-AndroidTool -File $java -ToolArgs @('-jar',$signerJar,'verify',$ApkPath)
    if($sig.ExitCode -ne 0){throw 'apk_signature_invalid'};$sig.Text=$null;$result.signature='PASS'
    & (Join-Path $PSScriptRoot 'tests\test_master94_android_isolation.ps1') -ProjectRoot $projectRoot|Out-Null
    if(-not $?){throw 'staging_source_isolation_failed'};$result.stagingSourceIsolation='PASS'
    if($PreflightOnly){$result.status='PASS'}else{
        $phase='device_preflight'
        $adbCommand=Get-Command adb.exe -ErrorAction SilentlyContinue
        $adb=if($adbCommand){$adbCommand.Source}else{Join-Path $sdkRoots[0] 'platform-tools\adb.exe'}
        if(-not(Test-Path -LiteralPath $adb)){throw 'adb_missing'}
        $list=Invoke-AndroidTool -File $adb -ToolArgs @('devices','-l')
        if($list.ExitCode -ne 0){throw 'adb_enumeration_failed'}
        $selected=Select-AndroidAuthorizedSerial -DeviceText $list.Text -RequestedSerial $Serial;$list.Text=$null
        function Invoke-Device([string[]]$DeviceArgs){$r=Invoke-AndroidTool -File $adb -ToolArgs (@('-s',$selected)+$DeviceArgs);if($r.ExitCode -ne 0){throw 'adb_device_command_failed'};return $r.Text.Trim()}
        $manufacturer=Invoke-Device @('shell','getprop','ro.product.manufacturer')
        $model=Invoke-Device @('shell','getprop','ro.product.model')
        $abis=Invoke-Device @('shell','getprop','ro.product.cpu.abilist')
        $api=Invoke-Device @('shell','getprop','ro.build.version.sdk')
        if($manufacturer -notmatch '^(?i:HONOR)$' -or $abis -notmatch 'arm64-v8a' -or $api -notmatch '^\d{2,3}$' -or [int]$api -lt 26){throw 'honor_arm64_android26_required'}
        $result.deviceModel=if($model -match '^[A-Za-z0-9_. -]{1,80}$'){$model}else{'unrecognized-model'}
        $result.androidApi=[int]$api
        $installed=Invoke-Device @('shell','pm','path',$package)
        if($installed -match '^package:'){
            $details=Invoke-Device @('shell','dumpsys','package',$package)
            if($details -notmatch '(?m)(pkgFlags|flags)=\[.*\bDEBUGGABLE\b'){throw 'existing_non_development_package_preserved'}
            $details=$null
        }
        $phase='install'
        $install=Invoke-AndroidTool -File $adb -ToolArgs @('-s',$selected,'install','-r',$ApkPath) -Timeout 180000
        if($install.ExitCode -ne 0 -or $install.Text -notmatch '(?m)^Success\s*$'){throw 'apk_install_failed_existing_data_preserved'}
        $install.Text=$null;$result.installation='PASS'
        $phase='launch'
        $launch=Invoke-Device @('shell','am','start','-n',($package+'/'+$activity))
        if($launch -match '(?i)Error:|Exception'){throw 'app_launch_failed'};$launch=$null
        $pidText=Invoke-Device @('shell','pidof',$package)
        $appPid=($pidText -split '\s+')[0];if($appPid -notmatch '^\d+$'){throw 'app_process_not_found'}
        $result.launch='PASS';$phase='log_capture'
        Write-Host ('For '+$CollectSeconds+' seconds, privately test staging login, sign out, guest offline play and drag preview, then authenticated online/reconnect. Never use ADB or chat to enter credentials.')
        $logcat=New-Object Diagnostics.Process;$s=New-Object Diagnostics.ProcessStartInfo
        $s.FileName=$adb;$s.Arguments=ConvertTo-AndroidProcessArguments @('-s',$selected,'logcat','--pid',$appPid,'-T','2000','-v','brief')
        $s.UseShellExecute=$false;$s.CreateNoWindow=$true;$s.RedirectStandardOutput=$true;$s.RedirectStandardError=$true
        $logcat.StartInfo=$s;[void]$logcat.Start();$errorDrain=$logcat.StandardError.ReadToEndAsync()
        $writer=New-Object IO.StreamWriter((Join-Path $runRoot 'sanitized-events.log'),$false,(New-Object Text.UTF8Encoding($false)))
        $deadline=[DateTime]::UtcNow.AddSeconds($CollectSeconds);$pending=$logcat.StandardOutput.ReadLineAsync();$lineCount=0
        while([DateTime]::UtcNow -lt $deadline -and $lineCount -lt 100000){
            if($pending.Wait(100)){
                $line=$pending.Result;if($null -eq $line){break};$lineCount++
                $event=ConvertTo-AndroidSafeEvent $line;$line=$null
                if($event){$writer.WriteLine([DateTime]::UtcNow.ToString('o')+' '+$event);if(-not $result.eventCounts.Contains($event)){$result.eventCounts[$event]=0};$result.eventCounts[$event]++}
                $pending=$logcat.StandardOutput.ReadLineAsync()
            }
        }
        $writer.Dispose();$writer=$null
        if($logcat.HasExited -and [DateTime]::UtcNow -lt $deadline -and $lineCount -lt 100000){throw 'logcat_ended_early'}
        if($lineCount -ge 100000){throw 'logcat_line_budget_reached'}
        if(-not $logcat.HasExited){$logcat.Kill();[void]$logcat.WaitForExit(5000)}
        if(-not $errorDrain.Wait(5000)){throw 'logcat_drain_failed'};$discard=$errorDrain.Result;$discard=$null
        $result.logCapture='PASS';$result.linesInspected=$lineCount
        foreach($name in @('login','guest','dragPreview','onlineReconnect')){
            $answer=Read-Host ($name+' observation: P=observed success, F=observed failure, U=not tested. Enter only P/F/U, never credentials')
            $result.operatorObservations[$name]=ConvertTo-AndroidObservation $answer;$answer=$null
        }
        $result.status='PASS' # Installation/collection workflow only; gameplay statuses remain separate.
    }
}catch{
    # Do not echo exception text, adb output, logcat content, package dumps or invocation data.
    $allowed=@('apk_missing','apk_hash_mismatch','android_build_tools_missing','apk_metadata_mismatch','apk_activity_mismatch','apk_signer_missing','apk_signature_invalid','staging_source_isolation_failed','selected_device_unavailable','connect_one_authorized_device_or_use_serial','honor_arm64_android26_required','existing_non_development_package_preserved','apk_install_failed_existing_data_preserved','app_launch_failed','app_process_not_found','logcat_drain_failed','adb_missing','logcat_ended_early','logcat_line_budget_reached')
    $result.failureCode=if($_.Exception.Message -cin $allowed){$_.Exception.Message}else{$phase+'_failed'}
}finally{
    if($writer){$writer.Dispose()}
    if($logcat){try{if(-not $logcat.HasExited){$logcat.Kill();[void]$logcat.WaitForExit(5000)}}catch{};$logcat.Dispose()}
}
$result|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $runRoot 'android-verification.json') -Encoding utf8
$lines=@('# MASTER 10.6 - Mobile lighting balance Android installation and operator verification','',('UTC: '+$result.utc),('Tool workflow: '+$result.status),('Safe failure code: '+$result.failureCode),'')
foreach($name in @('apkIntegrity','packageMetadata','signature','stagingSourceIsolation','installation','launch','logCapture')){$lines+=('- '+$name+': '+$result[$name])}
$lines+='';$lines+='Operator observations (manual evidence only):'
foreach($name in $result.operatorObservations.Keys){$lines+=('- '+$name+': '+$result.operatorObservations[$name])}
$lines+=@('','Logs contain only fixed diagnostic codes and Boolean readiness flags; raw logcat lines are never saved. No screenshots or account/session files are pulled.','Provider readiness and guest callback logs do not prove successful login or rendered tile dragging. Independent-network four-player gameplay remains UNTESTED. The logcat collector stops after the configured time; the app is left for the operator to sign out normally.')
[IO.File]::WriteAllLines((Join-Path $runRoot 'ANDROID_VERIFICATION_REPORT.md'),$lines,(New-Object Text.UTF8Encoding($false)))
Write-Output ('Android helper status: '+$result.status)
Write-Output ('Sanitized evidence: '+$runRoot)
if($result.status -cne 'PASS'){exit 1}
