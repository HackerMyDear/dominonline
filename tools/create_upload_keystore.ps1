# Creates the Google Play upload keystore for Dominonline, interactively.
# keytool itself asks for the password; it is never passed on the command line or written to a file.
param(
    [string]$KeyStore='D:\Keys\dominonline-upload.jks',
    [string]$Alias='dominonline-upload'
)
$ErrorActionPreference='Stop'

$keytool=@(
    (Join-Path "$env:JAVA_HOME" 'bin\keytool.exe'),
    'C:\Program Files\Android\Android Studio1\jbr\bin\keytool.exe',
    'C:\Program Files\Android\Android Studio\jbr\bin\keytool.exe'
) | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -First 1
if(-not $keytool){ throw 'keytool.exe tapılmadı. JAVA_HOME-u yoxla.' }

if(Test-Path -LiteralPath $KeyStore){
    throw "$KeyStore artıq var. Üzərinə yazılmır: köhnə açarı itirməmək üçün başqa ad seç."
}
$dir=Split-Path -Parent $KeyStore
if(-not (Test-Path -LiteralPath $dir)){ New-Item -ItemType Directory -Path $dir | Out-Null }

function Ask([string]$Question,[string]$Default){
    $answer=Read-Host "$Question [$Default]"
    if([string]::IsNullOrWhiteSpace($answer)){ $Default } else { $answer.Trim() }
}
# Commas would break the distinguished name, so they are removed.
function Clean([string]$Value){ $Value -replace '[,=+;"\\<>]','' }

Write-Host ''
Write-Host 'Dominonline upload keystore' -ForegroundColor Yellow
Write-Host 'Boş buraxsan, mötərizədəki dəyər götürülür.'
Write-Host ''
$name =Clean (Ask 'Ad Soyad' 'Senan Ehmedov')
$org  =Clean (Ask 'Təşkilat / studiya' 'Poslandika')
$city =Clean (Ask 'Şəhər' 'Baku')
$country=(Clean (Ask 'Ölkə kodu (2 hərf)' 'AZ')).ToUpper()
if($country -notmatch '^[A-Z]{2}$'){ throw 'Ölkə kodu 2 hərf olmalıdır, məsələn AZ.' }

Write-Host ''
Write-Host 'İndi keytool parolu soruşacaq (ən azı 6 simvol, yazarkən görünmür).' -ForegroundColor Yellow
Write-Host 'Parolu parol menecerində saxla. Heç bir fayla və çata yazma.'
Write-Host ''

& $keytool -genkeypair -v -storetype JKS -keystore $KeyStore -alias $Alias `
    -keyalg RSA -keysize 2048 -validity 10000 `
    -dname "CN=$name, OU=Mobile, O=$org, L=$city, C=$country"
if($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $KeyStore)){ throw 'Keystore yaradılmadı.' }

Write-Host ''
Write-Host "Hazırdır: $KeyStore (alias: $Alias)" -ForegroundColor Green
Write-Host 'Bu faylın ehtiyat nüsxəsini başqa yerdə saxla (flaş kart / şifrəli bulud). Git-ə əlavə etmə.'
