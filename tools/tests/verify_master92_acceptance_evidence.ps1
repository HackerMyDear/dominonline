$ErrorActionPreference = 'Stop'
$helper = Join-Path (Split-Path -Parent $PSScriptRoot) 'master92_acceptance_evidence.ps1'
$parseTokens = $null
$parseErrors = $null
foreach ($path in @($helper, $PSCommandPath)) {
    [System.Management.Automation.Language.Parser]::ParseFile($path, [ref]$parseTokens, [ref]$parseErrors) | Out-Null
    if ($parseErrors.Count -gt 0) { throw 'Acceptance evidence helper/test syntax check failed.' }
}
. $helper
$script:fixtureFailures = @()
$script:fixtureChecks = 0
$script:fixtureMarker = 'NON_SECRET_FIXTURE_DO_NOT_PRINT_OR_PERSIST'
$script:fixtureCheckNames = @('https_tls_health','missing_bearer_rejected','invalid_jwt_rejected','four_live_staging_logins','authorized_jwt_room_creation','four_account_room_and_private_snapshots','ticket_single_use','authorized_wss_tickets_four_users','websocket_ping_pong','ticket_reconnect_supersedes_old_socket','websocket_close_cleanup','room_leave_cleanup','temporary_auth_sessions_logged_out')

function Test-Master92Fixture {
    param([bool]$Condition, [string]$Label)
    $script:fixtureChecks++
    if (-not $Condition) { $script:fixtureFailures += $Label }
}

function New-Master92EvidenceFixture {
    param([switch]$Passing)
    $checks = [ordered]@{}
    foreach ($name in $script:fixtureCheckNames) { $checks[$name] = 'PASS' }
    $fixture = [ordered]@{
        schemaVersion = 2
        utc = '2026-10-19T12:00:00.000Z'
        scope = 'non-secret fixture'
        endpoint = 'https://dominonline-multiplayer-staging.poslandika.workers.dev'
        projectRef = 'hlqwjmijgnodkrzsabpm'
        status = 'PASS'
        phase = 'complete'
        checks = $checks
        loginProgress = [ordered]@{ attempted = 4; succeeded = 4 }
        cleanupFailures = @()
    }
    if (-not $Passing) {
        $fixture.status = 'FAIL'
        $fixture.phase = 'staging_login'
        $fixture.loginProgress.attempted = 2
        $fixture.loginProgress.succeeded = 1
        $fixture.failure = [ordered]@{ phase = 'staging_login'; category = 'authentication'; code = 'signin_rejected'; httpStatus = 400; playerIndex = 2 }
        $index = 0
        foreach ($name in $script:fixtureCheckNames) {
            $fixture.checks[$name] = @('PASS','FAIL','NOT TESTED')[$index % 3]
            $index++
        }
    }
    $fixture
}

function Test-Master92RejectedText {
    param([string]$Text, [string]$Label)
    $captured = @(& {
        try {
            $null = ConvertTo-Master92SafeAcceptanceEvidence -ChildText $Text
            [pscustomobject]@{ outcome = 'accepted'; message = '' }
        }
        catch {
            [pscustomobject]@{ outcome = 'rejected'; message = $_.Exception.Message }
        }
    } 2>&1)
    $isSafe = $captured.Count -eq 1 -and $captured[0].outcome -eq 'rejected' -and $captured[0].message -eq 'child_result_invalid'
    $capturedText = $captured | ConvertTo-Json -Depth 15 -Compress
    Test-Master92Fixture -Condition ($isSafe -and -not $capturedText.Contains($script:fixtureMarker)) -Label $Label
}

function Test-Master92RejectedFixture {
    param($Fixture, [string]$Label)
    Test-Master92RejectedText -Text ($Fixture | ConvertTo-Json -Depth 15 -Compress) -Label $Label
}

$passing = New-Master92EvidenceFixture -Passing
$safePass = ConvertTo-Master92SafeAcceptanceEvidence -ChildText ($passing | ConvertTo-Json -Depth 15 -Compress)
Test-Master92Fixture -Condition ($safePass.status -ceq 'PASS' -and $safePass.phase -ceq 'complete' -and $safePass.cleanupState -ceq 'PASS') -Label 'valid_PASS'
Test-Master92Fixture -Condition ($safePass.checks.Count -eq 13 -and @($safePass.checks.Values | Where-Object { $_ -cne 'PASS' }).Count -eq 0) -Label 'PASS_preserves_all_checks'

