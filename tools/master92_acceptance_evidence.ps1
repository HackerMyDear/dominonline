# Fixed output schema: arbitrary child text is never printed or persisted.
$script:Master92CheckNames = @('https_tls_health','missing_bearer_rejected','invalid_jwt_rejected','four_live_staging_logins','authorized_jwt_room_creation','four_account_room_and_private_snapshots','ticket_single_use','authorized_wss_tickets_four_users','websocket_ping_pong','ticket_reconnect_supersedes_old_socket','websocket_close_cleanup','room_leave_cleanup','temporary_auth_sessions_logged_out')
$script:Master92Phases = @('input_read','input_validation','https_health','missing_bearer','invalid_jwt','staging_login','room_create','room_join','room_snapshot','ticket_issue','websocket_connect','ticket_replay','websocket_ping','reconnect_ticket','websocket_reconnect','websocket_cleanup','room_cleanup','session_logout','complete','launcher_configuration','credential_input','process_start','process_wait','child_output')
$script:Master92Categories = @('input_validation','authentication','network_tls','worker_response','script_runtime','test_assertion')
$script:Master92FailureCodes = @('private_stdin_required','input_too_large','invalid_utf8','invalid_json','input_pins_mismatch','invalid_credentials_input','stdin_read_failed','network_timeout','network_tls_validation_failed','network_dns_failed','network_connection_failed','network_request_failed','http_response_rejected','response_not_json','response_too_large','health_contract_mismatch','missing_bearer_contract_mismatch','invalid_jwt_contract_mismatch','signin_rejected','signin_rate_limited','signin_provider_unavailable','signin_response_invalid','signin_identity_mismatch','create_contract_mismatch','join_contract_mismatch','snapshot_contract_mismatch','ticket_contract_mismatch','websocket_upgrade_rejected','websocket_connect_timeout','websocket_closed','websocket_frame_timeout','websocket_error','ticket_replay_accepted','ticket_replay_not_rejected','reconnect_not_superseded','cleanup_close_failed','cleanup_leave_failed','cleanup_logout_failed','unexpected_runtime_failure','launcher_configuration_invalid','credential_input_failed','process_launch_failed','process_transport_failed','process_timeout','child_result_invalid','child_exit_mismatch')
$script:Master92NetworkCodes = @('ENOTFOUND','EAI_AGAIN','ECONNREFUSED','ECONNRESET','ETIMEDOUT','EPIPE','UND_ERR_CONNECT_TIMEOUT','UND_ERR_SOCKET','CERT_HAS_EXPIRED','DEPTH_ZERO_SELF_SIGNED_CERT','SELF_SIGNED_CERT_IN_CHAIN','ERR_TLS_CERT_ALTNAME_INVALID','UNABLE_TO_VERIFY_LEAF_SIGNATURE','UNABLE_TO_GET_ISSUER_CERT_LOCALLY')
$script:Master92ResponseCodes = @('unauthenticated','invalid_token','invalid_ticket','pilot_disabled','pilot_config_invalid','invalid_auth_config','auth_unavailable','pilot_forbidden','rate_limited','active_match_limit','connection_limit','not_found','not_member','stale_version','resource_limit','pilot_unavailable','ingress_identity_required','invalid_phase')

function New-Master92AcceptanceEvidence {
    $checks = [ordered]@{}
    foreach ($name in $script:Master92CheckNames) { $checks[$name] = 'NOT TESTED' }
    [ordered]@{
        schemaVersion = 2
        utc = [DateTime]::UtcNow.ToString('o')
        scope = 'Private four-account staging Worker acceptance; credentials and tokens are never recorded'
        endpoint = 'https://dominonline-multiplayer-staging.poslandika.workers.dev'
        projectRef = 'hlqwjmijgnodkrzsabpm'
        status = 'FAIL'
        phase = 'launcher_configuration'
        checks = $checks
        loginProgress = [ordered]@{ attempted = 0; succeeded = 0 }
        cleanupFailures = @()
        cleanupState = 'NOT TESTED'
    }
}

