param(
    [string]$Editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
)

$ErrorActionPreference = 'Stop'
if (Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
    throw 'Run Unreal workflows sequentially.'
}

$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot = Join-Path $projectRoot ('Saved\Master10_4\Win64-Automation-' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ') + '-' + [guid]::NewGuid().ToString('N'))
$automationRoot = Join-Path $runRoot 'Automation'
New-Item -ItemType Directory -Path $automationRoot -Force | Out-Null

$inputIni = Get-Content (Join-Path $projectRoot 'Config\DefaultInput.ini') -Raw
$engineIni = Get-Content (Join-Path $projectRoot 'Config\DefaultEngine.ini') -Raw
$controllerCpp = Get-Content (Join-Path $projectRoot 'Source\Dominonline\DominoPlayerController.cpp') -Raw
$environmentCpp = Get-Content (Join-Path $projectRoot 'Source\Dominonline\DominoCafeEnvironmentV2.cpp') -Raw
if ($inputIni -notmatch '(?m)^bShowVirtualJoystick=False\s*$' -or
    $inputIni -notmatch '(?m)^DefaultTouchInterface=None\s*$' -or
    $engineIni -notmatch '(?m)^bShowVirtualJoystick=False\s*$' -or
    $engineIni -notmatch '(?m)^DefaultTouchInterface=None\s*$' -or
    $controllerCpp -notmatch 'ActivateTouchInterface\(nullptr\)' -or
    $environmentCpp -notmatch 'AutoExposureMethod = EAutoExposureMethod::AEM_Histogram') {
    throw 'MASTER 10.4 static input/exposure policy check failed.'
}

$argsText = '"{0}\Dominonline.uproject" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -ExecCmds="Automation RunTests StartsWith:Dominonline.Master10_4" -TestExit="Automation Test Queue Empty" -ReportExportPath="{1}" -abslog="{2}\unreal.log"' -f $projectRoot, $automationRoot, $runRoot
$process = Start-Process -FilePath $Editor -ArgumentList $argsText -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
try {
    if (-not $process.WaitForExit(600000)) {
        Stop-Process -InputObject $process -Force
        throw 'Unreal Win64 automation timed out; evidence was preserved.'
    }
    $process.Refresh()
    $indexPath = Join-Path $automationRoot 'index.json'
    if (-not (Test-Path $indexPath)) { throw "Automation report was not created: $indexPath" }
    $result = Get-Content -LiteralPath $indexPath -Raw | ConvertFrom-Json
    if ($process.ExitCode -ne 0 -or [int]$result.failed -ne 0 -or ([int]$result.succeeded + [int]$result.succeededWithWarnings) -lt 2) {
        throw "MASTER 10.4 automation failed: $runRoot"
    }
    $summary = [ordered]@{
        status = 'PASS'
        succeeded = [int]$result.succeeded
        succeededWithWarnings = [int]$result.succeededWithWarnings
        failed = [int]$result.failed
        scope = 'Win64 UnrealEditor -NullRHI automation; physical Android touch hardware remains a separate check.'
        evidence = $runRoot
    }
    $summary | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $runRoot 'summary.json') -Encoding utf8
    $summary | ConvertTo-Json -Depth 5
}
finally {
    if (-not $process.HasExited) { Stop-Process -InputObject $process -Force }
    $process.Dispose()
}
