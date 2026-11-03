param(
    [string]$Editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe',
    [ValidateRange(180,360)][int]$TimeoutSeconds = 240
)
$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$projectFile = Join-Path $projectRoot 'Dominonline.uproject'
if (!(Test-Path -LiteralPath $Editor)) { throw 'Build/install the Windows Editor target first.' }
if (Get-NetUDPEndpoint -LocalPort 19877 -ErrorAction SilentlyContinue) { throw 'Loopback fixture port 19877 is already occupied.' }
$runRoot = Join-Path $projectRoot ('Saved\Master5\Loopback-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot | Out-Null
$processes = @()
try {
    foreach ($seat in 0..3) {
        # Native Start-Process joins ArgumentList verbatim; quote paths explicitly.
        # -MULTIHOME restricts the actual Unreal UDP listener to loopback.
        # DominoNetworkFixture skips protected-store restoration in Editor QA.
        $arguments = '"{0}" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -port=19877 -MULTIHOME=127.0.0.1 -DominoNetworkFixture -DominoBrandNetworkValidation -DominoBrandReturnValidation -DominoMaster5Network -DominoNetworkRoot="{1}" -ExecCmds="Domino.TestEncryptedRoom {2}" -abslog="{1}\process{2}.log"' -f $projectFile,$runRoot,$seat
        $process = Start-Process -FilePath $Editor -ArgumentList $arguments -WindowStyle Hidden -PassThru -WorkingDirectory $projectRoot
        $processes += $process
    }
    $processes.Id | Set-Content -LiteralPath (Join-Path $runRoot 'process-ids.txt')
    $deadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    while ([DateTime]::UtcNow -lt $deadline) {
        $allReturned = $true
        foreach ($seat in 0..3) { if (!(Test-Path -LiteralPath (Join-Path $runRoot "return$seat.json"))) { $allReturned = $false } }
        if ($allReturned) { break }
        foreach ($process in $processes) { if ($process.HasExited) { throw "A fixture process exited before completion. See $runRoot" } }
        Start-Sleep -Seconds 1
    }
    if (!$allReturned) { throw "Timed out waiting for all four menus. See $runRoot" }
    $boards = @(); $turns = @(); $handTotal = 0
    foreach ($seat in 0..3) {
        $initial = Get-Content -LiteralPath (Join-Path $runRoot "seat$seat.json") -Raw | ConvertFrom-Json
        $played = Get-Content -LiteralPath (Join-Path $runRoot "played$seat.json") -Raw | ConvertFrom-Json
        $returned = Get-Content -LiteralPath (Join-Path $runRoot "return$seat.json") -Raw | ConvertFrom-Json
        if ($initial.seat -ne $seat -or $initial.team -ne ($seat % 2) -or $initial.connected -ne 4 -or $initial.private_hand_count -ne 7 -or !$initial.ready_observed -or !$initial.gameplay_transition_released -or !$initial.lobby_transition_released) { throw "Invalid lobby/deal evidence at seat $seat" }
        if (!$initial.table_props_verified) { throw "Replicated table props did not match at seat $seat" }
        if ($played.played_count -ne 4 -or $played.authority -ne ($seat -eq 0) -or $played.team_a_score -ne 0 -or $played.team_b_score -ne 0) { throw "Invalid replicated turn evidence at seat $seat" }
        if (!$returned.main_menu_ready -or !$returned.room_metadata_cleared -or $returned.transition_active) { throw "Menu cleanup failed at seat $seat" }
        $boards += $played.board; $turns += $played.current_turn; $handTotal += $played.own_hand_count
    }
    if (@($boards | Select-Object -Unique).Count -ne 1 -or @($turns | Select-Object -Unique).Count -ne 1 -or $handTotal -ne 24) { throw 'Clients disagree on board/turn or tile conservation.' }
    $summary = [ordered]@{ status='PASS'; transport='real encrypted UDP on loopback'; processes=4; placements=4; board_and_turn_equal=$true; table_props_verified_by=4; tiles_remaining=24; menu_returns=4; generic_client_return_seat=3; full_network_match='NOT TESTED'; directory_auth='local fixture'; production_requests='none'; evidence=$runRoot }
    $summary | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'summary.json') -Encoding utf8
    $summary | ConvertTo-Json
}
finally {
    # Stop only the processes created by this invocation, preserving all others.
    foreach ($process in $processes) { if (!$process.HasExited) { Stop-Process -InputObject $process -Force -ErrorAction SilentlyContinue } }
}
