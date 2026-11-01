param([ValidateSet('Password','GoogleOnly')][string]$Method='Password')
$ErrorActionPreference='Stop'
$phase54Process=$null
$phase54Email=$null
$phase54Password=$null
$phase54EmailPointer=[IntPtr]::Zero
$phase54PasswordPointer=[IntPtr]::Zero
$phase54Exit=2
. (Join-Path $PSScriptRoot 'pilot-login-input.ps1')

function Read-Phase54Secret([string]$Prompt,[int]$Maximum) {
    [Console]::Error.Write($Prompt)
    $phase54Value=New-Object System.Security.SecureString
    $phase54Control=[Console]::TreatControlCAsInput
    try {
        [Console]::TreatControlCAsInput=$true
        while($true){
            $phase54Key=[Console]::ReadKey($true)
            if($phase54Key.Key -eq [ConsoleKey]::Escape -or ($phase54Key.Key -eq [ConsoleKey]::C -and ($phase54Key.Modifiers -band [ConsoleModifiers]::Control))){throw 'Cancelled'}
            if($phase54Key.Key -eq [ConsoleKey]::Enter){break}
            if($phase54Key.Key -eq [ConsoleKey]::Backspace){
                if($phase54Value.Length -gt 0){$phase54Value.RemoveAt($phase54Value.Length-1)}
            } elseif(![char]::IsControl($phase54Key.KeyChar)) {
                if($phase54Value.Length -ge $Maximum){throw 'Input too long'}
                $phase54Value.AppendChar($phase54Key.KeyChar)
            }
        }
        if($phase54Value.Length -eq 0){throw 'Input empty'}
        $phase54Value.MakeReadOnly()
        return $phase54Value
    } catch {
        $phase54Value.Dispose()
        throw 'Secure input failed'
    } finally {
        [Console]::TreatControlCAsInput=$phase54Control
        [Console]::Error.WriteLine()
    }
}

