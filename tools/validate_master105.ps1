param([string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe',
    [string]$OutputDirectory='Saved\Master10_5\Win64Validation')
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal workflows sequentially.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot=Join-Path $projectRoot $OutputDirectory
New-Item -ItemType Directory -Path $runRoot -Force|Out-Null
# The world-rendering hotfix test has a separate mandatory ES3.1 launch script.
$selection='StartsWith:Dominonline.Master105+StartsWith:Dominonline.Master10_5.Guest+Dominonline.Master9.Unit.EndpointIsolation+Dominonline.Master95.Unit.AndroidStagingAccountConfiguration+StartsWith:Dominonline.Master10_4+Dominonline.Master10_3.Policy+StartsWith:Dominonline.PremiumMenu2+Dominonline.AndroidHotfix.Unit.ResponsiveLayout+Dominonline.MainMenu+Dominonline.Account.Visual.OfflineGuestNavigation+Dominonline.Palette.Visual.Surfaces+Dominonline.CafeV2.LightingContract+Dominonline.Master10_2.RoomBrowser.PrivacyContract'
$arguments='"{0}\Dominonline.uproject" -game -d3d11 -RenderOffscreen -unattended -nosound -nop4 -nosplash -NoAutoSave -ResX=1280 -ResY=720 -ExecCmds="Automation RunTests {1}" -TestExit="Automation Test Queue Empty" -ReportExportPath="{2}\Automation" -abslog="{2}\unreal.log"' -f $projectRoot,$selection,$runRoot
$process=Start-Process -FilePath $Editor -ArgumentList $arguments -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
try{
    while(-not $process.WaitForExit(1000)){
        if(([DateTime]::Now-$process.StartTime).TotalMinutes -gt 10){Stop-Process -InputObject $process -Force;throw 'MASTER 10.5 validation timed out; logs preserved.'}
    }
    $process.Refresh()
    $result=Get-Content -LiteralPath (Join-Path $runRoot 'Automation/index.json') -Raw|ConvertFrom-Json
    $required=@('Dominonline.Master105.Transport.BoundedConnectionAndRetry','Dominonline.Master105.Transport.TerminalFailuresCannotRetry','Dominonline.Master105.Transport.HttpTransientAndTerminalRetryPolicy','Dominonline.Master105.Transport.CancelConnectingSocket','Dominonline.Master10_5.Guest.StitchFeaturePromptsAndNoRpc','Dominonline.Master10_5.Guest.SessionVerificationPreservesForms','Dominonline.Master10_4.Visual.MobileAdaptiveExposure','Dominonline.CafeV2.LightingContract')
    $passed=@($result.tests | Where-Object state -eq 'Success' | ForEach-Object fullTestPath)
    $missing=@($required | Where-Object {$_ -notin $passed})
    if($process.ExitCode -ne 0 -or $result.failed -ne 0 -or ([int]$result.succeeded+[int]$result.succeededWithWarnings) -lt 20 -or $missing.Count -gt 0){throw "MASTER 10.5 tests failed: $runRoot"}
    $summary=[ordered]@{status='PASS';succeeded=([int]$result.succeeded+[int]$result.succeededWithWarnings);failed=[int]$result.failed;scope='Isolated Win64 native UI/transport tests; no authenticated live RPC or Android hardware proof'}
    $summary|ConvertTo-Json|Tee-Object -FilePath (Join-Path $runRoot 'summary.json')
}finally{$process.Dispose()}
