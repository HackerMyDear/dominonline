# Fixed schema only. Never persist arbitrary child messages, exceptions or log text.
$script:Master99Checks = @('four_real_staging_logins','four_player_lobby','own_hand_isolation','round_end_http_privacy','round_end_four_ws_privacy','terminal_match_cleanup','websocket_cleanup','temporary_sessions_logout')
$script:Master99Phases = @('input_validation','staging_login','room_create','room_join','lobby_setup','websocket_connect','initial_hands','round_play','round_http_privacy','round_ws_privacy','match_completion','cleanup','complete')
$script:Master99Codes = @($script:Master92FailureCodes) + @('public_projection_leak','round_summary_invalid','private_snapshot_invalid','frame_contract_invalid','frame_queue_limit','action_rejected','action_contract_invalid','round_snapshot_version_mismatch','round_broadcast_mismatch','initial_deal_invalid','run_budget_exhausted','match_not_completed','no_round_observed','prior_room_cleanup_unresolved')
function ConvertTo-Master99SafeFailure {
    param($Value)
    if ($Value.phase -cnotin $script:Master99Phases -or $Value.category -cnotin $script:Master92Categories -or $Value.code -cnotin $script:Master99Codes) { throw 'child_result_invalid' }
    $safe = [ordered]@{phase=[string]$Value.phase;category=[string]$Value.category;code=[string]$Value.code}
    if (($Value.httpStatus -is [int] -or $Value.httpStatus -is [long]) -and $Value.httpStatus -ge 100 -and $Value.httpStatus -le 599) { $safe.httpStatus=[int]$Value.httpStatus }
    if ($Value.networkCode -is [string] -and $Value.networkCode -cin $script:Master92NetworkCodes) { $safe.networkCode=[string]$Value.networkCode }
    if ($Value.responseCode -is [string] -and $Value.responseCode -cin $script:Master92ResponseCodes) { $safe.responseCode=[string]$Value.responseCode }
    return $safe
}
function ConvertTo-Master99SafeResult {
    param([string]$ChildText,[switch]$PrivacyOnly)
    if ($ChildText.Length -gt 65536) { throw 'child_result_invalid' }
    try { $child=$ChildText|ConvertFrom-Json -ErrorAction Stop } catch { throw 'child_result_invalid' }
    $mode=if($PrivacyOnly){'privacy-only'}else{'combined'}
    if ($child.schemaVersion -ne 99 -or $child.endpoint -cne 'https://dominonline-multiplayer-staging.poslandika.workers.dev' -or
        $child.projectRef -cne 'hlqwjmijgnodkrzsabpm' -or $child.mode -cne $mode -or $child.status -cnotin @('PASS','FAIL') -or
        $child.failureCode -cnotin @('','acceptance_failed_privacy_skipped','round_privacy_failed','input_or_coordinator_failure')) { throw 'child_result_invalid' }
    $safe=[ordered]@{schemaVersion=99;utc=[DateTime]::UtcNow.ToString('o');endpoint='https://dominonline-multiplayer-staging.poslandika.workers.dev';projectRef='hlqwjmijgnodkrzsabpm';mode=$mode;status=[string]$child.status;failureCode=[string]$child.failureCode;acceptance=$null;privacy=$null}
    if(-not $PrivacyOnly){
        if($null -eq $child.acceptance){throw 'child_result_invalid'}
        $safe.acceptance=ConvertTo-Master92SafeAcceptanceEvidence -ChildText ($child.acceptance|ConvertTo-Json -Depth 12 -Compress)
    }
    $p=$child.privacy
    if($null -eq $p -or $p.status -cnotin @('PASS','FAIL','NOT TESTED') -or $p.phase -cnotin $script:Master99Phases -or $p.cleanupState -cnotin @('PASS','UNRESOLVED','NOT TESTED') -or $p.cleanupFailures -isnot [array]){throw 'child_result_invalid'}
    $privacy=[ordered]@{status=[string]$p.status;phase=[string]$p.phase;checks=[ordered]@{};cleanupState=[string]$p.cleanupState;cleanupFailures=@()}
    if($null -ne $p.priorRoomCleanup){if($p.priorRoomCleanup -cnotin @('PASS','NOT TESTED')){throw 'child_result_invalid'};$privacy.priorRoomCleanup=[string]$p.priorRoomCleanup}
    if($null -ne $p.matchId){if($p.matchId -isnot [string] -or ($p.matchId -cne '' -and $p.matchId -cnotmatch '^[0-9a-f]{32}$')){throw 'child_result_invalid'};$privacy.matchId=[string]$p.matchId}
    foreach($name in $script:Master99Checks){if($p.checks.$name -cnotin @('PASS','FAIL','NOT TESTED')){throw 'child_result_invalid'};$privacy.checks[$name]=[string]$p.checks.$name}
    foreach($name in @('roundsVerified','httpSnapshotsVerified','websocketBroadcastsVerified','actionsAccepted','loginCount')){
        $n=$p.$name;if(($n -isnot [int] -and $n -isnot [long]) -or $n -lt 0 -or $n -gt 6400){throw 'child_result_invalid'};$privacy[$name]=[int]$n
    }
    if($p.loginCount -gt 4 -or @($p.cleanupFailures).Count -gt 16){throw 'child_result_invalid'}
    if($null -ne $p.failure){$privacy.failure=ConvertTo-Master99SafeFailure $p.failure}
    foreach($failure in $p.cleanupFailures){$privacy.cleanupFailures+=ConvertTo-Master99SafeFailure $failure}
    if($p.status -ceq 'PASS' -and ($p.phase -cne 'complete' -or $p.cleanupState -cne 'PASS' -or $null -ne $p.failure -or
        $p.cleanupFailures.Count -ne 0 -or $p.loginCount -ne 4 -or $p.roundsVerified -lt 1 -or
        $p.httpSnapshotsVerified -ne 4*$p.roundsVerified -or $p.websocketBroadcastsVerified -ne 4*$p.roundsVerified -or
        @($privacy.checks.Values|Where-Object {$_ -cne 'PASS'}).Count -ne 0)){throw 'child_result_invalid'}
    if($p.status -ceq 'FAIL' -and $null -eq $p.failure){throw 'child_result_invalid'}
    if($child.status -ceq 'PASS' -and ($p.status -cne 'PASS' -or (-not $PrivacyOnly -and $safe.acceptance.status -cne 'PASS') -or $child.failureCode -cne '')){throw 'child_result_invalid'}
    $safe.privacy=$privacy;return $safe
}
function Write-Master99Report {
    param($Result,[string]$Path)
    $lines=New-Object 'System.Collections.Generic.List[string]'
    $lines.Add('# MASTER 9.9 - Live Staging Verification')
    $lines.Add('')
    $lines.Add('UTC: '+$Result.utc)
    $lines.Add('Endpoint: https://dominonline-multiplayer-staging.poslandika.workers.dev')
    $lines.Add('Supabase project: hlqwjmijgnodkrzsabpm')
    $lines.Add('Mode: '+$Result.mode)
    $lines.Add('Overall: '+$Result.status)
    if($Result.failureCode){$lines.Add('Safe failure code: '+$Result.failureCode)}
    $lines.Add('')
    $lines.Add('## Original 13-check remote acceptance')
    if($null -ne $Result.acceptance){
        foreach($name in $script:Master92CheckNames){$lines.Add('- '+$name+': '+$Result.acceptance.checks[$name])}
        if($Result.acceptance.failure){$f=$Result.acceptance.failure;$lines.Add('Safe failure: '+$f.phase+' / '+$f.category+' / '+$f.code)}
        $lines.Add('Cleanup: '+$Result.acceptance.cleanupState)
    }else{$lines.Add('NOT TESTED')}
    $lines.Add('');$lines.Add('## Live round-end privacy')
    if($null -ne $Result.privacy){
        foreach($name in $script:Master99Checks){$lines.Add('- '+$name+': '+$Result.privacy.checks[$name])}
        foreach($name in @('roundsVerified','httpSnapshotsVerified','websocketBroadcastsVerified','actionsAccepted','loginCount')){$lines.Add('- '+$name+': '+$Result.privacy[$name])}
        $lines.Add('Cleanup: '+$Result.privacy.cleanupState)
        if($Result.privacy.priorRoomCleanup){$lines.Add('Historical MASTER 9.9 room cleanup: '+$Result.privacy.priorRoomCleanup)}
        if($Result.privacy.matchId){$lines.Add('Staging test room (for cleanup review): '+$Result.privacy.matchId)}
        if($Result.privacy.failure){$f=$Result.privacy.failure;$lines.Add('Safe failure: '+$f.phase+' / '+$f.category+' / '+$f.code)}
        if($Result.privacy.cleanupFailures.Count){$lines.Add('Cleanup failure count: '+$Result.privacy.cleanupFailures.Count)}
    }else{$lines.Add('NOT TESTED')}
    $lines.Add('')
    $lines.Add('Public round summaries are checked for exact {seat,points,pips} player entries. Every public event/snapshot is screened for private hands, identities and credentials. Private hands are used only in memory.')
    $lines.Add('A minimum-target match is played to completion to release its active staging reservation; there is no in-game leave endpoint for a started match. UNRESOLVED cleanup means the operator must inspect staging before another run. No automatic room purge, deployment or admission-secret change occurs.')
    $lines.Add('This is an automated four-account protocol test from one network. Independent-network Unreal gameplay: NOT TESTED. Android hardware gameplay: NOT TESTED. Current Cloudflare dashboard usage: NOT TESTED.')
    $lines.Add('The operator must review Free usage before/after the run (70% warning, 85% stop). No automatic alert is claimed.')
    [IO.File]::WriteAllLines($Path,$lines.ToArray(),(New-Object Text.UTF8Encoding($false)))
}
