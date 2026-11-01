# Internal pipe transport. No prompts, logging, Auth calls or credential storage.
function Start-PilotLoginChild {
    param([System.Diagnostics.Process]$Process)
    $phase54SavedEncoding=[Console]::InputEncoding
    $phase54ChangedEncoding=$false
    $phase54Utf8=New-Object System.Text.UTF8Encoding($false,$true)
    try {
        if($Process.StartInfo.PSObject.Properties['StandardInputEncoding']){
            $Process.StartInfo.StandardInputEncoding=$phase54Utf8
        }else{
            # .NET Framework has no StandardInputEncoding property. Process.Start
            # creates an AutoFlush writer and can emit its preamble immediately,
            # before the first credential is written. Set encoding BEFORE Start.
            [Console]::InputEncoding=$phase54Utf8
            $phase54ChangedEncoding=$true
        }
        [void]$Process.Start()
    } finally {
        if($phase54ChangedEncoding){[Console]::InputEncoding=$phase54SavedEncoding}
    }
}

function Send-PilotLoginInput {
    param(
        [System.Diagnostics.Process]$Process,
        [System.Collections.IDictionary]$Credentials
    )
    $phase54Bytes=$null
    $phase54Json=$null
    $phase54Stream=$null
    try {
        $phase54Json=$Credentials | ConvertTo-Json -Compress
        $phase54Encoding=New-Object System.Text.UTF8Encoding($false,$true)
        $phase54Bytes=$phase54Encoding.GetBytes($phase54Json)
        # Start-PilotLoginChild must run first to prevent an eager writer BOM.
        # Bytes are independent of the restored console's code page. Do not
        # flush/close the original writer afterwards.
        $phase54Stream=$Process.StandardInput.BaseStream
        $phase54Stream.Write($phase54Bytes,0,$phase54Bytes.Length)
        $phase54Stream.Flush()
    } finally {
        if($phase54Bytes){[Array]::Clear($phase54Bytes,0,$phase54Bytes.Length)}
        $phase54Json=$null
        $Credentials.Clear()
        if($phase54Stream){$phase54Stream.Close()}
    }
}
