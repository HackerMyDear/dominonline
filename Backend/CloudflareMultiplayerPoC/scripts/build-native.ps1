$ErrorActionPreference = 'Stop'
$pocRoot = Split-Path $PSScriptRoot -Parent
$repoRoot = (Resolve-Path (Join-Path $pocRoot '../..')).Path
$nativeRoot = Join-Path $pocRoot 'test/native'
$outputRoot = $env:DOMINONLINE_NATIVE_TEST_OUTPUT
if ([string]::IsNullOrWhiteSpace($outputRoot)) {
    $outputRoot = Join-Path $pocRoot '.verification/native'
} elseif (Test-Path -LiteralPath $outputRoot) {
    throw 'Refusing to overwrite DOMINONLINE_NATIVE_TEST_OUTPUT'
} else {
    New-Item -ItemType Directory -Path $outputRoot | Out-Null
}
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null
@('DominoTile.generated.h','DominoSet.generated.h','DominoHandRules.generated.h') | ForEach-Object { Set-Content -LiteralPath (Join-Path $outputRoot $_) -Value '// Empty test-only UHT shim' }
$vsWhere = 'C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe'
$vsRoot = & $vsWhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsRoot) { throw 'MSVC C++ toolchain is required for native differential tests' }
$units = @('Board','TurnState','Dealer','StartRule','HandStartRules','FirstResponseRules','TurnTimerRules','AutoMoveRules','AutoPassRules','ImmediateLockRules','NormalHandRules','LockRules','TieCarryState','HandOutcomeRules','SetScoreState','SetResultRules','MatchState','Initial13PointRule')
$argsText = @('/nologo','/std:c++17','/EHsc',('/I"'+$nativeRoot+'"'),('/I"'+$outputRoot+'"'),('/I"'+(Join-Path $repoRoot 'Source/Dominonline')+'"'),('/Fe:"'+(Join-Path $outputRoot 'rules-runner.exe')+'"'),('"'+(Join-Path $nativeRoot 'runner.cpp')+'"'))
$argsText += $units | ForEach-Object { '"'+(Join-Path $repoRoot "Source/Dominonline/Domino$_.cpp")+'"' }
Set-Content -LiteralPath (Join-Path $outputRoot 'compile.rsp') -Value $argsText
$buildText = '@echo off' + "`r`n" + 'call "'+(Join-Path $vsRoot 'VC/Auxiliary/Build/vcvars64.bat')+'" >nul' + "`r`n" + 'cd /d "'+$outputRoot+'"' + "`r`n" + 'cl @"'+(Join-Path $outputRoot 'compile.rsp')+'"'
Set-Content -LiteralPath (Join-Path $outputRoot 'build.cmd') -Value $buildText
& cmd.exe /d /c (Join-Path $outputRoot 'build.cmd')
if ($LASTEXITCODE -ne 0) { throw "Native compiler failed: $LASTEXITCODE" }
