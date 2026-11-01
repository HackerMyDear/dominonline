$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal fixtures sequentially.'}
if(Get-NetUDPEndpoint -LocalPort 19877 -ErrorAction SilentlyContinue){throw 'Fixture UDP port is occupied.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot=Join-Path $projectRoot ('Saved\Master7\InvalidProof-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot|Out-Null
$processes=@();$deadline=[DateTime]::UtcNow.AddSeconds(150)
function Read-State([int]$Seat){$path=Join-Path $runRoot "reconnect-state$Seat.json";if(Test-Path -LiteralPath $path){try{return Get-Content -LiteralPath $path -Raw|ConvertFrom-Json}catch{return $null}};return $null}
function Wait-For([scriptblock]$Condition,[string]$Description){while([DateTime]::UtcNow -lt $deadline){if(& $Condition){return};foreach($process in $processes){if($process.HasExited){throw "Process exited: $Description"}};Start-Sleep -Milliseconds 150};throw "Timed out: $Description; $runRoot"}
try{
    foreach($seat in 0..3){
        $bad=if($seat -eq 2){'-DominoMaster7BadProof'}else{''}
        $arguments='"{0}\Dominonline.uproject" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -port=19877 -MULTIHOME=127.0.0.1 -DominoNetworkFixture -DominoBrandNetworkValidation -DominoBrandReturnValidation -DominoMaster6Network -DominoMaster7Network -DominoFixtureSeed=600001 {3} -DominoNetworkRoot="{1}" -ExecCmds="Domino.TestEncryptedRoom {2}" -abslog="{1}\process{2}.log"' -f $projectRoot,$runRoot,$seat,$bad
        $processes+=Start-Process -FilePath 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' -ArgumentList $arguments -WindowStyle Hidden -PassThru -WorkingDirectory $projectRoot
    }
    $processes.Id|Set-Content -LiteralPath (Join-Path $runRoot 'process-ids.txt')
    Write-Output "Invalid-proof evidence: $runRoot"
    Wait-For { @(0..3|Where-Object{(Read-State $_).ready}).Count -eq 4 } 'four enrolled encrypted controllers'
    $before=Read-State 2
    Set-Content -LiteralPath (Join-Path $runRoot 'drop2-cycle1') -Value 'BeforeFirstMove'
    Wait-For { (Read-State 0).connected -eq 3 } 'server sees actual connection departure'
    Wait-For { $s=Read-State 2;$s.menu -and !$s.room_metadata -and !$s.overlay -and $s.netmode -eq 0 -and $s.error -eq 'RECONNECT_PROOF_INVALID' } 'forged proof rejected and client safely returns to menu'
    $after=Read-State 2;$hostState=Read-State 0
    if($hostState.connected -ne 3 -or $after.ready -or $after.epoch -ne 0 -or $after.other_private_tiles -ne 0){throw 'Invalid proof gained ownership or leaked private state.'}
    [ordered]@{status='PASS';processes=4;transport='real encrypted UDP loopback';injection='explicit Editor-only fixture sends invalid signature over actual owning-controller RPC';before=$before;rejected=$after;server=$hostState;no_restored_seat=$true;client_menu_clean=$true;evidence=$runRoot}|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $runRoot 'summary.json') -Encoding utf8
    Get-Content -LiteralPath (Join-Path $runRoot 'summary.json')
}finally{foreach($process in $processes){if(!$process.HasExited){Stop-Process -InputObject $process -Force -ErrorAction SilentlyContinue};[void]$process.WaitForExit(10000)}}
