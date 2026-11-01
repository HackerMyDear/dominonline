param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('Verify', 'Initial', 'Activate', 'Disable')]
    [string]$Mode
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$backendRoot = Join-Path $projectRoot 'backend\CloudflareMultiplayerPoC'
$evidenceRoot = Join-Path $projectRoot 'Saved\Master9_2'
$configPath = Join-Path $backendRoot 'wrangler.staging.jsonc'
$targetPath = Join-Path $backendRoot 'staging\targets.json'
$bundlePath = Join-Path $evidenceRoot 'Secrets\staging-bindings.dpapi'
$ipKeyPath = Join-Path $evidenceRoot 'Secrets\staging-ip-hash-key.dpapi'

function Get-DpapiText {
    param([Parameter(Mandatory = $true)][string]$Path)
    $protectedText = (Get-Content -LiteralPath $Path -Raw).Trim()
    $secure = ConvertTo-SecureString -String $protectedText
    $pointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure)
    try {
        return [Runtime.InteropServices.Marshal]::PtrToStringBSTR($pointer)
    }
    finally {
        [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pointer)
        $secure.Dispose()
        $protectedText = $null
    }
}

function Send-WranglerSecret {
    param(
        [Parameter(Mandatory = $true)][string]$Name,
        [Parameter(Mandatory = $true)][string]$Value
    )
    $node = Get-Command node -ErrorAction Stop
    $start = New-Object System.Diagnostics.ProcessStartInfo
    $start.FileName = $node.Source
    $start.Arguments = 'node_modules/wrangler/bin/wrangler.js secret put ' + $Name + ' --config wrangler.staging.jsonc'
    $start.WorkingDirectory = $backendRoot
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true

    $process = New-Object System.Diagnostics.Process
    $process.StartInfo = $start
    $stdoutTask = $null
    $stderrTask = $null
    $bytes = $null
    try {
        if (-not $process.Start()) { throw 'Wrangler process could not start.' }
        $stdoutTask = $process.StandardOutput.ReadToEndAsync()
        $stderrTask = $process.StandardError.ReadToEndAsync()
        $bytes = (New-Object System.Text.UTF8Encoding($false)).GetBytes($Value + "`n")
        $process.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
        $process.StandardInput.BaseStream.Flush()
        $process.StandardInput.Close()
        $process.WaitForExit()
        $null = $stdoutTask.Result
        $null = $stderrTask.Result
        if ($process.ExitCode -ne 0) { throw 'Wrangler secret provisioning failed; output was suppressed.' }
    }
    finally {
        if ($bytes) { [Array]::Clear($bytes, 0, $bytes.Length) }
        if ($process) { $process.Dispose() }
        $stdoutTask = $null
        $stderrTask = $null
    }
}

if (-not (Test-Path -LiteralPath $configPath) -or -not (Test-Path -LiteralPath $targetPath)) {
    throw 'Staging configuration is incomplete.'
}
$config = Get-Content -LiteralPath $configPath -Raw | ConvertFrom-Json
$target = Get-Content -LiteralPath $targetPath -Raw | ConvertFrom-Json
if ($config.name -ne 'dominonline-multiplayer-staging' -or
    $config.account_id -ne '2626ba6ac36db4e82f6338fb8b4b56d3' -or
    $config.vars.SUPABASE_URL -ne 'https://hlqwjmijgnodkrzsabpm.supabase.co' -or
    $target.projectRef -ne 'hlqwjmijgnodkrzsabpm' -or
    $target.workerName -ne $config.name -or
    $target.cloudflareAccountId -ne $config.account_id -or
    @($target.intendedUsers).Count -ne 4) {
    throw 'Staging identity validation failed; no secret was sent.'
}

$decryptedBundle = Get-DpapiText -Path $bundlePath
$bundle = $decryptedBundle | ConvertFrom-Json
$decryptedBundle = $null
$allowlist = @(([string]$bundle.PILOT_ALLOWLIST) | ConvertFrom-Json)
$expectedUsers = @($target.intendedUsers | ForEach-Object { [string]$_ } | Sort-Object)
$actualUsers = @($allowlist | ForEach-Object { [string]$_ } | Sort-Object)
if ($bundle.PILOT_ENABLED -ne 'false' -or $allowlist.Count -ne 4 -or
    (@($actualUsers | Where-Object { $_ -notin $expectedUsers })).Count -ne 0 -or
    (@($expectedUsers | Where-Object { $_ -notin $actualUsers })).Count -ne 0) {
    throw 'Staging secret bundle validation failed; no secret was sent.'
}

$ipKey = [string]$bundle.PILOT_IP_HASH_KEY
if ([string]::IsNullOrWhiteSpace($ipKey)) {
    $ipKey = Get-DpapiText -Path $ipKeyPath
}
try {
    $keyBytes = [Convert]::FromBase64String($ipKey)
    if ($keyBytes.Length -ne 32) { throw 'Invalid staging key.' }
}
catch {
    if ($ipKey -notmatch '^[0-9a-fA-F]{64}$') { throw 'Staging IP key validation failed; no secret was sent.' }
}
if ($keyBytes) { [Array]::Clear($keyBytes, 0, $keyBytes.Length); $keyBytes = $null }

if ($Mode -eq 'Verify') {
    [pscustomobject]@{ status = 'PASS'; worker = $config.name; projectRef = $target.projectRef; allowlistCount = $allowlist.Count; ipKeyEntropyBits = 256; valuesPrinted = $false } | ConvertTo-Json -Compress
    $ipKey = $null
    $bundle = $null
    exit 0
}

switch ($Mode) {
    'Initial' {
        $values = @(
            @{ Name = 'PILOT_ENABLED'; Value = 'false' },
            @{ Name = 'PILOT_ALLOWLIST'; Value = (ConvertTo-Json -InputObject $allowlist -Compress) },
            @{ Name = 'PILOT_IP_HASH_KEY'; Value = $ipKey }
        )
    }
    'Activate' { $values = @(@{ Name = 'PILOT_ENABLED'; Value = 'true' }) }
    'Disable' { $values = @(@{ Name = 'PILOT_ENABLED'; Value = 'false' }) }
}

$completed = @()
try {
    foreach ($item in $values) {
        Send-WranglerSecret -Name $item.Name -Value $item.Value
        $completed += $item.Name
        $item.Value = $null
    }
}
finally {
    foreach ($item in $values) { $item.Value = $null }
    $values = $null
    $ipKey = $null
    $bundle = $null
    $allowlist = $null
    $actualUsers = $null
    $expectedUsers = $null
}

[pscustomobject]@{ status = 'PASS'; mode = $Mode; worker = $config.name; updatedBindings = $completed; valuesPrinted = $false; childOutputRecorded = $false } | ConvertTo-Json -Compress
