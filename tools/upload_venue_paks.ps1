# Uploads split venue paks (tools/split_venue_paks.ps1 output) to Cloudflare R2. Plan: VENUE_R2_PLAN.md.
# Dry run by default: prints what it would do. Uploads only with -Execute.
# Example: tools/upload_venue_paks.ps1 -Platform Android_ASTC
#          tools/upload_venue_paks.ps1 -Platform Android_ASTC -Execute -PublicBaseUrl https://cdn.example.com
param(
    [Parameter(Mandatory)][string]$Platform,
    [string]$Bucket='dominonline-venues',
    [string]$SourceDir,
    [string]$PublicBaseUrl='https://dominonline-secure-pilot.poslandika.workers.dev',   # verify after upload (variant B: pilot Worker)
    [switch]$Execute
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if(-not $SourceDir){$SourceDir=Join-Path $root "Saved\VenuePaks\$Platform"}
$catalogPath=Join-Path $SourceDir 'venues.json'
if(-not (Test-Path -LiteralPath $catalogPath)){throw "No venues.json in $SourceDir. Run tools/split_venue_paks.ps1 -Platform $Platform first."}

# 1. Verify everything locally before touching R2.
$version=(Select-String -LiteralPath (Join-Path $root 'Config\DefaultGame.ini') -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
$catalog=Get-Content -LiteralPath $catalogPath -Raw | ConvertFrom-Json
if($catalog.build -ne $version){throw "venues.json build '$($catalog.build)' != ProjectVersion '$version'. Re-cook and re-split."}
$uploads=@()
foreach($venue in $catalog.venues){
    if(-not $venue.id){throw 'Catalog entry without id.'}
    foreach($file in $venue.files){
        $path=Join-Path $SourceDir $file.name
        if(-not (Test-Path -LiteralPath $path)){throw "Missing $($file.name)"}
        $item=Get-Item -LiteralPath $path
        if($item.Length -ne [int64]$file.size){throw "Size mismatch $($file.name)"}
        if((Get-FileHash -LiteralPath $path -Algorithm SHA1).Hash.ToLower() -ne $file.sha1){throw "SHA-1 mismatch $($file.name)"}
        if($file.sha256 -isnot [string] -or $file.sha256 -cnotmatch '\A[0-9a-f]{64}\z'){
            throw "Missing or invalid lowercase sha256 for $($file.name). Re-run tools/split_venue_paks.ps1."
        }
        if((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() -cne $file.sha256){throw "SHA-256 mismatch $($file.name)"}
        $uploads+=[pscustomobject]@{Path=$path;Name=$file.name;Size=$item.Length;Venue=$venue.id}
    }
}
$prefix="venues/$version/$Platform"
$immutable='public, max-age=31536000, immutable'

# 2. Paks first, catalog last: when the catalog becomes visible every file it lists is already there.
$plan=@($uploads | ForEach-Object { [pscustomobject]@{Key="$prefix/$($_.Name)";File=$_.Path;Type='application/octet-stream';Cache=$immutable;Size=$_.Size} })
$plan+=[pscustomobject]@{Key="$prefix/venues.json";File=$catalogPath;Type='application/json';Cache='public, max-age=300';Size=(Get-Item $catalogPath).Length}
$plan | ForEach-Object { "{0,-70} {1,10:N0} bytes" -f "$Bucket/$($_.Key)", $_.Size }
"Total: {0:N1} MB in {1} objects. ContentBaseUrl for the game: <host>/venues/{2}" -f (($plan | Measure-Object Size -Sum).Sum/1MB), $plan.Count, $version
if(-not $Execute){"Dry run only. Re-run with -Execute to upload.";return}

Push-Location (Join-Path $root 'Backend\CloudflareMultiplayerPoC')
try{
    foreach($p in $plan){
        & npx wrangler r2 object put "$Bucket/$($p.Key)" --file="$($p.File)" --content-type="$($p.Type)" --cache-control="$($p.Cache)" --remote
        if($LASTEXITCODE -ne 0){throw "Upload failed: $($p.Key)"}
    }
}finally{Pop-Location}

# 3. Verify over public HTTPS when the host is known.
if($PublicBaseUrl){
    $base="$($PublicBaseUrl.TrimEnd('/'))/$prefix"
    foreach($p in $plan){
        $r=Invoke-WebRequest -Uri "$base/$(Split-Path $p.Key -Leaf)" -Method Head -UseBasicParsing
        if([int64]$r.Headers['Content-Length'] -ne $p.Size){throw "Public size mismatch: $($p.Key)"}
    }
    "Verified $($plan.Count) objects at $base"
}