try {
    if($Method -eq 'GoogleOnly') {
        '{"check":"phase54_real_supabase_jwt","status":"BLOCKED","reason":"google_only_flow_not_supported_locally","realJwtTested":false,"credentialsPersisted":false,"gameplayEnabled":false}'
    } elseif([Console]::IsInputRedirected) {
        '{"check":"phase54_real_supabase_jwt","status":"BLOCKED","reason":"interactive_terminal_required","realJwtTested":false,"credentialsPersisted":false,"gameplayEnabled":false}'
    } else {
        [Console]::Error.WriteLine('DOMINONLINE: own existing pilot account, email/password only. Both inputs hidden; Esc cancels. Google-only / CAPTCHA / MFA: stop. No token input.')
        $phase54Email=Read-Phase54Secret 'E-poct (gizli), sonra Enter: ' 320
        $phase54Password=Read-Phase54Secret 'Parol (gizli), sonra Enter: ' 1024
        $phase54EmailPointer=[Runtime.InteropServices.Marshal]::SecureStringToBSTR($phase54Email)
        $phase54PasswordPointer=[Runtime.InteropServices.Marshal]::SecureStringToBSTR($phase54Password)
        $phase54Credentials=@{
            email=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($phase54EmailPointer)
            password=[Runtime.InteropServices.Marshal]::PtrToStringBSTR($phase54PasswordPointer)
        }
        $phase54Info=New-Object System.Diagnostics.ProcessStartInfo
        $phase54Info.FileName=(Get-Command node.exe -CommandType Application).Source
        $phase54Info.Arguments='--disable-sigusr1 --no-report-on-fatalerror --no-report-on-signal --no-report-uncaught-exception --import tsx "'+(Join-Path $PSScriptRoot 'verify-pilot-login.ts')+'"'
        $phase54Info.WorkingDirectory=Split-Path $PSScriptRoot -Parent
        $phase54Info.UseShellExecute=$false
        $phase54Info.CreateNoWindow=$true
        $phase54Info.RedirectStandardInput=$true
        $phase54Info.RedirectStandardOutput=$true
        $phase54Info.RedirectStandardError=$true
        # Allow only OS/runtime paths, excluding inherited tokens, Node debug,
        # inspector, TLS tracing, proxy and diagnostic-report options.
        $phase54Info.EnvironmentVariables.Clear()
        foreach($phase54Name in @('SystemRoot','WINDIR','PATH','TEMP','TMP','USERPROFILE','LOCALAPPDATA','APPDATA','SystemDrive','HOMEDRIVE','HOMEPATH')){
            $phase54EnvValue=[Environment]::GetEnvironmentVariable($phase54Name)
            if($phase54EnvValue){$phase54Info.EnvironmentVariables[$phase54Name]=$phase54EnvValue}
        }
        $phase54Info.EnvironmentVariables['TSX_DISABLE_CACHE']='1'
        $phase54Process=New-Object System.Diagnostics.Process
        $phase54Process.StartInfo=$phase54Info
        Start-PilotLoginChild -Process $phase54Process
        $phase54Output=$phase54Process.StandardOutput.ReadToEndAsync()
        $phase54Errors=$phase54Process.StandardError.ReadToEndAsync()
        Send-PilotLoginInput -Process $phase54Process -Credentials $phase54Credentials
        if(!$phase54Process.WaitForExit(45000)){$phase54Process.Kill();throw 'Timed out'}
        if($phase54Output.Result.Length -gt 8192){throw 'Result too large'}
        $phase54Result=$phase54Output.Result | ConvertFrom-Json
        $phase54Statuses=@('PASS','FAIL','BLOCKED')
        $phase54Reasons=@('verified','configuration_invalid','interactive_login_required','credential_transport_invalid','credential_input_too_large','email_format_invalid','password_input_invalid','login_rejected_or_additional_auth_required','auth_unavailable','auth_response_invalid','mfa_required','es256_required','jwt_rejected','identity_mismatch','identity_not_allowlisted')
        if($phase54Result.check -ne 'phase54_real_supabase_jwt' -or $phase54Result.status -notin $phase54Statuses -or $phase54Result.reason -notin $phase54Reasons){throw 'Invalid report'}
        $phase54Safe=[ordered]@{check='phase54_real_supabase_jwt';status=[string]$phase54Result.status;reason=[string]$phase54Result.reason;loginMethod='email_password';credentialsPersisted=$false;gameplayEnabled=$false;deployedWorkerAuthenticationTested=$false}
        foreach($phase54Field in @('authExchange','es256Signature','officialJwks','issuer','audience','expiration','kid','allowlist')){
            if($phase54Result.$phase54Field -notin $phase54Statuses){throw 'Invalid report'}
            $phase54Safe[$phase54Field]=[string]$phase54Result.$phase54Field
        }
        foreach($phase54Field in @('realJwtTested','recordedKidMatched','authRequestSent')){
            if($phase54Result.$phase54Field -isnot [bool]){throw 'Invalid report'}
            $phase54Safe[$phase54Field]=[bool]$phase54Result.$phase54Field
        }
        if($phase54Result.approvedSlot -isnot [int] -or $phase54Result.approvedSlot -lt 0 -or $phase54Result.approvedSlot -gt 4){throw 'Invalid report'}
        $phase54Safe.approvedSlot=[int]$phase54Result.approvedSlot
        $phase54ExpectedExit=if($phase54Safe.status -eq 'PASS'){0}elseif($phase54Safe.status -eq 'FAIL'){1}else{2}
        if($phase54Process.ExitCode -ne $phase54ExpectedExit){throw 'Exit mismatch'}
        $phase54Safe | ConvertTo-Json -Compress
        $phase54Exit=$phase54ExpectedExit
    }
} catch {
    '{"check":"phase54_real_supabase_jwt","status":"BLOCKED","reason":"secure_local_workflow_failed","realJwtTested":false,"credentialsPersisted":false,"gameplayEnabled":false}'
} finally {
    if($phase54Credentials){$phase54Credentials.Clear()}
    if($phase54EmailPointer -ne [IntPtr]::Zero){[Runtime.InteropServices.Marshal]::ZeroFreeBSTR($phase54EmailPointer)}
    if($phase54PasswordPointer -ne [IntPtr]::Zero){[Runtime.InteropServices.Marshal]::ZeroFreeBSTR($phase54PasswordPointer)}
    if($phase54Email){$phase54Email.Dispose()}
    if($phase54Password){$phase54Password.Dispose()}
    if($phase54Process){$phase54Process.Dispose()}
}
exit $phase54Exit
