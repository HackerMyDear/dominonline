param([string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe')
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run rendered P0 separately from other Unreal processes.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot=Join-Path $projectRoot ('Saved\Master8\P0PIE-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot | Out-Null
$arguments='"{0}\Dominonline.uproject" -d3d11 -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -DominoNetworkFixture -DominoDragPIE -ExecCmds="Automation RunTests ^Dominonline.P0.DragPreview.PIE$" -TestExit="Automation Test Queue Empty" -ReportExportPath="{1}\Automation" -DominoDragEvidenceRoot="{1}\Images" -abslog="{1}\unreal.log"' -f $projectRoot,$runRoot
$process=Start-Process -FilePath $Editor -ArgumentList $arguments -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
try{
    Wait-Process -InputObject $process -Timeout 300
    if($process.ExitCode -ne 0){throw "Rendered P0 process failed: $runRoot"}
    $report=Get-Content -LiteralPath (Join-Path $runRoot 'Automation\index.json') -Raw | ConvertFrom-Json
    $images=@(Get-ChildItem -LiteralPath (Join-Path $runRoot 'Images') -File -Filter '*.png')
    if($report.failed -ne 0 -or $report.succeeded -ne 1 -or $images.Count -ne 30){throw "P0 acceptance failed: $runRoot"}
    [ordered]@{status='PASS';succeeded=1;failed=0;rendered='D3D11 PIE';screenshots=$images.Count;input='actual Slate mouse capture/down/move/up';evidence=$runRoot} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'summary.json')
    Get-Content -LiteralPath (Join-Path $runRoot 'summary.json')
}finally{
    if(!$process.HasExited){Stop-Process -InputObject $process -Force;[void]$process.WaitForExit(10000)}
}
