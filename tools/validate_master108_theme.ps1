param(
    [ValidateSet('Regression','Stitch','ES31','ES31Portrait')][string]$Suite='Regression',
    [string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
)
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal workflows sequentially.'}
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$out=Join-Path $root ('Saved\Master10_8_UnifiedTheme\'+$Suite)
New-Item -ItemType Directory -Path $out -Force | Out-Null
$report=Join-Path $out 'Automation'
$common='-unattended -nosound -nop4 -nosplash -NoAutoSave -DominoNetworkFixture -ini:Engine:[/Script/Engine.AutomationTestSettings]:DefaultInteractiveFramerate=3'
if($Suite -eq 'Regression'){
    $mode='-game -nullrhi'
    $filter='StartsWith:Dominonline.Account.Unit+StartsWith:Dominonline.AndroidHotfix.Unit+StartsWith:Dominonline.CafeV2+StartsWith:Dominonline.Master10_5.Guest+StartsWith:Dominonline.Master105.Transport+StartsWith:Dominonline.MobileUsability+StartsWith:Dominonline.PremiumMenu2+StartsWith:Dominonline.Transport.+Dominonline.MainMenu+Dominonline.DominoVsComputer+Dominonline.OfflineBot.DecisionRules+Dominonline.Master10_4.Input.VirtualJoystickAndTouchPlacement+Dominonline.Master10_8.UnifiedTheme.LayerRestoration'
    $minimum=55
}elseif($Suite -eq 'Stitch'){
    $mode='-game -d3d11 -RenderOffscreen -ResX=1280 -ResY=720'
    $filter='StartsWith:Dominonline.PremiumMenu2+Dominonline.AndroidHotfix.Unit.ResponsiveLayout+Dominonline.AndroidHotfix.Unit.Preference+Dominonline.AndroidHotfix.Unit.OrientationState+Dominonline.AndroidHotfix.Unit.CameraControlMath+Dominonline.MainMenu+Dominonline.Account.Visual.OfflineGuestNavigation+Dominonline.Palette.Visual.Surfaces'
    $minimum=10
}else{
    $mode='/Game/Maps/CafeGameplay_V2 -game -d3d11 -FeatureLevelES31 -RenderOffscreen -ResX=1280 -ResY=720 -NoRemoteShaderCompile'
    if($Suite -eq 'ES31Portrait'){$mode=$mode.Replace('-ResX=1280 -ResY=720','-ResX=720 -ResY=1280 -UnifiedThemePortrait')}
    $filter='Dominonline.Master10_8.UnifiedTheme.LiveES31'
    $minimum=1
}
$argsText='"{0}\Dominonline.uproject" {1} {2} -ExecCmds="Automation RunTests {3}" -TestExit="Automation Test Queue Empty" -ReportExportPath="{4}" -abslog="{5}\unreal.log"' -f $root,$mode,$common,$filter,$report,$out
$process=Start-Process -FilePath $Editor -ArgumentList $argsText -WorkingDirectory $root -WindowStyle Hidden -PassThru
try{
    while(-not $process.WaitForExit(1000)){
        if(([DateTime]::Now-$process.StartTime).TotalMinutes -gt 20){Stop-Process -InputObject $process -Force;throw 'Validation timed out; evidence preserved.'}
    }
    $process.Refresh()
    $result=Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    $passed=[int]$result.succeeded+[int]$result.succeededWithWarnings
    if($process.ExitCode -ne 0 -or [int]$result.failed -ne 0 -or $passed -lt $minimum){throw "Validation failed: $out"}
    [ordered]@{suite=$Suite;status='PASS';passed=$passed;failed=[int]$result.failed;report=$report} | ConvertTo-Json | Tee-Object -FilePath (Join-Path $out 'summary.json')
}finally{$process.Dispose()}