function ConvertTo-Master92SafeFailure {
    param($Failure)
    if ($Failure -isnot [pscustomobject] -or $Failure.phase -isnot [string] -or $Failure.phase -cnotin $script:Master92Phases -or
        $Failure.category -isnot [string] -or $Failure.category -cnotin $script:Master92Categories -or
        $Failure.code -isnot [string] -or $Failure.code -cnotin $script:Master92FailureCodes) {
        throw 'child_result_invalid'
    }
    $safe = [ordered]@{ phase = [string]$Failure.phase; category = [string]$Failure.category; code = [string]$Failure.code }
    if (($Failure.httpStatus -is [int] -or $Failure.httpStatus -is [long]) -and $Failure.httpStatus -ge 100 -and $Failure.httpStatus -le 599) { $safe.httpStatus = [int]$Failure.httpStatus }
    if (($Failure.playerIndex -is [int] -or $Failure.playerIndex -is [long]) -and $Failure.playerIndex -ge 1 -and $Failure.playerIndex -le 4) { $safe.playerIndex = [int]$Failure.playerIndex }
    if ($Failure.networkCode -is [string] -and $Failure.networkCode -cin $script:Master92NetworkCodes) { $safe.networkCode = [string]$Failure.networkCode }
    if ($Failure.responseCode -is [string] -and $Failure.responseCode -cin $script:Master92ResponseCodes) { $safe.responseCode = [string]$Failure.responseCode }
    $safe
}

function ConvertTo-Master92SafeAcceptanceEvidence {
    param([Parameter(Mandatory = $true)][AllowEmptyString()][string]$ChildText)
    if ($ChildText.Length -gt 65536 -or $ChildText -notmatch '^\s*\{') { throw 'child_result_invalid' }
    try { $child = $ChildText | ConvertFrom-Json -ErrorAction Stop } catch { throw 'child_result_invalid' }
    if ($child -isnot [pscustomobject] -or
        ($child.schemaVersion -isnot [int] -and $child.schemaVersion -isnot [long]) -or $child.schemaVersion -ne 2 -or
        $child.endpoint -isnot [string] -or $child.endpoint -cne 'https://dominonline-multiplayer-staging.poslandika.workers.dev' -or
        $child.projectRef -isnot [string] -or $child.projectRef -cne 'hlqwjmijgnodkrzsabpm' -or
        $child.status -isnot [string] -or $child.status -cnotin @('PASS','FAIL') -or
        $child.phase -isnot [string] -or $child.phase -cnotin $script:Master92Phases -or
        $child.checks -isnot [pscustomobject] -or $child.loginProgress -isnot [pscustomobject] -or
        $child.cleanupFailures -isnot [array]) { throw 'child_result_invalid' }
    $safe = New-Master92AcceptanceEvidence
    $safe.status = [string]$child.status
    $safe.phase = [string]$child.phase
    foreach ($name in $script:Master92CheckNames) {
        if ($child.checks.$name -isnot [string] -or $child.checks.$name -cnotin @('PASS','FAIL','NOT TESTED')) { throw 'child_result_invalid' }
        $safe.checks[$name] = [string]$child.checks.$name
    }
    foreach ($name in @('attempted','succeeded')) {
        $value = $child.loginProgress.$name
        if (($value -isnot [int] -and $value -isnot [long]) -or $value -lt 0 -or $value -gt 4) { throw 'child_result_invalid' }
        $safe.loginProgress[$name] = [int]$value
    }
    if ($safe.loginProgress.succeeded -gt $safe.loginProgress.attempted) { throw 'child_result_invalid' }
    if ($null -ne $child.failure) {
        $safe.failure = ConvertTo-Master92SafeFailure -Failure $child.failure
        $safe.reason = $safe.failure.code
    }
    if (@($child.cleanupFailures).Count -gt 16) { throw 'child_result_invalid' }
    foreach ($failure in @($child.cleanupFailures)) {
        if ($null -ne $failure) { $safe.cleanupFailures += (ConvertTo-Master92SafeFailure -Failure $failure) }
    }
    $cleanupChecks = @($safe.checks.websocket_close_cleanup,$safe.checks.room_leave_cleanup,$safe.checks.temporary_auth_sessions_logged_out)
    if ('FAIL' -cin $cleanupChecks) { $safe.cleanupState = 'UNRESOLVED' }
    elseif ('PASS' -cin $cleanupChecks) { $safe.cleanupState = 'PASS' }
    # The child may know that a malformed/lost response left an unknown resource.
    # It may increase uncertainty, but cannot assert cleanup PASS on its own.
    if ($child.cleanupState -ceq 'UNRESOLVED') { $safe.cleanupState = 'UNRESOLVED' }
    if ($safe.status -eq 'PASS' -and ($null -ne $safe.failure -or $safe.cleanupFailures.Count -ne 0 -or
        $safe.cleanupState -cne 'PASS' -or
        @($safe.checks.Values | Where-Object { $_ -cne 'PASS' }).Count -ne 0 -or
        $safe.loginProgress.succeeded -ne 4 -or $safe.loginProgress.attempted -ne 4 -or $safe.phase -cne 'complete')) { throw 'child_result_invalid' }
    if ($safe.status -eq 'FAIL' -and $null -eq $safe.failure) { throw 'child_result_invalid' }
    $safe
}