$failing = New-Master92EvidenceFixture
$safeFail = ConvertTo-Master92SafeAcceptanceEvidence -ChildText ($failing | ConvertTo-Json -Depth 15 -Compress)
Test-Master92Fixture -Condition ($safeFail.status -ceq 'FAIL' -and $safeFail.failure.code -ceq 'signin_rejected' -and $safeFail.reason -ceq 'signin_rejected') -Label 'valid_FAIL'
$preserved = $safeFail.checks.Count -eq 13
foreach ($name in $script:fixtureCheckNames) { if ($safeFail.checks[$name] -cne $failing.checks[$name]) { $preserved = $false } }
Test-Master92Fixture -Condition $preserved -Label 'FAIL_preserves_all_check_statuses'
Test-Master92Fixture -Condition ($safeFail.loginProgress.attempted -eq 2 -and $safeFail.loginProgress.succeeded -eq 1) -Label 'preserves_login_counters'

$tainted = New-Master92EvidenceFixture
$tainted.password = $script:fixtureMarker
$tainted.jwt = $script:fixtureMarker
$tainted.refresh_token = $script:fixtureMarker
$tainted.privateKey = $script:fixtureMarker
$tainted.reason = $script:fixtureMarker
$tainted.utc = $script:fixtureMarker
$tainted.scope = $script:fixtureMarker
$tainted.message = $script:fixtureMarker
$tainted.stack = $script:fixtureMarker
$tainted.checks.arbitrary = $script:fixtureMarker
$tainted.loginProgress.email = $script:fixtureMarker
$tainted.failure.message = $script:fixtureMarker
$tainted.failure.stack = $script:fixtureMarker
$tainted.failure.networkCode = $script:fixtureMarker
$tainted.failure.responseCode = $script:fixtureMarker
$tainted.cleanupFailures = @([ordered]@{ phase = 'session_logout'; category = 'network_tls'; code = 'cleanup_logout_failed'; message = $script:fixtureMarker; networkCode = 'ECONNRESET'; responseCode = 'pilot_disabled'; httpStatus = 503; playerIndex = 4 })
$safeTainted = ConvertTo-Master92SafeAcceptanceEvidence -ChildText ($tainted | ConvertTo-Json -Depth 15 -Compress)
$safeTaintedText = $safeTainted | ConvertTo-Json -Depth 15 -Compress
Test-Master92Fixture -Condition (-not $safeTaintedText.Contains($script:fixtureMarker) -and $safeTainted.checks.Count -eq 13 -and $safeTainted.loginProgress.Count -eq 2) -Label 'drops_arbitrary_text_and_secret_markers'
Test-Master92Fixture -Condition ($safeTainted.cleanupFailures.Count -eq 1 -and $safeTainted.cleanupFailures[0].networkCode -ceq 'ECONNRESET' -and $safeTainted.cleanupFailures[0].responseCode -ceq 'pilot_disabled' -and $safeTainted.cleanupFailures[0].httpStatus -eq 503 -and $safeTainted.cleanupFailures[0].playerIndex -eq 4) -Label 'preserves_allowlisted_failure_metadata'
Test-Master92Fixture -Condition ($safeTainted.cleanupState -ceq 'UNRESOLVED') -Label 'failed_cleanup_is_unresolved'

foreach ($invalidOptional in @($true, '400', 1.5, -1, 600, $null)) {
    $fixture = New-Master92EvidenceFixture
    $fixture.failure.httpStatus = $invalidOptional
    $fixture.failure.playerIndex = $invalidOptional
    try {
        $safe = ConvertTo-Master92SafeAcceptanceEvidence -ChildText ($fixture | ConvertTo-Json -Depth 15 -Compress)
        $hasStatus = $safe.failure.Contains('httpStatus')
        $hasPlayer = $safe.failure.Contains('playerIndex')
        Test-Master92Fixture -Condition (-not $hasStatus -and -not $hasPlayer) -Label 'drops_invalid_optional_numeric_metadata'
    }
    catch { Test-Master92Fixture -Condition $false -Label 'drops_invalid_optional_numeric_metadata' }
}

