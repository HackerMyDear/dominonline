param([ValidateSet('BeforeStart','OwnTurn','OtherTurn')][string]$Scenario='OwnTurn')
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run failure QA separately from other Unreal processes.'}
if(Get-NetUDPEndpoint -LocalPort 19877 -ErrorAction SilentlyContinue){throw 'Fixture port is occupied.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot=Join-Path $projectRoot ('Saved\Master7\HostLoss-'+$Scenario+'-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot | Out-Null
$processes=@();$deadline=[DateTime]::UtcNow.AddSeconds(240)
function Read-State([string]$Name){$p=Join-Path $runRoot $Name;if(Test-Path -LiteralPath $p){try{return Get-Content -LiteralPath $p -Raw | ConvertFrom-Json}catch{return $null}};return $null}
function Wait-For([scriptblock]$Condition,[string]$Description){while([DateTime]::UtcNow -lt $deadline){if(& $Condition){return};foreach($process in $processes){if($process.HasExited){throw 'Fixture process exited.'}};Start-Sleep -Milliseconds 250};throw "Timed out: $Description; $runRoot"}
try{
    foreach($seat in 0..3){
        $arguments='"{0}\Dominonline.uproject" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -port=19877 -MULTIHOME=127.0.0.1 -DominoNetworkFixture -DominoBrandNetworkValidation -DominoMaster6Failure -DominoNetworkRoot="{1}" -ExecCmds="Domino.TestEncryptedRoom {2}" -abslog="{1}\process{2}.log"' -f $projectRoot,$runRoot,$seat
        $processes+=Start-Process -FilePath 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' -ArgumentList $arguments -WindowStyle Hidden -PassThru -WorkingDirectory $projectRoot
    }
    $processes.Id | Set-Content -LiteralPath (Join-Path $runRoot 'process-ids.txt')
    Write-Output "Failure evidence: $runRoot"
    Wait-For { $ready=@(0..3 | Where-Object {(Read-State "seat$_.json").connected -eq 4});$ready.Count -eq 4 } 'four connected lobby replicas'
    $drop=3
    if($Scenario -ne 'BeforeStart'){
        Set-Content -LiteralPath (Join-Path $runRoot 'start-match') -Value 'start'
        Wait-For {(Read-State 'failure-state0.json').hand_active} 'active match'
        if($Scenario -eq 'OwnTurn'){
            Wait-For {(Read-State 'failure-state0.json').turn -in @(1,2,3)} 'a non-host current turn'
            $drop=(Read-State 'failure-state0.json').turn
        }else{$turn=(Read-State 'failure-state0.json').turn;$drop=@(1,2,3 | Where-Object {$_ -ne $turn})[0]}
    }
    Set-Content -LiteralPath (Join-Path $runRoot "leave-$drop") -Value 'leave'
    Wait-For {$s=Read-State 'failure-state0.json';$s.connected -eq 3 -and !$s.connections[$drop]} 'server releases human connection'
    $afterDrop=Read-State 'failure-state0.json'
    if($Scenario -ne 'BeforeStart' -and $afterDrop.bots[$drop]){throw 'Four-human room unexpectedly changed its existing no-bot policy.'}
    $deadlineProgress=$false
    if($Scenario -eq 'OwnTurn'){
        Wait-For {$s=Read-State 'failure-state0.json';$s.hand_active -and $s.turn -ne $drop -and ($s.played -gt $afterDrop.played -or $s.pass_serial -gt $afterDrop.pass_serial)} 'authoritative move/pass deadline advances disconnected turn'
        $deadlineProgress=$true
    }
    $afterDrop | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $runRoot 'after-drop.json') -Encoding utf8
    Wait-For {Test-Path -LiteralPath (Join-Path $runRoot "recovered$drop.json")} 'departing player menu cleanup'
    Set-Content -LiteralPath (Join-Path $runRoot 'leave-0') -Value 'host leaves'
    Wait-For { $menus=@(0..3 | Where-Object {Test-Path -LiteralPath (Join-Path $runRoot "recovered$_.json")});$menus.Count -eq 4 } 'all menus after host departure'
    [ordered]@{status='PASS';scenario=$Scenario;departed_seat=$drop;human_connected_after_drop=3;bot_substitution=$false;disconnected_policy='existing four-human room move/pass deadlines';disconnected_turn_deadline_advanced=$deadlineProgress;host_left=$true;clean_menus=4;disconnect_mode='real controller menu travel closes UDP; graceful leave';reconnection='bounded client recovery; no host migration; host-loss timeout cleans menus';evidence=$runRoot} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'summary.json') -Encoding utf8
    Get-Content -LiteralPath (Join-Path $runRoot 'summary.json')
}finally{foreach($process in $processes){if(!$process.HasExited){Stop-Process -InputObject $process -Force -ErrorAction SilentlyContinue};[void]$process.WaitForExit(10000)}}
