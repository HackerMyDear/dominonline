param([string]$ShippingTargetJson='', [string]$DevelopmentTargetJson='')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$out=Join-Path $root 'Saved\Master10_3\ShippingIsolation'
New-Item -ItemType Directory -Path $out -Force|Out-Null
$descriptor=Get-Content (Join-Path $root 'Plugins\DominoDevQA\DominoDevQA.uplugin') -Raw|ConvertFrom-Json
$project=Get-Content (Join-Path $root 'Dominonline.uproject') -Raw|ConvertFrom-Json
$reference=@($project.Plugins|Where-Object Name -ceq 'DominoDevQA')
if($reference.Count -ne 1 -or ($reference[0].TargetConfigurationAllowList -join ',') -cne 'Development' -or
   ($descriptor.Modules[0].TargetConfigurationAllowList -join ',') -cne 'Development' -or $descriptor.CanContainContent){throw 'dev_module_descriptor_not_strippable'}
$cl='C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\cl.exe'
if(-not(Test-Path -LiteralPath $cl)){throw 'shipping_preprocessor_missing'}
$files=@(Get-ChildItem (Join-Path $root 'Plugins\DominoDevQA\Source\DominoDevQA\Private') -File|Where-Object Extension -cin @('.h','.cpp'))
$results=@()
foreach($file in $files){
    $process=New-Object Diagnostics.Process;$start=New-Object Diagnostics.ProcessStartInfo
    $start.FileName=$cl;$start.Arguments='/nologo /W0 /TP /EP /DCPP=1 /DUE_BUILD_SHIPPING=1 "'+$file.FullName+'"'
    $start.UseShellExecute=$false;$start.CreateNoWindow=$true;$start.RedirectStandardOutput=$true;$start.RedirectStandardError=$true
    $process.StartInfo=$start;[void]$process.Start();$native=$process.StandardOutput.ReadToEndAsync();$diagnostic=$process.StandardError.ReadToEndAsync()
    if(-not $process.WaitForExit(30000)){$process.Kill();throw 'shipping_preprocess_timeout'}
    $body=$native.Result;$discard=$diagnostic.Result;$discard=$null;$code=$process.ExitCode;$process.Dispose()
    $nativeLines=@($body -split "`r?`n"|Where-Object {$_.Trim() -ne '' -and $_.Trim() -cne '#pragma once'})
    if($code -ne 0 -or $nativeLines.Count -ne 0){throw ('shipping_preprocess_not_empty: '+$file.Name)}
    $results+=[ordered]@{file=$file.Name;shippingPreprocessor='PASS';nonemptyNativeLines=0}
}
$moduleText=($files|ForEach-Object {Get-Content -LiteralPath $_.FullName -Raw}) -join "`n"
if($moduleText -match 'UFUNCTION\s*\(\s*(Server|Client|NetMulticast|Exec)\b|SendRewardRequest|SendInventoryRequest|SendTournamentRequest|SendGiftRequest'){throw 'dev_panel_network_mutation_surface'}
$evidence=[ordered]@{status='PASS';nativeShippingPreprocessor=$results;moduleHasContent=$false;rpcOrEconomyApi='ABSENT';descriptorConfigurations=@('Development');shippingTargetGraph='UNTESTED';developmentTargetGraph='UNTESTED'}
if($ShippingTargetJson){
    $j=Get-Content -LiteralPath $ShippingTargetJson -Raw|ConvertFrom-Json
    if($j.Modules.PSObject.Properties.Name -contains 'DominoDevQA'){throw 'shipping_graph_contains_dev_module'}
    if($j.Modules.PSObject.Properties.Count -lt 1){throw 'target_graph_schema_invalid'}
    $evidence.shippingTargetGraph='PASS'
}
if($DevelopmentTargetJson){
    $j=Get-Content -LiteralPath $DevelopmentTargetJson -Raw|ConvertFrom-Json
    if($j.Modules.PSObject.Properties.Name -notcontains 'DominoDevQA'){throw 'development_graph_missing_dev_module'}
    $evidence.developmentTargetGraph='PASS'
}
$evidence|ConvertTo-Json -Depth 8|Set-Content (Join-Path $out 'verification.json') -Encoding utf8
$evidence|ConvertTo-Json -Depth 8
