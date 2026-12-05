# Converts every character FBX that has a skin image into a coloured preview GLB (tools/asset-gallery/cache).
$ErrorActionPreference = 'Continue'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$blender = 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe'
$items = Get-Content (Join-Path $PSScriptRoot 'manifest.json') -Raw | ConvertFrom-Json
$todo = @($items | Where-Object { $_.skin })
$i = 0
foreach ($m in $todo) {
    $i++
    $out = Join-Path $PSScriptRoot ('cache\' + ($m.path -replace '[\/:]', '_') + '.glb')
    if (Test-Path $out) { continue }
    & $blender -b --factory-startup --python (Join-Path $PSScriptRoot 'fbx_to_preview_glb.py') -- (Join-Path $root $m.path) $out (Join-Path $root $m.skin) 2>&1 | Select-String 'PREVIEW_OK' | ForEach-Object { "[$i/$($todo.Count)] $($m.path)" }
}
& node (Join-Path $PSScriptRoot 'build_manifest.cjs')
& python -I (Join-Path $PSScriptRoot 'find_used.py')
