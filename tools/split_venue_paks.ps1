# Moves the optional venue chunks (pakchunk101-103) out of a staged build and writes the download catalog.
# Run after "BuildCookRun -cook -stage -pak" and before "-package", so the base build ships only the classic café.
# Example: tools/split_venue_paks.ps1 -Platform Windows
#          tools/split_venue_paks.ps1 -Platform Android_ASTC
# Output: Saved/VenuePaks/<Platform>/{venues.json, pakchunk1xx-*.pak/.utoc/.ucas}; upload that folder to <ContentBaseUrl>/<Platform>/.
param(
    [Parameter(Mandatory)][string]$Platform,
    [string]$StagedPaks,
    [string]$OutDir
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if(-not $StagedPaks){
    $staged=Join-Path $root ("Saved\StagedBuilds\"+$(if($Platform -eq 'Windows'){'Windows'}else{$Platform}))
    $StagedPaks=Get-ChildItem -LiteralPath $staged -Recurse -Directory -Filter Paks | Select-Object -First 1 -ExpandProperty FullName
}
if(-not $StagedPaks -or -not (Test-Path -LiteralPath $StagedPaks)){throw "No staged Paks folder for $Platform. Stage first."}
if(-not $OutDir){$OutDir=Join-Path $root "Saved\VenuePaks\$Platform"}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$version=(Select-String -LiteralPath (Join-Path $root 'Config\DefaultGame.ini') -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
$venues=[ordered]@{'101'='Atelye';'102'='GolSahili';'103'='NarHeyeti'}
$catalog=@()
foreach($chunk in $venues.Keys){
    $files=@(Get-ChildItem -LiteralPath $StagedPaks -File | Where-Object { $_.Name -like "pakchunk$chunk-*" })
    $files+=@(Get-ChildItem -LiteralPath $OutDir -File -ErrorAction SilentlyContinue | Where-Object { $_.Name -like "pakchunk$chunk-*" -and -not (Test-Path -LiteralPath (Join-Path $StagedPaks $_.Name)) })
    $entries=@()
    foreach($file in ($files | Sort-Object Name -Unique)){
        $target=Join-Path $OutDir $file.Name
        if($file.DirectoryName -ne (Resolve-Path $OutDir).Path){ Move-Item -LiteralPath $file.FullName -Destination $target -Force }
        $item=Get-Item -LiteralPath $target
        $entries+=[ordered]@{
            name=$item.Name
            size=$item.Length
            sha1=(Get-FileHash -LiteralPath $target -Algorithm SHA1).Hash.ToLower()
            sha256=(Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToLowerInvariant()
        }
    }
    if(-not ($entries | Where-Object { $_.name -like '*.pak' })){Write-Warning "No pak for chunk $chunk ($($venues[$chunk]))";continue}
    $catalog+=[ordered]@{id=$venues[$chunk];chunk=[int]$chunk;files=$entries}
}
$json=[ordered]@{build=$version;venues=$catalog} | ConvertTo-Json -Depth 6
[IO.File]::WriteAllText((Join-Path $OutDir 'venues.json'),$json,(New-Object Text.UTF8Encoding $false))
$left=@(Get-ChildItem -LiteralPath $StagedPaks -File | Where-Object { $_.Name -match '^pakchunk(\d+)' -and [int]$Matches[1] -ne 0 })
[ordered]@{
    platform=$Platform; build=$version; out=$OutDir
    venues=($catalog | ForEach-Object { "{0}: {1:N1} MB" -f $_.id, ((($_.files | ForEach-Object { $_.size }) | Measure-Object -Sum).Sum/1MB) })
    baseFilesLeft=(Get-ChildItem -LiteralPath $StagedPaks -File | Select-Object -ExpandProperty Name)
    nonBaseChunksStillStaged=($left | Select-Object -ExpandProperty Name)
} | ConvertTo-Json -Depth 4
