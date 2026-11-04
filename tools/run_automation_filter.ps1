# Runs one Unreal automation filter headless and prints the pass/fail summary.
# Example: tools/run_automation_filter.ps1 -Filter 'Dominonline.MatchOptions+StartsWith:Dominonline.Stats' -Name Features
param(
    [Parameter(Mandatory)][string]$Filter,
    [string]$Name='Filter',
    [switch]$Rendered,
    [string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
)
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal workflows sequentially.'}
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$out=Join-Path $root ('Saved\Automation\'+$Name)
New-Item -ItemType Directory -Path $out -Force | Out-Null
$report=Join-Path $out 'Report'
$mode=if($Rendered){'-game -d3d11 -RenderOffscreen -ResX=1280 -ResY=720'}else{'-game -nullrhi'}
$common='-unattended -nosound -nop4 -nosplash -NoAutoSave -DominoNetworkFixture'
$argsText='"{0}\Dominonline.uproject" {1} {2} -ExecCmds="Automation RunTests {3}" -TestExit="Automation Test Queue Empty" -ReportExportPath="{4}" -abslog="{5}\unreal.log"' -f $root,$mode,$common,$Filter,$report,$out
$process=Start-Process -FilePath $Editor -ArgumentList $argsText -WorkingDirectory $root -WindowStyle Hidden -PassThru
try{
    while(-not $process.WaitForExit(1000)){
        if(([DateTime]::Now-$process.StartTime).TotalMinutes -gt 20){Stop-Process -InputObject $process -Force;throw "Timed out: $out"}
    }
    $result=Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    foreach($test in $result.tests){
        if($test.state -ne 'Success'){
            "FAIL $($test.fullTestPath)"
            foreach($entry in $test.entries){ if($entry.event.type -eq 'Error'){ "   $($entry.event.message)" } }
        }
    }
    [ordered]@{name=$Name;succeeded=[int]$result.succeeded+[int]$result.succeededWithWarnings;failed=[int]$result.failed;notRun=[int]$result.notRun;report=$report} | ConvertTo-Json
}finally{$process.Dispose()}
