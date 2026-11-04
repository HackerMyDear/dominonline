# Signs a beta AAB with the Google Play upload key.
# jarsigner asks for the password itself; it is never passed on the command line or written to a file.
param(
    [string]$Bundle,
    [string]$KeyStore='D:\Keys\dominonline-upload.jks',
    [string]$Alias='dominonline-upload'
)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path

if(-not $Bundle){
    $Bundle=Get-ChildItem -LiteralPath (Join-Path $root 'Saved\Beta') -Filter '*.aab' -File -Recurse |
        Where-Object { $_.Name -notlike '*-upload-signed.aab' } |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if(-not $Bundle -or -not (Test-Path -LiteralPath $Bundle)){ throw 'AAB tapılmadı. Əvvəlcə tools/package_android_beta.ps1 -Execute işlət.' }
if(-not (Test-Path -LiteralPath $KeyStore)){ throw "Keystore tapılmadı: $KeyStore" }
$bin=Join-Path $env:JAVA_HOME 'bin'
$jarsigner=Join-Path $bin 'jarsigner.exe'
$keytool=Join-Path $bin 'keytool.exe'
if(-not (Test-Path -LiteralPath $jarsigner)){ throw 'jarsigner.exe JAVA_HOME altında tapılmadı.' }

$signed=[IO.Path]::ChangeExtension($Bundle,$null).TrimEnd('.')+'-upload-signed.aab'
Copy-Item -LiteralPath $Bundle -Destination $signed -Force

# Drop the throwaway build signature so the bundle carries exactly one signer: the upload key.
$zip=[IO.Compression.ZipFile]::Open($signed,'Update')
try{
    $old=@($zip.Entries | Where-Object { $_.FullName -match '^META-INF/([^/]+\.(SF|RSA|DSA|EC)|MANIFEST\.MF)$' })
    foreach($e in $old){ $e.Delete() }
}finally{ $zip.Dispose() }
Write-Host "Köhnə imza silindi ($($old.Count) fayl)."

Write-Host ''
Write-Host 'jarsigner indi keystore parolunu soruşacaq (yazarkən görünmür).' -ForegroundColor Yellow
# Native tools write warnings to stderr; check exit codes instead of stopping on them.
$ErrorActionPreference='Continue'
& $jarsigner -keystore $KeyStore -sigalg SHA256withRSA -digestalg SHA-256 $signed $Alias
if($LASTEXITCODE -ne 0){ Remove-Item -LiteralPath $signed -Force; throw 'İmzalama alınmadı (parol səhv ola bilər).' }

& $jarsigner -verify $signed | Out-Null
if($LASTEXITCODE -ne 0){ throw 'İmza yoxlaması alınmadı.' }
$cert=& $keytool -printcert -jarfile $signed
$owner=($cert | Select-String -Pattern '^\s*Owner:' | Select-Object -First 1).Line.Trim()
$sha=($cert | Select-String -Pattern 'SHA256:' | Select-Object -First 1).Line.Trim()

Write-Host ''
Write-Host "Hazırdır: $signed" -ForegroundColor Green
Write-Host "Ölçü: $([math]::Round((Get-Item -LiteralPath $signed).Length/1MB,1)) MB"
Write-Host $owner
Write-Host $sha
Write-Host 'Bu faylı Play Console-da daxili / qapalı testə yüklə.'
