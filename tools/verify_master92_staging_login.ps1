param([ValidateRange(1,4)][int]$Player=1)
$ErrorActionPreference='Stop'
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$backend=Join-Path $projectRoot 'Backend/CloudflareMultiplayerPoC'
$target=Get-Content -LiteralPath (Join-Path $backend 'staging/targets.json') -Raw|ConvertFrom-Json
if($target.projectRef -ne 'hlqwjmijgnodkrzsabpm'){throw 'Pinned staging project mismatch'}
$output=Join-Path $projectRoot ('Saved/Master9_2/LiveAuth-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $output|Out-Null
Write-Host "Private staging login for player $Player, UUID $($target.intendedUsers[$Player-1])"
Write-Host 'Enter only that staging account. Credentials are piped in memory; no password/token is saved.'
Write-Host 'This verifies profile/RLS/refresh and logs out only the session created by this check.'
$emailSecure=Read-Host 'Staging account email (hidden)' -AsSecureString
$passwordSecure=Read-Host 'Staging account password (hidden)' -AsSecureString
$emailPointer=[IntPtr]::Zero;$passwordPointer=[IntPtr]::Zero
$payloadBytes=$null;$process=$null;$processStarted=$false
try{
 $emailPointer=[Runtime.InteropServices.Marshal]::SecureStringToBSTR($emailSecure)
 $passwordPointer=[Runtime.InteropServices.Marshal]::SecureStringToBSTR($passwordSecure)
 $record=[ordered]@{expectedUserId=$target.intendedUsers[$Player-1];
  email=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($emailPointer);
  password=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($passwordPointer)}
 $payload=$record|ConvertTo-Json -Compress
 $record.email='';$record.password=''
 $start=New-Object System.Diagnostics.ProcessStartInfo
 $start.FileName='C:/Program Files/nodejs/node.exe'
 $start.Arguments='--import tsx scripts/verify-staging-login.ts'
 $start.WorkingDirectory=$backend;$start.UseShellExecute=$false;$start.CreateNoWindow=$true
 $start.RedirectStandardInput=$true;$start.RedirectStandardOutput=$true;$start.RedirectStandardError=$true
 $process=New-Object System.Diagnostics.Process;$process.StartInfo=$start
 [void]$process.Start();$processStarted=$true
 # StandardInputEncoding is unavailable on Windows PowerShell 5.1/.NET Framework.
 # Write explicit UTF-8 bytes to the pipe so both PS 5.1 and PS 7 send the same JSON.
 $utf8=New-Object System.Text.UTF8Encoding($false,$true)
 $payloadBytes=$utf8.GetBytes($payload)
 $stdinStream=$process.StandardInput.BaseStream
 $stdinStream.Write($payloadBytes,0,$payloadBytes.Length)
 $stdinStream.Flush()
 $process.StandardInput.Close()
 [Array]::Clear($payloadBytes,0,$payloadBytes.Length);$payloadBytes=$null
 $payload=$null
 $result=$process.StandardOutput.ReadToEnd();$discardedError=$process.StandardError.ReadToEnd();$process.WaitForExit()
 $json=$result|ConvertFrom-Json
 if($json.projectRef -ne 'hlqwjmijgnodkrzsabpm' -or $json.userId -ne $target.intendedUsers[$Player-1]){throw 'Verifier returned invalid staging identity'}
 $json|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $output 'result.json') -Encoding utf8
 $json|ConvertTo-Json -Depth 5
 Write-Host "Sanitized evidence: $output"
 if($process.ExitCode -ne 0){throw 'Live staging verification did not pass. No credentials were logged.'}
}finally{
 if($emailPointer -ne [IntPtr]::Zero){[Runtime.InteropServices.Marshal]::ZeroFreeBSTR($emailPointer)}
 if($passwordPointer -ne [IntPtr]::Zero){[Runtime.InteropServices.Marshal]::ZeroFreeBSTR($passwordPointer)}
 if($payloadBytes -is [byte[]]){[Array]::Clear($payloadBytes,0,$payloadBytes.Length)}
 if($processStarted -and -not $process.HasExited){$process.StandardInput.Close();$process.WaitForExit(5000)|Out-Null}
 $emailSecure.Dispose();$passwordSecure.Dispose();$payload=$null;$payloadBytes=$null;$record=$null;$discardedError=$null;$stdinStream=$null;$utf8=$null
}
