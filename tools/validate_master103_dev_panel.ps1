param([switch]$StagingDiagnostics,[string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe')
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal workflows sequentially.'}
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$run=Join-Path $root ('Saved\Master10_3\Rendered-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+[guid]::NewGuid().ToString('N'))
$screens=Join-Path $run 'Screens';New-Item -ItemType Directory -Path $screens -Force|Out-Null
$argsText='"{0}\Dominonline.uproject" /Game/Maps/CafeGameplay_V2 -game -d3d11 -Windowed -ForceRes -ResX=1280 -ResY=720 -RenderOffscreen -NoShaderWorker -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -DominoNetworkFixture -Master103Screens="{1}" -ExecCmds="Automation RunTests ^Dominonline.Master10_3." -TestExit="Automation Test Queue Empty" -ReportExportPath="{2}\Automation" -abslog="{2}\unreal.log"' -f $root,$screens,$run
if($StagingDiagnostics){$argsText+=' -DominonlineStaging'} # Only read-only, unauthenticated staging /health probes.
$p=Start-Process -FilePath $Editor -ArgumentList $argsText -WorkingDirectory $root -WindowStyle Hidden -PassThru
try{
    $deadline=[DateTime]::UtcNow.AddMinutes(4)
    while(-not $p.WaitForExit(1000)){if([DateTime]::UtcNow -gt $deadline){Stop-Process -InputObject $p -Force;throw 'Dev QA verification timeout'}}
    $p.Refresh();$j=Get-Content (Join-Path $run 'Automation\index.json') -Raw|ConvertFrom-Json
    if($p.ExitCode -ne 0 -or $j.failed -ne 0 -or ([int]$j.succeeded+[int]$j.succeededWithWarnings) -ne 2){throw ('Dev QA verification failed: '+$run)}
    Add-Type -AssemblyName System.Drawing
    $files=@(Get-ChildItem $screens -File -Filter *.png);if($files.Count -ne 5){throw 'Expected five developer QA captures'}
    $manifest=@(foreach($f in $files){$im=[Drawing.Image]::FromFile($f.FullName);try{if($f.Name -notmatch '_(\d+)x(\d+)_'-or $im.Width -ne [int]$Matches[1] -or $im.Height -ne [int]$Matches[2]){throw 'Developer capture dimensions invalid'};[ordered]@{file=$f.Name;width=$im.Width;height=$im.Height;bytes=$f.Length}}finally{$im.Dispose()}})
    $manifest|ConvertTo-Json -Depth 4|Set-Content (Join-Path $run 'screenshot-manifest.json') -Encoding utf8
    [ordered]@{status='PASS';succeeded=[int]$j.succeeded;succeededWithWarnings=[int]$j.succeededWithWarnings;failed=[int]$j.failed;screenshots=$files.Count;scope='Win64 D3D11 offline guest fixture; no real accounts or balances';stagingDiagnostics=[bool]$StagingDiagnostics;evidence=$run}|ConvertTo-Json|Tee-Object -FilePath (Join-Path $run 'summary.json')
}finally{if(-not $p.HasExited){Stop-Process -InputObject $p -Force};$p.Dispose()}
