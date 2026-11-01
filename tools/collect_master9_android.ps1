param([string]$Serial)
$ErrorActionPreference='Stop'
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$output=Join-Path $projectRoot ('Saved\Master9\HonorDevice-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $output | Out-Null
$adb=(Get-Command adb.exe -ErrorAction Stop).Source
$devices=@(& $adb devices -l)
if($LASTEXITCODE -ne 0){throw 'ADB enumeration failed.'}
$devices|Set-Content -LiteralPath (Join-Path $output 'adb-devices.txt')
$authorized=@($devices|Where-Object {$_ -match '^\S+\s+device(?:\s|$)'})
if(!$Serial -and $authorized.Count -eq 1){$Serial=($authorized[0] -split '\s+')[0]}
if(!$Serial){
    [ordered]@{status='NOT TESTED';reason='No single authorized device. Connect HONOR MAGIC5 PRO by USB, approve debugging on the phone, and select -Serial if necessary.';evidence=$output}|ConvertTo-Json
    return
}
if(!($authorized|Where-Object {($_ -split '\s+')[0] -eq $Serial})){throw 'Selected device is not authorized/online.'}
function Read-Adb([string[]]$DeviceArgs){
    $value=& $adb -s $Serial @DeviceArgs
    if($LASTEXITCODE -ne 0){throw "ADB read failed: $DeviceArgs"}
    return ($value -join "`n").Trim()
}
$metadata=[ordered]@{
    status='NOT TESTED'
    note='Identity and diagnostic capture only; this is not a gameplay or performance result.'
    utc=[DateTime]::UtcNow.ToString('o')
}
foreach($key in @('ro.product.manufacturer','ro.product.model','ro.product.device','ro.product.cpu.abilist',
    'ro.soc.manufacturer','ro.soc.model','ro.build.version.release','ro.build.version.sdk',
    'ro.build.version.security_patch','ro.build.display.id','ro.build.version.emui','ro.build.version.magic')){
    $metadata[$key]=Read-Adb -DeviceArgs @('shell','getprop',$key)
}
$metadata['wm-size']=Read-Adb -DeviceArgs @('shell','wm','size')
$metadata['wm-density']=Read-Adb -DeviceArgs @('shell','wm','density')
$metadata['device-evidence']=$output
$metadata|ConvertTo-Json -Depth 3|Set-Content -LiteralPath (Join-Path $output 'device.json')
foreach($service in @('display','thermalservice','battery')){
    Read-Adb -DeviceArgs @('shell','dumpsys',$service)|Set-Content -LiteralPath (Join-Path $output "$service.txt")
}
$metadata|ConvertTo-Json -Depth 3
# Confirm the MagicOS marketing version manually in Settings > About phone;
# vendor getprop keys may be absent or may expose an internal compatibility version.
