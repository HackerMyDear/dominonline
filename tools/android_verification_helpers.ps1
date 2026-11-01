function ConvertTo-AndroidProcessArguments {
    param([string[]]$Values)
    return (($Values|ForEach-Object {'"'+([regex]::Replace([regex]::Replace($_,'(\\*)"','$1$1\"'),'(\\+)$','$1$1'))+'"'}) -join ' ')
}
function Invoke-AndroidTool {
    param([string]$File,[string[]]$ToolArgs,[int]$Timeout=120000)
    $p=New-Object Diagnostics.Process
    try{
        $s=New-Object Diagnostics.ProcessStartInfo
        $s.FileName=$File;$s.Arguments=ConvertTo-AndroidProcessArguments $ToolArgs
        $s.UseShellExecute=$false;$s.CreateNoWindow=$true;$s.RedirectStandardOutput=$true;$s.RedirectStandardError=$true
        $p.StartInfo=$s;[void]$p.Start();$out=$p.StandardOutput.ReadToEndAsync();$err=$p.StandardError.ReadToEndAsync()
        if(-not $p.WaitForExit($Timeout)){$p.Kill();[void]$p.WaitForExit(5000);throw 'android_tool_timeout'}
        if(-not $out.Wait(5000) -or -not $err.Wait(5000)){throw 'android_tool_output_timeout'}
        $discard=$err.Result;$discard=$null
        return [pscustomobject]@{ExitCode=$p.ExitCode;Text=$out.Result}
    }catch{throw 'android_tool_failed'}finally{try{if(-not $p.HasExited){$p.Kill()}}catch{};$p.Dispose()}
}
function Select-AndroidAuthorizedSerial {
    param([string]$DeviceText,[string]$RequestedSerial)
    $authorized=@($DeviceText -split '\r?\n'|Where-Object {$_ -match '^\S+\s+device(?:\s|$)'}|ForEach-Object {($_ -split '\s+')[0]})
    if($RequestedSerial){if($RequestedSerial -notmatch '^[A-Za-z0-9._:-]{1,128}$' -or $RequestedSerial -cnotin $authorized){throw 'selected_device_unavailable'};return $RequestedSerial}
    if($authorized.Count -ne 1){throw 'connect_one_authorized_device_or_use_serial'}
    return $authorized[0]
}
function ConvertTo-AndroidSafeEvent {
    param([string]$Line)
    if($Line.Length -gt 4096){return $null}
    # Emit fixed event codes only, never any portion of a raw log line. Even a
    # future log format with unlabelled secrets cannot pass through to a file.
    if($Line -match 'Android Development account readiness: staging_worker_pin=([01]) staging_provider_pin=([01]) oauth_redirect_pin=([01]) password_policy_valid=([01])\s*$'){
        return 'ACCOUNT_PINS_'+$Matches[1]+$Matches[2]+$Matches[3]+$Matches[4]
    }
    if($Line -match 'DominonlineAccount: provider_initialized configured=([01]) transport=([01]) session_store=([01]) oauth_store=([01]) browser=([01])\s*$'){
        return 'ACCOUNT_PROVIDER_'+$Matches[1]+$Matches[2]+$Matches[3]+$Matches[4]+$Matches[5]
    }
    if($Line -match '(?i)bearer|access.?token|refresh.?token|jwt|password|secret|private.?key|authorization|eyJ[\w-]+\.[\w-]+\.[\w-]+|@'){return $null}
    $map=@{
        'DominonlineGuest: button pressed'='GUEST_PRESSED';'DominonlineGuest: button released'='GUEST_RELEASED';'DominonlineGuest: button clicked'='GUEST_CLICKED'
        'DominonlineGuest: offline entry requested'='GUEST_REQUESTED';'DominonlineGuest: offline entry ready; no account session'='GUEST_READY'
        'DominonlineGuest: offline entry rejected; protected session cleanup failed'='GUEST_STORE_REJECTED'
        'DominonlineGuest: button action rejected; account subsystem unavailable'='GUEST_SUBSYSTEM_UNAVAILABLE'
        'DominonlineGuest: returning to account sign-in'='GUEST_EXIT'
    }
    foreach($text in $map.Keys){if($Line.EndsWith($text,[StringComparison]::Ordinal)){return $map[$text]}}
    if($Line -match '(?i)\bLogHttp\b.*\b(fail|error|timeout|timed out)\b'){return 'HTTP_ERROR_OBSERVED'}
    if($Line -match '(?i)\b(LogWebSockets|LogNet)\b.*\b(fail|error|timeout|closed)\b'){return 'NETWORK_ERROR_OBSERVED'}
    if($Line -match '\bAndroidRuntime\b.*FATAL EXCEPTION'){return 'ANDROID_FATAL_EXCEPTION'}
    return $null
}
function ConvertTo-AndroidObservation {
    param([string]$InputValue)
    switch -CaseSensitive ($InputValue){'P'{return 'PASS'};'F'{return 'FAIL'};default{return 'UNTESTED'}}
}
