$ErrorActionPreference = 'Stop'
$toolsRoot = Split-Path -Parent $PSScriptRoot
$projectRoot = Split-Path -Parent $toolsRoot
$actualLauncher = Join-Path $toolsRoot 'run_master92_remote_acceptance.ps1'
$actualSanitizer = Join-Path $toolsRoot 'master92_acceptance_evidence.ps1'
$actualEvidence = Join-Path $projectRoot 'Saved\Master9_2\staging-remote-acceptance.json'
$originalEvidenceHash = $null
if (Test-Path -LiteralPath $actualEvidence) { $originalEvidenceHash = (Get-FileHash -LiteralPath $actualEvidence -Algorithm SHA256).Hash }
$parseTokens = $null
$parseErrors = $null
foreach ($path in @($actualLauncher, $PSCommandPath)) {
    [System.Management.Automation.Language.Parser]::ParseFile($path, [ref]$parseTokens, [ref]$parseErrors) | Out-Null
    if ($parseErrors.Count -gt 0) { throw 'Acceptance launcher/test syntax check failed.' }
}
$ownershipId = [Guid]::NewGuid().ToString('N')
$tempParent = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$fixtureRoot = Join-Path $tempParent ('dominonline-master92-launcher-fixture-' + $ownershipId)
$ownerMarker = Join-Path $fixtureRoot '.fixture-owned'
$engine = [Diagnostics.Process]::GetCurrentProcess().MainModule.FileName
$casesPassed = 0

