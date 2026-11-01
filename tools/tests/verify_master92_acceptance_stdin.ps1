$ErrorActionPreference = 'Stop'
$helper = Join-Path (Split-Path -Parent $PSScriptRoot) 'master92_private_stdin.ps1'
$fixtureScript = Join-Path $PSScriptRoot 'read_master92_acceptance_stdin_fixture.mjs'
$node = (Get-Command node -ErrorAction Stop).Source
$parseTokens = $null
$parseErrors = $null
foreach ($path in @($helper, $PSCommandPath)) {
    [System.Management.Automation.Language.Parser]::ParseFile($path, [ref]$parseTokens, [ref]$parseErrors) | Out-Null
    if ($parseErrors.Count -gt 0) { throw 'Private stdin helper/test syntax check failed.' }
}
. $helper

$accented = 'Azeri: ' + [char]0x015F + [char]0x0259 + 'f' + [char]0x0259 + 'q / emoji: ' + [char]::ConvertFromUtf32(0x1F3B2)
$credentials = @()
for ($i = 1; $i -le 4; $i++) {
    $credentials += [ordered]@{
        expectedUserId = 'fixture-user-' + $i
        email = 'fixture-player-' + $i + '@example.invalid'
        password = 'fixture-"quotes"\slash' + [char]10 + $accented
    }
}
$payload = [ordered]@{ fixture = $accented; credentials = $credentials } | ConvertTo-Json -Depth 5 -Compress
$utf8 = New-Object System.Text.UTF8Encoding($false, $true)
$originalInputEncoding = [Console]::InputEncoding
$fixtureArguments = '"' + $fixtureScript + '"'
$casesPassed = 0
try {
    foreach ($encodingCase in @('ASCII', 'UTF8_BOM', 'UTF16_BOM')) {
        if ($encodingCase -eq 'ASCII') { [Console]::InputEncoding = [Text.Encoding]::ASCII }
        if ($encodingCase -eq 'UTF8_BOM') { [Console]::InputEncoding = New-Object Text.UTF8Encoding($true) }
        if ($encodingCase -eq 'UTF16_BOM') { [Console]::InputEncoding = [Text.Encoding]::Unicode }
        $before = [Console]::InputEncoding
        $beforePreamble = [Convert]::ToBase64String($before.GetPreamble())
        $bytes = $utf8.GetBytes($payload)
        $output = @(Invoke-Master92PrivateProcess -NodePath $node -Arguments $fixtureArguments -WorkingDirectory $PSScriptRoot -InputBytes $bytes -TimeoutMilliseconds 10000)
        if ($output.Count -ne 1 -or $output[0].ExitCode -ne 0 -or $output[0].TimedOut -or $output[0].StdOut.Trim() -ne 'private_stdin_fixture_PASS') {
            throw 'Exact UTF-8 four-account JSON fixture failed.'
        }
        if ([Console]::InputEncoding.CodePage -ne $before.CodePage -or [Convert]::ToBase64String([Console]::InputEncoding.GetPreamble()) -ne $beforePreamble) {
            throw 'Console input encoding was not restored.'
        }
        if (@($bytes | Where-Object { $_ -ne 0 }).Count -ne 0) { throw 'Input bytes were not cleared.' }
        $casesPassed++
    }

    $bytes = $utf8.GetBytes('{}')
    $stderrOutput = @(Invoke-Master92PrivateProcess -NodePath $node -Arguments ($fixtureArguments + ' stderr') -WorkingDirectory $PSScriptRoot -InputBytes $bytes -TimeoutMilliseconds 10000)
    if ($stderrOutput.Count -ne 1 -or $stderrOutput[0].ExitCode -ne 9 -or $stderrOutput[0].StdOut.Trim() -ne 'private_stdin_stderr_fixture_PASS' -or $null -ne $stderrOutput[0].PSObject.Properties['StdErr']) {
        throw 'Private stderr capture fixture failed.'
    }
    $bytes = $utf8.GetBytes('{}')
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $timeoutOutput = Invoke-Master92PrivateProcess -NodePath $node -Arguments ($fixtureArguments + ' timeout') -WorkingDirectory $PSScriptRoot -InputBytes $bytes -TimeoutMilliseconds 250
    $watch.Stop()
    if (-not $timeoutOutput.TimedOut -or $watch.ElapsedMilliseconds -gt 12000) { throw 'Bounded timeout fixture failed.' }

    $before = [Console]::InputEncoding
    $beforePreamble = [Convert]::ToBase64String($before.GetPreamble())
    $bytes = $utf8.GetBytes('{}')
    $failedSafely = $false
    try {
        $null = Invoke-Master92PrivateProcess -NodePath (Join-Path $PSScriptRoot 'missing-fixture-node.exe') -Arguments 'public-fixture-argument' -WorkingDirectory $PSScriptRoot -InputBytes $bytes -TimeoutMilliseconds 1000
    }
    catch { $failedSafely = $_.Exception.Message -eq 'Private verification process could not start.' }
    if (-not $failedSafely) { throw 'Failed start did not produce the safe classifier.' }
    if ([Console]::InputEncoding.CodePage -ne $before.CodePage -or [Convert]::ToBase64String([Console]::InputEncoding.GetPreamble()) -ne $beforePreamble) {
        throw 'Failed start did not restore console input encoding.'
    }
    if (@($bytes | Where-Object { $_ -ne 0 }).Count -ne 0) { throw 'Failed start did not clear input bytes.' }
    Write-Output "PASS: PowerShell $($PSVersionTable.PSVersion), $casesPassed console encodings, exact four-account UTF-8 JSON, restored console, cleared bytes, withheld stderr, timeout and failed start; no network."
}
finally {
    [Console]::InputEncoding = $originalInputEncoding
    $payload = $null
    $credentials = $null
    $bytes = $null
}
