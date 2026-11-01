param([string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe',[int]$Seed=600001,[ValidateRange(180,1200)][int]$TimeoutSeconds=960)
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run the four-process fixture separately from other Unreal instances; this host exhausted its commit budget with a fifth instance.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if(Get-NetUDPEndpoint -LocalPort 19877 -ErrorAction SilentlyContinue){throw 'Fixture port 19877 is occupied.'}
$runRoot=Join-Path $projectRoot ('Saved\Master8\UDPReconnect-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot | Out-Null
$processes=@()
try {
    foreach($seat in 0..3){
        $arguments='"{0}\Dominonline.uproject" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -port=19877 -MULTIHOME=127.0.0.1 -DominoNetworkFixture -DominoBrandNetworkValidation -DominoBrandReturnValidation -DominoMaster6Network -DominoMaster7Network -DominoFixtureSeed={3} -DominoNetworkRoot="{1}" -ExecCmds="t.MaxFPS 30,Domino.TestEncryptedRoom {2}" -abslog="{1}\process{2}.log"' -f $projectRoot,$runRoot,$seat,$Seed
        $processes+=Start-Process -FilePath $Editor -ArgumentList $arguments -WindowStyle Hidden -PassThru -WorkingDirectory $projectRoot
        $warmDeadline=[DateTime]::UtcNow.AddSeconds(120)
        while(!(Test-Path -LiteralPath (Join-Path $runRoot "started$seat.json"))){
            if($processes[-1].HasExited -or [DateTime]::UtcNow -gt $warmDeadline){throw "Native LAN startup failed at seat $seat; $runRoot"}
            Start-Sleep -Milliseconds 150
        }
    }
    $processes.Id | Set-Content -LiteralPath (Join-Path $runRoot 'process-ids.txt')
    Write-Output "Full-match evidence: $runRoot"
    function Read-Reconnect([int]$Seat){
        $path=Join-Path $runRoot "reconnect-state$Seat.json"
        if(Test-Path -LiteralPath $path){try{return Get-Content -LiteralPath $path -Raw | ConvertFrom-Json}catch{return $null}}
        return $null
    }
    function Wait-Reconnect([scriptblock]$Condition,[string]$Description,[int]$Seconds=120){
        $until=[DateTime]::UtcNow.AddSeconds($Seconds)
        while([DateTime]::UtcNow -lt $until){
            if(& $Condition){return}
            foreach($process in $processes){if($process.HasExited){throw "Process exited: $Description; $runRoot"}}
            Start-Sleep -Milliseconds 150
        }
        throw "Timed out: $Description; $runRoot"
    }
    $cycles=@()
    function Invoke-Drop([int]$Seat,[int]$Cycle,[string]$Scenario){
        $before=Read-Reconnect $Seat
        if(!$before.ready -or $before.epoch -lt 1){throw 'Cannot interrupt an unenrolled connection.'}
        Set-Content -LiteralPath (Join-Path $runRoot "drop$Seat-cycle$Cycle") -Value $Scenario
        Wait-Reconnect { (Read-Reconnect 0).connected -eq 3 } 'host observes actual UDP departure'
        $departed=Read-Reconnect 0
        Wait-Reconnect { $s=Read-Reconnect $Seat; $s.ready -and $s.epoch -eq ($before.epoch+1) -and $s.connected -eq 4 } 'same process and identity restores active seat'
        $after=Read-Reconnect $Seat
        if($after.seat -ne $Seat -or $after.connection -eq $before.connection -or $after.revision -le $before.revision){throw 'Seat, connection fencing or revision restoration failed.'}
        if($after.match -ne $before.match -or $after.other_private_tiles -ne 0){throw 'Match identity or hand isolation failed.'}
        $interrupted=Get-Content -LiteralPath (Join-Path $runRoot "interrupted-seat$Seat-cycle$Cycle.json") -Raw | ConvertFrom-Json
        if($Scenario -eq 'BeforeFirstMove' -and $interrupted.played -ne 0){throw 'Interruption occurred after opening move.'}
        if($Scenario -eq 'OwnTurn' -and $interrupted.turn -ne $Seat){throw 'Interruption was not on own turn.'}
        if($Scenario -eq 'OtherTurn' -and $interrupted.turn -eq $Seat){throw 'Interruption was not on another turn.'}
        if($Scenario -eq 'HandCompletion' -and $interrupted.phase -ne 5){throw 'Interruption missed hand completion.'}
        if($Scenario -eq 'AfterMatchCompletion' -and (!$after.match_complete -or $after.team_a_wins -ne $interrupted.team_a_wins -or $after.team_b_wins -ne $interrupted.team_b_wins)){throw 'Final result failed to restore.'}
        $record=[ordered]@{scenario=$Scenario;seat=$Seat;cycle=$Cycle;before=$before;interrupted=$interrupted;server_after_departure=$departed;restored=$after}
        $record | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $runRoot "cycle$Cycle-seat$Seat.json") -Encoding utf8
    }
    Wait-Reconnect { $ready=@(0..3|Where-Object { (Read-Reconnect $_).ready });$ready.Count -eq 4 } 'all four ownership snapshots'
    Invoke-Drop 2 1 'BeforeFirstMove'
    Set-Content -LiteralPath (Join-Path $runRoot 'resume-gameplay') -Value 'resume normal controller actions'
    Wait-Reconnect { $s=Read-Reconnect 2;$s.ready -and $s.turn -eq 2 -and $s.played -gt 0 } 'non-host own turn'
    Invoke-Drop 2 2 'OwnTurn'
    Wait-Reconnect { $s=Read-Reconnect 2;$s.ready -and $s.turn -ne 2 -and $s.played -gt 0 } 'another player turn'
    Invoke-Drop 2 3 'OtherTurn'
    Wait-Reconnect { $s=Read-Reconnect 2;$s.ready -and $s.played -gt 0 -and $s.phase -eq 4 } 'tile placement during active play'
    Invoke-Drop 2 4 'AfterTilePlacement'
    Wait-Reconnect { $s=Read-Reconnect 2;$s.ready -and $s.phase -eq 5 } 'hand completion review' $TimeoutSeconds
    Invoke-Drop 2 5 'HandCompletion'
    Wait-Reconnect { @(0..3|Where-Object {Test-Path -LiteralPath (Join-Path $runRoot "completed$_.json")}).Count -eq 4 } 'complete match after three reentries' $TimeoutSeconds
    Invoke-Drop 2 6 'AfterMatchCompletion'
    Set-Content -LiteralPath (Join-Path $runRoot 'allow-return') -Value 'return all four clients'
    $deadline=[DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    while([DateTime]::UtcNow -lt $deadline){
        $returned=@(0..3 | Where-Object {Test-Path -LiteralPath (Join-Path $runRoot "return$_.json")})
        if($returned.Count -eq 4){break}
        foreach($process in $processes){if($process.HasExited){throw "Process exited before completion: $runRoot"}}
        Start-Sleep -Seconds 1
    }
    if($returned.Count -ne 4){throw "Full match timed out: $runRoot"}
    $signatures=@();$initialTiles=@();$maxPass=0;$statesTotal=0;$hands=0;$allStates=@()
    foreach($seat in 0..3){
        $states=@(Get-Content -LiteralPath (Join-Path $runRoot "states$seat.jsonl") | ForEach-Object {$_ | ConvertFrom-Json})
        $allStates+=$states
        $started=Get-Content -LiteralPath (Join-Path $runRoot "started$seat.json") -Raw | ConvertFrom-Json
        $completed=Get-Content -LiteralPath (Join-Path $runRoot "completed$seat.json") -Raw | ConvertFrom-Json
        $menu=Get-Content -LiteralPath (Join-Path $runRoot "return$seat.json") -Raw | ConvertFrom-Json
        if(!$started.main_menu -or !$completed.match_complete -or !$completed.result_visible -or $completed.winner -notin @(0,1) -or $completed.seat -ne $seat -or $completed.team -ne ($seat%2) -or $completed.authority -ne ($seat -eq 0)){throw "Invalid initial menu/final result/authority at seat $seat"}
        if(!$menu.main_menu_ready -or !$menu.room_metadata_cleared -or $menu.transition_active){throw "Menu/input cleanup failed at seat $seat"}
        $initialTiles+=@($states[0].own_hand);$signatures+=$completed.signature
        $maxPass=[Math]::Max($maxPass,($states | Measure-Object -Property pass_serial -Maximum).Maximum)
        $statesTotal+=$states.Count;$hands=[Math]::Max($hands,$completed.hand_serial)
        if(@($states | Where-Object {$_.hand_serial -gt 0 -and $_.played -eq 0 -and $_.own_hand.Count -eq 7}).Count -eq 0){throw "No next-hand deal observed at seat $seat"}
    }
    if(@($signatures | Select-Object -Unique).Count -ne 1 -or $initialTiles.Count -ne 28 -or @($initialTiles | Select-Object -Unique).Count -ne 28 -or $maxPass -lt 1 -or $hands -lt 2){throw 'Replica, ownership, legal-pass or multi-hand evidence failed.'}
    if(@($allStates|Where-Object {$_.other_private_tiles -gt 0}).Count -gt 0){throw 'Another player private hand was replicated.'}
    foreach($hand in 1..$hands){
        $replicas=foreach($seat in 0..3){Get-Content -LiteralPath (Join-Path $runRoot "hand$hand-seat$seat.json") -Raw | ConvertFrom-Json}
        if(@($replicas.signature | Select-Object -Unique).Count -ne 1){throw "Hand result mismatch: $hand"}
    }
    $checkedStates=0
    foreach($group in ($allStates | Where-Object {$_.phase -in @(3,4)} | Group-Object -Property signature)){
        if($group.Count -ne 4 -or @($group.Group.seat | Select-Object -Unique).Count -ne 4){continue}
        $tiles=@($group.Group | ForEach-Object {$_.own_hand})+@($group.Group[0].board_ids)
        if($tiles.Count -ne 28 -or @($tiles | Select-Object -Unique).Count -ne 28){throw 'Actual replicas disagree on tile ownership/conservation.'}
        $checkedStates++
    }
    if($checkedStates -lt 20){throw 'Insufficient four-replica turn ownership evidence.'}
    [ordered]@{status='PASS';seed=$Seed;transport='real encrypted UDP loopback';processes=4;hands=$hands;pass_serial=$maxPass;observed_states=$statesTotal;conserved_four_replica_turn_states=$checkedStates;final_winner=$completed.winner;team_a_wins=$completed.team_a_wins;team_b_wins=$completed.team_b_wins;all_final_results_equal=$true;four_result_widgets=$true;menu_returns=4;directory_auth='local synthetic fixture';reconnection='six actual UDP disconnect/reentries with epoch fencing';reconnect_cycles=6;hidden_hand_isolation=(@($allStates|Where-Object {$_.other_private_tiles -gt 0}).Count -eq 0);reward_persistence='BLOCKED';evidence=$runRoot} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'summary.json') -Encoding utf8
    Get-Content -LiteralPath (Join-Path $runRoot 'summary.json')
}
finally {foreach($process in $processes){if(!$process.HasExited){Stop-Process -InputObject $process -Force -ErrorAction SilentlyContinue};[void]$process.WaitForExit(10000)}}