# This helper is a complete offline stub: it only checks in-memory fake input,
# constructs non-secret evidence and never launches Node or invokes HTTP/WSS.
$stubHelper = @'
function Invoke-Master92PrivateProcess {
    param([string]$NodePath, [string]$Arguments, [string]$WorkingDirectory, [byte[]]$InputBytes, [int]$TimeoutMilliseconds = 300000)
    $inputText = $null
    $inputObject = $null
    try {
        $inputText = [Text.Encoding]::UTF8.GetString($InputBytes)
        $inputObject = $inputText | ConvertFrom-Json
        $validInput = $Arguments -ceq '--import tsx scripts/master92-staging-remote-acceptance.ts' -and
            $inputObject.projectRef -ceq 'hlqwjmijgnodkrzsabpm' -and
            $inputObject.supabaseUrl -ceq 'https://hlqwjmijgnodkrzsabpm.supabase.co' -and
            $inputObject.workerUrl -ceq 'https://dominonline-multiplayer-staging.poslandika.workers.dev' -and
            $inputObject.publishableKey -ceq 'sb_publishable_xciZZNlip84FKQ4kqjUmyQ_kqRfEdII' -and
            @($inputObject.credentials).Count -eq 4 -and $global:Master92FixturePromptCount -eq 8 -and $global:Master92FixtureHiddenOnly
        $expected = @('be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3','2308e948-989f-4ff3-b23e-ddec67334fdb','1c640cfc-da3e-40dc-825b-196dddb51056','338026bb-c9a2-499b-bc06-31bf3a6adf5d')
        for ($i = 0; $i -lt 4; $i++) {
            if ($inputObject.credentials[$i].expectedUserId -cne $expected[$i] -or
                $inputObject.credentials[$i].email -cne ('FAKE_PRIVATE_EMAIL_' + ($i + 1) + '@example.invalid') -or
                $inputObject.credentials[$i].password -cne ('FAKE_PRIVATE_PASSWORD_' + ($i + 1))) { $validInput = $false }
        }
        [ordered]@{ prompts = $global:Master92FixturePromptCount; hiddenOnly = $global:Master92FixtureHiddenOnly; payloadAndArgumentsValid = $validInput; helperCalls = 1 } |
            ConvertTo-Json | Set-Content -LiteralPath (Join-Path $PSScriptRoot '..\boundary.json') -Encoding utf8
        if (-not $validInput) { throw 'offline_fixture_boundary_invalid' }
        $scenario = $env:MASTER92_LAUNCHER_FIXTURE_SCENARIO
        if ($scenario -ceq 'start') { throw 'Private verification process could not start.' }
        if ($scenario -ceq 'transport') { throw 'Private verification process transport failed; child diagnostics were withheld.' }
        if ($scenario -ceq 'timeout') { return [pscustomobject]@{ ExitCode = 1; StdOut = 'FAKE_PRIVATE_CHILD_OUTPUT'; TimedOut = $true } }
        if ($scenario -ceq 'nonjson') { return [pscustomobject]@{ ExitCode = 1; StdOut = 'FAKE_PRIVATE_CHILD_OUTPUT'; TimedOut = $false } }
        $checks = [ordered]@{}
        foreach ($name in @('https_tls_health','missing_bearer_rejected','invalid_jwt_rejected','four_live_staging_logins','authorized_jwt_room_creation','four_account_room_and_private_snapshots','ticket_single_use','authorized_wss_tickets_four_users','websocket_ping_pong','ticket_reconnect_supersedes_old_socket','websocket_close_cleanup','room_leave_cleanup','temporary_auth_sessions_logged_out')) { $checks[$name] = 'PASS' }
        $value = [ordered]@{
            schemaVersion = 2; status = 'PASS'; phase = 'complete'
            endpoint = 'https://dominonline-multiplayer-staging.poslandika.workers.dev'
            projectRef = 'hlqwjmijgnodkrzsabpm'; checks = $checks
            loginProgress = [ordered]@{ attempted = 4; succeeded = 4 }; cleanupFailures = @()
            password = 'FAKE_PRIVATE_CHILD_OUTPUT'; jwt = 'FAKE_PRIVATE_CHILD_OUTPUT'; message = 'FAKE_PRIVATE_CHILD_OUTPUT'
        }
        $exitCode = 0
        if ($scenario -ceq 'classified' -or $scenario -ceq 'tainted') {
            $value.status = 'FAIL'; $value.phase = 'staging_login'; $exitCode = 1
            $value.loginProgress = [ordered]@{ attempted = 2; succeeded = 1 }
            foreach ($name in @($checks.Keys)) { $checks[$name] = 'NOT TESTED' }
            $checks.https_tls_health = 'PASS'
            $value.failure = [ordered]@{ phase = 'staging_login'; category = 'authentication'; code = 'signin_rejected'; playerIndex = 2; httpStatus = 400; message = 'FAKE_PRIVATE_CHILD_OUTPUT'; networkCode = 'FAKE_PRIVATE_CHILD_OUTPUT' }
        }
        if ($scenario -ceq 'schema') { $value.status = 'FAKE_PRIVATE_CHILD_OUTPUT'; $exitCode = 1 }
        if ($scenario -ceq 'exit') { $exitCode = 9 }
        [pscustomobject]@{ ExitCode = $exitCode; StdOut = ($value | ConvertTo-Json -Depth 12 -Compress); TimedOut = $false }
    }
    finally {
        [Array]::Clear($InputBytes, 0, $InputBytes.Length)
        if ($null -ne $inputObject) { foreach ($credential in $inputObject.credentials) { $credential.email = ''; $credential.password = '' } }
        $inputText = $null; $inputObject = $null
    }
}
'@
$wrapper = @'
$ErrorActionPreference = 'Stop'
$global:Master92FixturePromptCount = 0
$global:Master92FixtureHiddenOnly = $true
function Read-Host {
    param([string]$Prompt, [switch]$AsSecureString)
    $global:Master92FixturePromptCount++
    if (-not $AsSecureString) { $global:Master92FixtureHiddenOnly = $false; throw 'offline_fixture_requires_hidden_input' }
    $account = [int][math]::Ceiling($global:Master92FixturePromptCount / 2.0)
    $fake = 'FAKE_PRIVATE_PASSWORD_' + $account
    if (($global:Master92FixturePromptCount % 2) -eq 1) { $fake = 'FAKE_PRIVATE_EMAIL_' + $account + '@example.invalid' }
    ConvertTo-SecureString -String $fake -AsPlainText -Force
    $fake = $null
}
$global:LASTEXITCODE = 0
& (Join-Path $PSScriptRoot 'run_master92_remote_acceptance.ps1')
exit $LASTEXITCODE
'@
$publicTargets = [ordered]@{
    projectRef = 'hlqwjmijgnodkrzsabpm'; workerName = 'dominonline-multiplayer-staging'; cloudflareAccountId = '2626ba6ac36db4e82f6338fb8b4b56d3'
    intendedUsers = @('be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3','2308e948-989f-4ff3-b23e-ddec67334fdb','1c640cfc-da3e-40dc-825b-196dddb51056','338026bb-c9a2-499b-bc06-31bf3a6adf5d')
}
$publicConfig = [ordered]@{ vars = [ordered]@{ SUPABASE_URL = 'https://hlqwjmijgnodkrzsabpm.supabase.co'; SUPABASE_PUBLISHABLE_KEY = 'sb_publishable_xciZZNlip84FKQ4kqjUmyQ_kqRfEdII' } }
$expectedReasons = @{ classified = 'signin_rejected'; tainted = 'signin_rejected'; nonjson = 'child_result_invalid'; schema = 'child_result_invalid'; timeout = 'process_timeout'; start = 'process_launch_failed'; transport = 'process_transport_failed'; exit = 'child_exit_mismatch' }
try {
    $null = New-Item -ItemType Directory -Path $fixtureRoot
    Set-Content -LiteralPath $ownerMarker -Value $ownershipId -Encoding ascii
    foreach ($scenario in @('pass','classified','tainted','nonjson','schema','timeout','start','transport','exit')) {
        $caseRoot = Join-Path $fixtureRoot $scenario
        $caseTools = Join-Path $caseRoot 'tools'
        $caseBackend = Join-Path $caseRoot 'Backend\CloudflareMultiplayerPoC'
        foreach ($directory in @($caseTools,(Join-Path $caseBackend 'staging'),(Join-Path $caseBackend 'scripts'),(Join-Path $caseBackend 'node_modules\tsx'))) {
            $null = New-Item -ItemType Directory -Path $directory -Force
        }
        Copy-Item -LiteralPath $actualLauncher -Destination (Join-Path $caseTools 'run_master92_remote_acceptance.ps1')
        Copy-Item -LiteralPath $actualSanitizer -Destination (Join-Path $caseTools 'master92_acceptance_evidence.ps1')
        Set-Content -LiteralPath (Join-Path $caseTools 'master92_private_stdin.ps1') -Value $stubHelper -Encoding utf8
        $wrapperPath = Join-Path $caseTools 'invoke_fixture.ps1'
        Set-Content -LiteralPath $wrapperPath -Value $wrapper -Encoding utf8
        $publicTargets | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $caseBackend 'staging\targets.json') -Encoding utf8
        $publicConfig | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $caseBackend 'wrangler.staging.jsonc') -Encoding utf8
        Set-Content -LiteralPath (Join-Path $caseBackend 'scripts\master92-staging-remote-acceptance.ts') -Value '// Offline placeholder; never executed.' -Encoding ascii
        Set-Content -LiteralPath (Join-Path $caseBackend 'node_modules\tsx\package.json') -Value '{}' -Encoding ascii

        $process = $null
        try {
            $start = New-Object Diagnostics.ProcessStartInfo
            $start.FileName = $engine
            $start.Arguments = '-NoProfile -ExecutionPolicy Bypass -File "' + $wrapperPath + '"'
            $start.WorkingDirectory = $caseRoot
            $start.UseShellExecute = $false; $start.CreateNoWindow = $true
            $start.RedirectStandardOutput = $true; $start.RedirectStandardError = $true
            $start.EnvironmentVariables['MASTER92_LAUNCHER_FIXTURE_SCENARIO'] = $scenario
            $process = New-Object Diagnostics.Process; $process.StartInfo = $start
            [void]$process.Start()
            $stdoutTask = $process.StandardOutput.ReadToEndAsync(); $stderrTask = $process.StandardError.ReadToEndAsync()
            if (-not $process.WaitForExit(20000)) { $process.Kill(); [void]$process.WaitForExit(5000); throw 'Offline launcher fixture exceeded its bounded runtime.' }
            if (-not $stdoutTask.Wait(5000) -or -not $stderrTask.Wait(5000)) { throw 'Offline launcher fixture output did not finish.' }
            $stdout = $stdoutTask.Result; $stderr = $stderrTask.Result
            $savedPath = Join-Path $caseRoot 'Saved\Master9_2\staging-remote-acceptance.json'
            if (-not (Test-Path -LiteralPath $savedPath)) { throw ('Offline launcher did not save evidence for case ' + $scenario) }
            $savedText = Get-Content -LiteralPath $savedPath -Raw
            if ($savedText.Contains('FAKE_PRIVATE_') -or $stdout.Contains('FAKE_PRIVATE_') -or $stderr.Contains('FAKE_PRIVATE_')) { throw 'Offline launcher leaked a non-secret private-input fixture marker.' }
            $saved = $savedText | ConvertFrom-Json
            $boundary = Get-Content -LiteralPath (Join-Path $caseRoot 'boundary.json') -Raw | ConvertFrom-Json
            if ($boundary.prompts -ne 8 -or -not $boundary.hiddenOnly -or -not $boundary.payloadAndArgumentsValid -or $boundary.helperCalls -ne 1) { throw ('Offline launcher boundary contract failed for case ' + $scenario) }
            if ($scenario -eq 'pass') {
                if ($process.ExitCode -ne 0 -or $saved.status -cne 'PASS' -or $saved.phase -cne 'complete' -or $saved.loginProgress.succeeded -ne 4) { throw 'Offline launcher valid PASS fixture failed.' }
            }
            else {
                if ($process.ExitCode -eq 0 -or $saved.status -cne 'FAIL' -or $saved.failure.code -cne $expectedReasons[$scenario]) { throw ('Offline launcher failure classification fixture failed for case ' + $scenario) }
                if ($scenario -eq 'classified' -or $scenario -eq 'tainted') {
                    if ($saved.failure.category -cne 'authentication' -or $saved.failure.playerIndex -ne 2 -or $saved.loginProgress.succeeded -ne 1) { throw 'Offline launcher lost sanitized authentication classification.' }
                }
            }
            if (@($saved.checks.PSObject.Properties).Count -ne 13) { throw 'Offline launcher did not preserve the complete check schema.' }
            $casesPassed++
        }
        finally {
            if ($null -ne $process) {
                try { if (-not $process.HasExited) { $process.Kill(); [void]$process.WaitForExit(5000) } } catch { }
                $process.Dispose()
            }
            $stdout = $null; $stderr = $null; $savedText = $null; $stdoutTask = $null; $stderrTask = $null
        }
    }
    if ($null -ne $originalEvidenceHash) {
        if ((Get-FileHash -LiteralPath $actualEvidence -Algorithm SHA256).Hash -cne $originalEvidenceHash) { throw 'Actual acceptance evidence changed during offline fixtures.' }
    }
    elseif (Test-Path -LiteralPath $actualEvidence) { throw 'Offline fixtures unexpectedly created actual acceptance evidence.' }
    Write-Output "PASS: PowerShell $($PSVersionTable.PSVersion), $casesPassed offline launcher cases, four fake accounts/eight hidden prompts per case, safe evidence and classifications, actual evidence unchanged; Node/HTTP/WSS never invoked."
}
finally {
    # Remove only the resolved, uniquely owned temporary fixture directory.
    if (Test-Path -LiteralPath $fixtureRoot) {
        $resolvedRoot = [IO.Path]::GetFullPath((Resolve-Path -LiteralPath $fixtureRoot).Path)
        $allowedPrefix = $tempParent.TrimEnd([char[]]'\/') + [IO.Path]::DirectorySeparatorChar
        $owned = $resolvedRoot.StartsWith($allowedPrefix, [StringComparison]::OrdinalIgnoreCase) -and
            [IO.Path]::GetFileName($resolvedRoot) -ceq ('dominonline-master92-launcher-fixture-' + $ownershipId) -and
            (Test-Path -LiteralPath $ownerMarker) -and (Get-Content -LiteralPath $ownerMarker -Raw).Trim() -ceq $ownershipId
        if (-not $owned) { throw 'Temporary fixture cleanup refused an unverified directory.' }
        Remove-Item -LiteralPath $resolvedRoot -Recurse -Force
    }
}

