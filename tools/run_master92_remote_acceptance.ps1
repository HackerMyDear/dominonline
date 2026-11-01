# Credentials travel only through a private, BOM-free UTF-8 stdin pipe.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'master92_private_stdin.ps1')
. (Join-Path $PSScriptRoot 'master92_acceptance_evidence.ps1')

$projectRoot = Split-Path -Parent $PSScriptRoot
$backendRoot = Join-Path $projectRoot 'Backend\CloudflareMultiplayerPoC'
$resultPath = Join-Path $projectRoot 'Saved\Master9_2\staging-remote-acceptance.json'
$result = New-Master92AcceptanceEvidence
$phase = 'launcher_configuration'
$credentials = @()
$payload = $null
$payloadBytes = $null
$child = $null
$childMayHaveRun = $false
try {
    # Check public pins and local dependencies before requesting private input.
    $target = Get-Content -LiteralPath (Join-Path $backendRoot 'staging\targets.json') -Raw | ConvertFrom-Json
    $config = Get-Content -LiteralPath (Join-Path $backendRoot 'wrangler.staging.jsonc') -Raw | ConvertFrom-Json
    $expectedUsers = @(
        'be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3',
        '2308e948-989f-4ff3-b23e-ddec67334fdb',
        '1c640cfc-da3e-40dc-825b-196dddb51056',
        '338026bb-c9a2-499b-bc06-31bf3a6adf5d'
    )
    if ($target.projectRef -cne 'hlqwjmijgnodkrzsabpm' -or
        $target.workerName -cne 'dominonline-multiplayer-staging' -or
        $target.cloudflareAccountId -cne '2626ba6ac36db4e82f6338fb8b4b56d3' -or
        @($target.intendedUsers).Count -ne 4 -or
        $config.vars.SUPABASE_URL -cne 'https://hlqwjmijgnodkrzsabpm.supabase.co' -or
        $config.vars.SUPABASE_PUBLISHABLE_KEY -cne 'sb_publishable_xciZZNlip84FKQ4kqjUmyQ_kqRfEdII') {
        throw 'launcher_configuration_invalid'
    }
    for ($i = 0; $i -lt 4; $i++) {
        if ($target.intendedUsers[$i] -cne $expectedUsers[$i]) { throw 'launcher_configuration_invalid' }
    }
    $node = Get-Command node -CommandType Application -ErrorAction Stop | Select-Object -First 1
    if (-not (Test-Path -LiteralPath (Join-Path $backendRoot 'scripts\master92-staging-remote-acceptance.ts')) -or
        -not (Test-Path -LiteralPath (Join-Path $backendRoot 'node_modules\tsx\package.json'))) {
        throw 'launcher_configuration_invalid'
    }

    $phase = 'credential_input'
    for ($i = 0; $i -lt 4; $i++) {
        Write-Host "Privately sign in staging test account $($i + 1) of 4. Inputs are hidden and are never saved."
        $emailSecure = $null
        $passwordSecure = $null
        $emailPointer = [IntPtr]::Zero
        $passwordPointer = [IntPtr]::Zero
        try {
            $emailSecure = Read-Host 'Staging account email (hidden)' -AsSecureString
            $passwordSecure = Read-Host 'Staging account password (hidden)' -AsSecureString
            $emailPointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($emailSecure)
            $passwordPointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($passwordSecure)
            $credentials += [ordered]@{
                expectedUserId = $expectedUsers[$i]
                email = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($emailPointer)
                password = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($passwordPointer)
            }
        }
        finally {
            if ($emailPointer -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($emailPointer) }
            if ($passwordPointer -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($passwordPointer) }
            if ($null -ne $emailSecure) { $emailSecure.Dispose() }
            if ($null -ne $passwordSecure) { $passwordSecure.Dispose() }
        }
    }
    $payload = [ordered]@{
        projectRef = $target.projectRef
        supabaseUrl = $config.vars.SUPABASE_URL
        workerUrl = 'https://dominonline-multiplayer-staging.poslandika.workers.dev'
        publishableKey = $config.vars.SUPABASE_PUBLISHABLE_KEY
        credentials = $credentials
    } | ConvertTo-Json -Depth 5 -Compress
    foreach ($credential in $credentials) { $credential.email = ''; $credential.password = '' }
    $payloadBytes = (New-Object System.Text.UTF8Encoding($false, $true)).GetBytes($payload)
    $payload = $null

    $phase = 'process_start'
    $childMayHaveRun = $true
    $child = Invoke-Master92PrivateProcess -NodePath $node.Source -Arguments '--import tsx scripts/master92-staging-remote-acceptance.ts' -WorkingDirectory $backendRoot -InputBytes $payloadBytes
    $payloadBytes = $null
    if ($child.TimedOut) {
        $phase = 'process_wait'
        throw 'process_timeout'
    }
    $phase = 'child_output'
    $result = ConvertTo-Master92SafeAcceptanceEvidence -ChildText $child.StdOut
    $child.StdOut = $null
    if (($result.status -eq 'PASS' -and $child.ExitCode -ne 0) -or
        ($result.status -eq 'FAIL' -and $child.ExitCode -eq 0)) {
        throw 'child_exit_mismatch'
    }
    $result.childExitCode = [int]$child.ExitCode
}
catch {
    # Classify using phase and fixed helper codes only. Never echo exception text,
    # invocation details, child stderr, child stdout or provider response bodies.
    $code = 'unexpected_runtime_failure'
    if ($phase -eq 'launcher_configuration') { $code = 'launcher_configuration_invalid' }
    elseif ($phase -eq 'credential_input') { $code = 'credential_input_failed' }
    elseif ($phase -eq 'process_start') {
        if ($_.Exception.Message -ceq 'Private verification process could not start.') {
            $code = 'process_launch_failed'
            $childMayHaveRun = $false
        }
        else { $code = 'process_transport_failed' }
    }
    elseif ($phase -eq 'process_wait') { $code = 'process_timeout' }
    elseif ($phase -eq 'child_output') {
        $code = 'child_result_invalid'
        if ($_.Exception.Message -ceq 'child_exit_mismatch') { $code = 'child_exit_mismatch' }
    }
    $result = New-Master92AcceptanceEvidence
    $result.phase = $phase
    $result.failure = [ordered]@{ phase = $phase; category = 'script_runtime'; code = $code }
    $result.reason = $code
    if ($childMayHaveRun) { $result.cleanupState = 'UNRESOLVED' }
}
finally {
    foreach ($credential in $credentials) { $credential.email = ''; $credential.password = '' }
    if ($payloadBytes -is [byte[]]) { [Array]::Clear($payloadBytes, 0, $payloadBytes.Length) }
    if ($null -ne $child) { $child.StdOut = $null }
    $credentials = $null
    $payloadBytes = $null
    $payload = $null
    $child = $null
}

$result.powerShellVersion = $PSVersionTable.PSVersion.ToString()
$safeJson = $result | ConvertTo-Json -Depth 8
try {
    $null = New-Item -ItemType Directory -Path (Split-Path -Parent $resultPath) -Force
    $safeJson | Set-Content -LiteralPath $resultPath -Encoding utf8
}
catch {
    Write-Host 'Sanitized acceptance evidence could not be saved.'
    Write-Output $safeJson
    exit 1
}
Write-Output $safeJson
Write-Host "Sanitized acceptance evidence saved to $resultPath"
if ($result.status -ne 'PASS') { exit 1 }
