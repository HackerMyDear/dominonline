param([string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe',[int]$Seed=600001,[ValidateRange(180,1200)][int]$TimeoutSeconds=960)
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run the four-process fixture separately from other Unreal instances; this host exhausted its commit budget with a fifth instance.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if(Get-NetUDPEndpoint -LocalPort 19877 -ErrorAction SilentlyContinue){throw 'Fixture port 19877 is occupied.'}
$runRoot=Join-Path $projectRoot ('Saved\Master6\FullMatch-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot | Out-Null
$processes=@()
try {
    foreach($seat in 0..3){
        $arguments='"{0}\Dominonline.uproject" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -port=19877 -MULTIHOME=127.0.0.1 -DominoNetworkFixture -DominoBrandNetworkValidation -DominoBrandReturnValidation -DominoMaster6Network -DominoFixtureSeed={3} -DominoNetworkRoot="{1}" -ExecCmds="Domino.TestEncryptedRoom {2}" -abslog="{1}\process{2}.log"' -f $projectRoot,$runRoot,$seat,$Seed
        $processes+=Start-Process -FilePath $Editor -ArgumentList $arguments -WindowStyle Hidden -PassThru -WorkingDirectory $projectRoot
    }
    $processes.Id | Set-Content -LiteralPath (Join-Path $runRoot 'process-ids.txt')
    Write-Output "Full-match evidence: $runRoot"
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
    [ordered]@{status='PASS';seed=$Seed;transport='real encrypted UDP loopback';processes=4;hands=$hands;pass_serial=$maxPass;observed_states=$statesTotal;conserved_four_replica_turn_states=$checkedStates;final_winner=$completed.winner;team_a_wins=$completed.team_a_wins;team_b_wins=$completed.team_b_wins;all_final_results_equal=$true;four_result_widgets=$true;menu_returns=4;directory_auth='local synthetic fixture';reward_persistence='NOT IMPLEMENTED';evidence=$runRoot} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'summary.json') -Encoding utf8
    Get-Content -LiteralPath (Join-Path $runRoot 'summary.json')
}
finally {foreach($process in $processes){if(!$process.HasExited){Stop-Process -InputObject $process -Force -ErrorAction SilentlyContinue};[void]$process.WaitForExit(10000)}}
