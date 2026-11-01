param(
    [Parameter(Mandatory = $true)]
    [string]$InputRoot,
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^[A-Za-z0-9_-]{1,32}$')]
    [string]$ClientLabel,
    [string]$OutputRoot
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $InputRoot -PathType Container)) {
    throw 'input_root_missing'
}

$resolvedInput = (Resolve-Path -LiteralPath $InputRoot).Path
if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $resolvedInput 'Sanitized'
}
New-Item -ItemType Directory -Force -Path $OutputRoot | Out-Null
$resolvedOutput = (Resolve-Path -LiteralPath $OutputRoot).Path

# Only diagnostic lines that can describe transport/test state are retained.
# Lines mentioning credentials, identity, private state, or protocol secrets are
# discarded before redaction so a future log format cannot accidentally add them.
$safeTerms = @(
    'MASTER93', 'DominoTransport', 'NetworkFailure', 'WebSocket', 'snapshot',
    'reconnect', 'latency', 'lobby', 'seat', 'score', 'turn', 'cleanup', 'ticket',
    'error', 'warning', 'match', 'stateVersion', 'state_version'
)
$forbiddenTerms = @(
    'bearer', 'access_token', 'refresh_token', 'id_token', 'authorization',
    'password', 'secret', 'private_key', 'apikey', 'jwt', 'claim',
    'private', 'hand', 'user_id', 'userid', 'uuid', 'email', 'cookie'
)

function Redact-Master93Line([string]$Line) {
    $value = $Line
    $value = [regex]::Replace($value, '(?i)Bearer\s+[A-Za-z0-9._~-]+', 'Bearer <redacted>')
    $value = [regex]::Replace($value, '(?i)eyJ[A-Za-z0-9_-]{8,}\.[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+', '<jwt-redacted>')
    $value = [regex]::Replace($value, '(?i)sb_publishable_[A-Za-z0-9_-]+', '<publishable-key-redacted>')
    $value = [regex]::Replace($value, '(?i)\b[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\b', '<uuid-redacted>')
    $value = [regex]::Replace($value, '(?i)\b[0-9a-f]{32}\b', '<id-redacted>')
    $value = [regex]::Replace($value, '(?i)(access_token|refresh_token|id_token|password|secret|ticket|authorization)\s*[:=]\s*[^,;\s}]+', '$1=<redacted>')
    return $value
}

$logFiles = @(Get-ChildItem -LiteralPath $resolvedInput -Recurse -File -ErrorAction Stop |
    Where-Object {
        $_.Extension -in @('.log', '.txt', '.json') -and
        $_.FullName -notlike "$resolvedOutput\*" -and
        $_.FullName -notmatch '(?i)\\Sanitized[^\\]*(\\|$)'
    })
$safeLines = New-Object System.Collections.Generic.List[string]
$readErrors = New-Object System.Collections.Generic.List[string]
$filteredLines = 0

foreach ($file in $logFiles) {
    try {
        foreach ($line in [System.IO.File]::ReadAllLines($file.FullName)) {
            $lower = $line.ToLowerInvariant()
            $hasForbidden = $false
            foreach ($term in $forbiddenTerms) {
                if ($lower.Contains($term)) { $hasForbidden = $true; break }
            }
            $hasSafeTerm = $false
            foreach ($term in $safeTerms) {
                if ($lower.Contains($term.ToLowerInvariant())) { $hasSafeTerm = $true; break }
            }
            if ($hasForbidden -or -not $hasSafeTerm) {
                $filteredLines++
                continue
            }
            [void]$safeLines.Add((Redact-Master93Line $line))
        }
    }
    catch {
        [void]$readErrors.Add('log_read_failed')
    }
}

$safePath = Join-Path $resolvedOutput ($ClientLabel + '-sanitized.log')
[System.IO.File]::WriteAllLines($safePath, $safeLines.ToArray(), (New-Object System.Text.UTF8Encoding($false)))
$hash = (Get-FileHash -LiteralPath $safePath -Algorithm SHA256).Hash
$summary = [ordered]@{
    schemaVersion = 1
    status = if ($readErrors.Count -eq 0) { 'PASS' } else { 'PARTIAL' }
    clientLabel = $ClientLabel
    utc = [DateTime]::UtcNow.ToString('o')
    inputFileCount = $logFiles.Count
    retainedLineCount = $safeLines.Count
    filteredLineCount = $filteredLines
    readErrorCount = $readErrors.Count
    sanitizedSha256 = $hash
    sanitizedLog = (Split-Path -Leaf $safePath)
    errors = @($readErrors | Select-Object -Unique)
}
$summaryPath = Join-Path $resolvedOutput ($ClientLabel + '-summary.json')
$summary | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $summaryPath -Encoding UTF8
[ordered]@{
    status = $summary.status
    clientLabel = $ClientLabel
    output = $resolvedOutput
    sanitizedLog = (Split-Path -Leaf $safePath)
    summary = (Split-Path -Leaf $summaryPath)
    retainedLineCount = $safeLines.Count
    filteredLineCount = $filteredLines
} | ConvertTo-Json -Compress
