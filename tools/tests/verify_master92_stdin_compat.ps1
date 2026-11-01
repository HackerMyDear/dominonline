$ErrorActionPreference='Stop'
$node='C:/Program Files/nodejs/node.exe'
$fixtureScript=Join-Path $PSScriptRoot 'read_stdin_fixture.mjs'
$loginHelper=Join-Path (Split-Path -Parent $PSScriptRoot) 'verify_master92_staging_login.ps1'
if(-not (Test-Path -LiteralPath $node)){throw 'Node.js executable is unavailable'}
$parseTokens=$null;$parseErrors=$null
[System.Management.Automation.Language.Parser]::ParseFile($loginHelper,[ref]$parseTokens,[ref]$parseErrors)|Out-Null
if($parseErrors.Count -gt 0){throw 'Staging login helper has a PowerShell syntax error'}
$accented='Azeri: '+[char]0x015F+[char]0x0259+[char]0x0066+[char]0x0259+[char]0x0071+' / emoji: '+[char]::ConvertFromUtf32(0x1F3B2)
$fixture=[ordered]@{fixture=$accented;count=4}
$payload=$fixture|ConvertTo-Json -Compress
$payloadBytes=$null;$process=$null;$stdinStream=$null;$processStarted=$false
try{
 $start=New-Object System.Diagnostics.ProcessStartInfo
 $start.FileName=$node
 $start.Arguments='"'+$fixtureScript+'"'
 $start.WorkingDirectory=$PSScriptRoot
 $start.UseShellExecute=$false;$start.CreateNoWindow=$true
 $start.RedirectStandardInput=$true;$start.RedirectStandardOutput=$true;$start.RedirectStandardError=$true
 $process=New-Object System.Diagnostics.Process;$process.StartInfo=$start
 [void]$process.Start();$processStarted=$true
 $utf8=New-Object System.Text.UTF8Encoding($false,$true)
 $payloadBytes=$utf8.GetBytes($payload)
 $stdinStream=$process.StandardInput.BaseStream
 $stdinStream.Write($payloadBytes,0,$payloadBytes.Length);$stdinStream.Flush()
 $process.StandardInput.Close()
 [Array]::Clear($payloadBytes,0,$payloadBytes.Length);$payloadBytes=$null;$payload=$null
 $output=$process.StandardOutput.ReadToEnd();$discardedError=$process.StandardError.ReadToEnd();$process.WaitForExit()
 if($process.ExitCode -ne 0 -or $output.Trim() -ne 'stdin_fixture_PASS'){
  $marker=$output.Trim()
  if($marker -notin @('stdin_fixture_PASS','stdin_fixture_FAIL')){$marker='no_safe_marker'}
  throw "UTF-8 stdin fixture failed (exit $($process.ExitCode), marker $marker); input and child diagnostics were withheld"
 }
 Write-Output "PASS: UTF-8 stdin pipe on PowerShell $($PSVersionTable.PSVersion)"
}finally{
 if($payloadBytes -is [byte[]]){[Array]::Clear($payloadBytes,0,$payloadBytes.Length)}
 if($processStarted -and -not $process.HasExited){$process.StandardInput.Close();$process.WaitForExit(5000)|Out-Null}
 $payloadBytes=$null;$payload=$null;$fixture=$null;$output=$null;$discardedError=$null;$stdinStream=$null;$utf8=$null
}
