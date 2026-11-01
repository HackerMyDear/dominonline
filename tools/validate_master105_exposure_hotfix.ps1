param(
    [string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe',
    [int]$TimeoutMinutes=20
)
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal workflows sequentially.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot=Join-Path $projectRoot 'Saved\Master10_5_ExposureHotfix\Win64ES31'
New-Item -ItemType Directory -Path $runRoot -Force|Out-Null
$automationDir=Join-Path $runRoot 'Automation'
# Remove stale reports only, within this explicit test output directory. Screens are
# accepted only when their timestamps are from the current run.
$started=[DateTime]::UtcNow
$index=Join-Path $automationDir 'index.json'
if(Test-Path -LiteralPath $index){Remove-Item -LiteralPath $index}
$selection='Dominonline.Master10_5.ExposureHotfix.MobileES31WorldVisible+Dominonline.Master10_4.Input.VirtualJoystickAndTouchPlacement'
# Process-local shader limits: this host exposes 20 logical cores, reserving16
# keeps four local workers. No persistent engine/project shader setting changes.
$shaderLimits='-ini:Engine:[DevOptions.Shaders]:ShaderCompilerCoreCountThreshold=999 -ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=16 -ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreadsDuringGame=16 -ini:Engine:[DevOptions.Shaders]:bAllowCompilingThroughWorkers=True'
$arguments='"{0}\Dominonline.uproject" /Game/Maps/CafeGameplay_V2 -game -d3d11 -FeatureLevelES31 -RenderOffscreen -DominoNetworkFixture -NoRemoteShaderCompile {4} -unattended -nosound -nop4 -nosplash -NoAutoSave -ResX=1280 -ResY=720 -ExposureHotfixOutput="{1}" -ExecCmds="Automation RunTests {2}" -TestExit="Automation Test Queue Empty" -ReportExportPath="{3}" -abslog="{1}\unreal.log"' -f $projectRoot,$runRoot,$selection,$automationDir,$shaderLimits
$process=Start-Process -FilePath $Editor -ArgumentList $arguments -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
try{
    while(-not $process.WaitForExit(1000)){
        if(([DateTime]::Now-$process.StartTime).TotalMinutes -gt $TimeoutMinutes){Stop-Process -InputObject $process -Force;throw "Mobile ES3.1 validation timed out; logs preserved: $runRoot"}
    }
    $process.Refresh()
    if(-not(Test-Path -LiteralPath $index)){throw "Mobile ES3.1 run produced no automation report. Inspect $runRoot\unreal.log"}
    $result=Get-Content -LiteralPath $index -Raw|ConvertFrom-Json
    $required='Dominonline.Master10_5.ExposureHotfix.MobileES31WorldVisible'
    $test=@($result.tests|Where-Object fullTestPath -eq $required)
    if($process.ExitCode -ne 0 -or $result.failed -ne 0 -or $test.Count -ne 1 -or $test[0].state -ne 'Success'){throw "Mobile ES3.1 exposure validation failed: $runRoot"}
    $runtimeFile=Join-Path $runRoot 'runtime-settings.json'
    $runtime=Get-Content -LiteralPath $runtimeFile -Raw|ConvertFrom-Json
    foreach($stage in @('menu','overheadGameplay','seatedGameplay')){
        if($runtime.$stage.worldFeatureLevel -ne 'ES3_1'){throw "Runtime $stage is not ES3.1; no mobile preview PASS is claimed."}
        if($runtime.$stage.virtualJoystickConfigured -or $runtime.$stage.activeTouchInterface){throw 'Virtual joystick/touch interface regression.'}
    }
    if(@($runtime.captures).Count -lt 3){throw 'Missing world-only evidence captures.'}
    foreach($capture in $runtime.captures){
        $file=Get-Item -LiteralPath $capture.file
        if($capture.slateAndUmgIncluded -or $file.LastWriteTimeUtc -lt $started -or $file.Length -lt 10000 -or $capture.nonBlackFraction -le .25 -or $capture.centerNonBlackFraction -le .45){throw "Invalid or black world-only capture: $($capture.name)"}
        if($capture.meanDisplayLuma -ge .80 -or $capture.centerMeanDisplayLuma -ge .88 -or $null -eq $capture.clippedChannelFraction -or $capture.clippedChannelFraction -ge .10){throw "Whitewashed or broadly clipped world-only capture: $($capture.name)"}
    }
    $summary=[ordered]@{
        status='PASS';featureLevel='ES3_1';renderer='Win64 D3D11 mobile forward preview';
        testsPassed=([int]$result.succeeded+[int]$result.succeededWithWarnings);testsFailed=[int]$result.failed;
        worldOnlyCaptures=@($runtime.captures).Count;physicalAndroid='UNTESTED';runtimeEvidence=$runtimeFile
    }
    $summary|ConvertTo-Json|Tee-Object -FilePath (Join-Path $runRoot 'summary.json')
}finally{$process.Dispose()}
