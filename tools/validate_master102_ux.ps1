param([switch]$Capture,[string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe')
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal workflows sequentially.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot=Join-Path $projectRoot ('Saved\Master10_2\'+$(if($Capture){'Rendered-'}else{'Regression-'})+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot|Out-Null
if($Capture){
    $screens=Join-Path $runRoot 'Screens';New-Item -ItemType Directory -Path $screens|Out-Null
    $argsText='"{0}\Dominonline.uproject" /Game/Maps/CafeGameplay_V2 -game -d3d11 -Windowed -ForceRes -ResX=1280 -ResY=720 -RenderOffscreen -NoShaderWorker -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -DominoNetworkFixture -Master100Visual -Master102Visual -Master100Screens="{1}" -ExecCmds="Automation RunTests ^Dominonline.Master10.Visual.Runtime$" -TestExit="Automation Test Queue Empty" -ReportExportPath="{2}\Automation" -abslog="{2}\unreal.log"' -f $projectRoot,$screens,$runRoot
}else{
    $selection='^Dominonline.Master10_2.+^Dominonline.CafeV2.+^Dominonline.PremiumMenu2.+^Dominonline.MobileUsability.+^Dominonline.PremiumGameplay.FurnitureAndTransitions$+^Dominonline.PremiumGameplay.PlacementAlignment$+^Dominonline.PremiumGameplay.LightingScalability$+^Dominonline.AndroidHotfix.Unit.+^Dominonline.Branding.AssetAndLocalization$+^Dominonline.CharacterPresentation.IdentityAssets$+^Dominonline.Master9_6.Unit.PublicRoundPrivacy$+^Dominonline.Transport.ProtocolValidation$+^Dominonline.Master9.Unit.EndpointIsolation$+^Dominonline.Master95.Unit.AndroidStagingAccountConfiguration$'
    $argsText='"{0}\Dominonline.uproject" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -DominoNetworkFixture -ExecCmds="Automation RunTests {1}" -TestExit="Automation Test Queue Empty" -ReportExportPath="{2}\Automation" -abslog="{2}\unreal.log"' -f $projectRoot,$selection,$runRoot
}
$p=Start-Process -FilePath $Editor -ArgumentList $argsText -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
try{
    if(-not $p.WaitForExit(600000)){Stop-Process -InputObject $p -Force;throw 'Unreal validation timeout; evidence preserved.'}
    $p.Refresh()
    $result=Get-Content -LiteralPath (Join-Path $runRoot 'Automation\index.json') -Raw|ConvertFrom-Json
    if($p.ExitCode -ne 0 -or $result.failed -ne 0 -or ([int]$result.succeeded+[int]$result.succeededWithWarnings) -eq 0){throw ('Unreal validation failed: '+$runRoot)}
    $summary=[ordered]@{status='PASS';succeeded=[int]$result.succeeded;succeededWithWarnings=[int]$result.succeededWithWarnings;failed=[int]$result.failed;scope=if($Capture){'Win64 D3D11 local fixture, not Android/live multiplayer'}else{'NullRHI local UI and protocol regressions'};evidence=$runRoot}
    if($Capture){
        Add-Type -AssemblyName System.Drawing
        $images=@(Get-ChildItem -LiteralPath $screens -File -Filter '*.png')
        if($images.Count -ne 50){throw 'Expected exactly 50 screenshots.'}
        $manifest=@(foreach($file in $images){
            $bitmap=[Drawing.Image]::FromFile($file.FullName)
            try{
                if($file.Name -notmatch '_(\d+)x(\d+)_'){throw 'Screenshot size label missing'}
                if($bitmap.Width -ne [int]$Matches[1] -or $bitmap.Height -ne [int]$Matches[2]){throw 'Screenshot dimensions differ from requested viewport'}
                [ordered]@{file=$file.Name;width=$bitmap.Width;height=$bitmap.Height;bytes=$file.Length}
            }finally{$bitmap.Dispose()}
        })
        $manifest|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $runRoot 'screenshot-manifest.json') -Encoding utf8
        $summary.screenshots=$images.Count
    }
    $summary|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $runRoot 'summary.json') -Encoding utf8
    $summary|ConvertTo-Json -Depth 5
}finally{if(-not $p.HasExited){Stop-Process -InputObject $p -Force};$p.Dispose()}
