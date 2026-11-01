param(
    [string]$Editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
)
$ErrorActionPreference = 'Stop'
if (Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
    throw 'Close the active Unreal session before running UI validation.'
}
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot = Join-Path $projectRoot 'Saved\StitchUI'
$reportRoot = Join-Path $runRoot 'Automation'
New-Item -ItemType Directory -Path $reportRoot -Force | Out-Null
# The visual test uses isolated in-memory account, inventory and tournament
# transports. Screens are actual UMG renders, including phone-size targets.
$filter = 'StartsWith:Dominonline.PremiumMenu2+Dominonline.AndroidHotfix.Unit.ResponsiveLayout+Dominonline.AndroidHotfix.Unit.Preference+Dominonline.AndroidHotfix.Unit.OrientationState+Dominonline.AndroidHotfix.Unit.CameraControlMath+Dominonline.MainMenu+Dominonline.Account.Visual.OfflineGuestNavigation+Dominonline.Palette.Visual.Surfaces'
$argumentText = '"{0}\Dominonline.uproject" -game -d3d11 -RenderOffscreen -unattended -nosound -nop4 -nosplash -NoAutoSave -ResX=1280 -ResY=720 -ExecCmds="Automation RunTests {1}" -TestExit="Automation Test Queue Empty" -ReportExportPath="{2}" -abslog="{3}\validation.log"' -f $projectRoot,$filter,$reportRoot,$runRoot
$process = Start-Process -FilePath $Editor -ArgumentList $argumentText -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
try {
    while (-not $process.WaitForExit(1000)) {
        if (([DateTime]::Now - $process.StartTime).TotalMinutes -gt 10) {
            Stop-Process -InputObject $process -Force
            throw 'UI validation timed out; logs were preserved.'
        }
    }
    $process.Refresh()
    $result = Get-Content -LiteralPath (Join-Path $reportRoot 'index.json') -Raw | ConvertFrom-Json
    if ($process.ExitCode -ne 0 -or [int]$result.failed -ne 0 -or ([int]$result.succeeded + [int]$result.succeededWithWarnings) -lt 10) {
        throw "UI validation failed. Inspect $runRoot"
    }
    [ordered]@{
        status='PASS'
        succeeded=[int]$result.succeeded + [int]$result.succeededWithWarnings
        failed=[int]$result.failed
        screenshots=(Join-Path $runRoot 'Screens')
        scope='Win64 D3D11 UMG renders at 1280x720, 360x800 and 720x1280; physical Android device checks remain separate.'
    } | ConvertTo-Json | Tee-Object -FilePath (Join-Path $runRoot 'summary.json')
}
finally { $process.Dispose() }