Test-Master92RejectedText -Text ('{' + $script:fixtureMarker) -Label 'rejects_malformed_JSON_without_raw_output'
Test-Master92RejectedText -Text 'null' -Label 'rejects_null_schema'
Test-Master92RejectedText -Text '{}' -Label 'rejects_missing_schema'
Test-Master92RejectedText -Text ('[' + ($failing | ConvertTo-Json -Depth 15 -Compress) + ']') -Label 'rejects_top_level_array_schema'
Test-Master92RejectedText -Text ($script:fixtureMarker * 1700) -Label 'rejects_oversized_child_output'
foreach ($field in @('checks','loginProgress','failure')) {
    $fixture = New-Master92EvidenceFixture
    $fixture[$field] = @($fixture[$field])
    Test-Master92RejectedFixture -Fixture $fixture -Label ('rejects_array_in_object_' + $field)
}
$fixture = New-Master92EvidenceFixture
$fixture.cleanupFailures = [ordered]@{ phase = 'session_logout'; category = 'network_tls'; code = 'cleanup_logout_failed' }
Test-Master92RejectedFixture -Fixture $fixture -Label 'rejects_object_in_cleanup_array'
foreach ($value in @(1, 3, '2', $true, $null)) {
    $fixture = New-Master92EvidenceFixture
    $fixture.schemaVersion = $value
    Test-Master92RejectedFixture -Fixture $fixture -Label 'rejects_invalid_schemaVersion_type_or_value'
}
foreach ($field in @('endpoint','projectRef','status','phase')) {
    $fixture = New-Master92EvidenceFixture
    $fixture[$field] = $script:fixtureMarker
    Test-Master92RejectedFixture -Fixture $fixture -Label ('rejects_invalid_' + $field)
}
foreach ($value in @('pass','BLOCKED','NOT TESTED',1,$true,$null)) {
    $fixture = New-Master92EvidenceFixture
    $fixture.status = $value
    Test-Master92RejectedFixture -Fixture $fixture -Label 'rejects_invalid_status_enum'
}
foreach ($field in @('phase','category','code')) {
    $fixture = New-Master92EvidenceFixture
    $fixture.failure[$field] = $script:fixtureMarker
    Test-Master92RejectedFixture -Fixture $fixture -Label ('rejects_invalid_failure_' + $field)
}
foreach ($value in @('pass','SKIP',1,$true,$null)) {
    $fixture = New-Master92EvidenceFixture
    $fixture.checks.https_tls_health = $value
    Test-Master92RejectedFixture -Fixture $fixture -Label 'rejects_invalid_check_enum'
}
$fixture = New-Master92EvidenceFixture
$fixture.checks.Remove('https_tls_health')
Test-Master92RejectedFixture -Fixture $fixture -Label 'rejects_missing_check'
foreach ($field in @('attempted','succeeded')) {
    foreach ($value in @(-1,5,1.5,'1',$true,$false,$null)) {
        $fixture = New-Master92EvidenceFixture
        $fixture.loginProgress[$field] = $value
        Test-Master92RejectedFixture -Fixture $fixture -Label ('rejects_invalid_counter_' + $field)
    }
}
$fixture = New-Master92EvidenceFixture
$fixture.loginProgress.attempted = 1
$fixture.loginProgress.succeeded = 2
Test-Master92RejectedFixture -Fixture $fixture -Label 'rejects_succeeded_above_attempted'
$fixture = New-Master92EvidenceFixture
$fixture.Remove('failure')
Test-Master92RejectedFixture -Fixture $fixture -Label 'rejects_FAIL_without_failure'
foreach ($mutation in @('failed_check','incomplete_login','wrong_phase','failure_present','cleanup_failure')) {
    $fixture = New-Master92EvidenceFixture -Passing
    if ($mutation -eq 'failed_check') { $fixture.checks.https_tls_health = 'FAIL' }
    if ($mutation -eq 'incomplete_login') { $fixture.loginProgress.succeeded = 3 }
    if ($mutation -eq 'wrong_phase') { $fixture.phase = 'staging_login' }
    if ($mutation -eq 'failure_present') { $fixture.failure = [ordered]@{ phase = 'input_read'; category = 'input_validation'; code = 'invalid_json' } }
    if ($mutation -eq 'cleanup_failure') { $fixture.cleanupFailures = @([ordered]@{ phase = 'session_logout'; category = 'network_tls'; code = 'cleanup_logout_failed' }) }
    Test-Master92RejectedFixture -Fixture $fixture -Label ('rejects_inconsistent_PASS_' + $mutation)
}
$fixture = New-Master92EvidenceFixture
$fixture.cleanupFailures = @(1..17 | ForEach-Object { [ordered]@{ phase = 'session_logout'; category = 'network_tls'; code = 'cleanup_logout_failed' } })
Test-Master92RejectedFixture -Fixture $fixture -Label 'rejects_excess_cleanup_failures'

if ($script:fixtureFailures.Count -gt 0) {
    throw ('Acceptance evidence fixtures failed: ' + ($script:fixtureFailures -join ', '))
}
Write-Output "PASS: PowerShell $($PSVersionTable.PSVersion), $script:fixtureChecks offline evidence checks: valid PASS/FAIL, all checks preserved, fixed schema and enums, numeric counters, arbitrary child text withheld; no network."
