# Synthetic pipe regression only. No prompts and no real Auth requests.
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'pilot-login-input.ps1')
$phase54OriginalEncoding=[Console]::InputEncoding
$phase54Cases=@()
$phase54Stage='setup'
try {
    foreach($phase54Mode in @('legacy_bom','fixed_utf8','fixed_oem','fixed_ansi')){
        $phase54Stage=$phase54Mode+'_setup'
        $phase54Process=$null
        try {
            [Console]::InputEncoding=if($phase54Mode -eq 'fixed_oem'){
                [Text.Encoding]::GetEncoding(866)
            }elseif($phase54Mode -eq 'fixed_ansi'){
                [Text.Encoding]::GetEncoding(1252)
            }else{New-Object Text.UTF8Encoding($true)}
            $phase54Info=New-Object Diagnostics.ProcessStartInfo
            $phase54Info.FileName=(Get-Command node.exe).Source
            $phase54Info.Arguments='--import tsx "'+(Join-Path $PSScriptRoot 'verify-pilot-login-fixtures.mjs')+'" --inspect-pipe-fixture'
            $phase54Info.WorkingDirectory=Split-Path $PSScriptRoot -Parent
            $phase54Info.UseShellExecute=$false
            $phase54Info.CreateNoWindow=$true
            $phase54Info.RedirectStandardInput=$true
            $phase54Info.RedirectStandardOutput=$true
            $phase54Info.RedirectStandardError=$true
            $phase54Process=New-Object Diagnostics.Process
            $phase54Process.StartInfo=$phase54Info
            if($phase54Mode -eq 'legacy_bom'){
                [void]$phase54Process.Start()
            }else{
                Start-PilotLoginChild -Process $phase54Process
            }
            $phase54Stage=$phase54Mode+'_send'
            $phase54Out=$phase54Process.StandardOutput.ReadToEndAsync()
            $phase54Err=$phase54Process.StandardError.ReadToEndAsync()
            $phase54Credentials=@{
                email='fixture@example.invalid'
                password=(' '+[char]0x0259+[char]0x015F+[char]0x0416+[char]0xD83D+[char]0xDD12+'$`"\ ')
            }
            if($phase54Mode -eq 'legacy_bom'){
                $phase54Process.StandardInput.WriteLine(($phase54Credentials | ConvertTo-Json -Compress))
                $phase54Process.StandardInput.Close()
                $phase54Credentials.Clear()
            }else{
                Send-PilotLoginInput -Process $phase54Process -Credentials $phase54Credentials
            }
            if(!$phase54Process.WaitForExit(20000)){$phase54Process.Kill();throw 'Fixture timeout'}
            $phase54Stage=$phase54Mode+'_inspect'
            $phase54Result=$phase54Out.Result | ConvertFrom-Json
            if($phase54Process.ExitCode -ne 0 -or $phase54Result.fixtureOnly -ne $true -or $phase54Result.strictDecoderRoundTrip -ne $true -or $phase54Credentials.Count -ne 0){throw 'Round trip failed'}
            if($phase54Mode -eq 'legacy_bom'){
                if($phase54Result.utf8Bom -ne $true -or $phase54Result.legacyJsonParsed -ne $false){throw 'Legacy reproduction failed'}
            }else{
                if($phase54Result.utf8Bom -ne $false -or $phase54Result.legacyJsonParsed -ne $true){throw 'Encoding regression'}
            }
            $phase54Cases+=@{name=$phase54Mode;status='PASS'}
        } finally {
            if($phase54Process){$phase54Process.Dispose()}
        }
    }
    @{check='phase54_input_transport_fixtures';status='PASS';legacyBomFailureReproduced=$true;realAuthRequests=0;cases=$phase54Cases} | ConvertTo-Json -Compress -Depth 4
} catch {
    @{check='phase54_input_transport_fixtures';status='FAIL';stage=$phase54Stage;line=$_.InvocationInfo.ScriptLineNumber;exceptionType=$_.Exception.GetType().Name;realAuthRequests=0;sensitiveDetailsSuppressed=$true;utf8Bom=[bool]$phase54Result.utf8Bom;legacyJsonParsed=[bool]$phase54Result.legacyJsonParsed;strictDecoderRoundTrip=[bool]$phase54Result.strictDecoderRoundTrip;fixtureCredentialsCleared=($phase54Credentials.Count -eq 0)} | ConvertTo-Json -Compress
    exit 1
} finally {
    [Console]::InputEncoding=$phase54OriginalEncoding
}
