param([string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe')
$ErrorActionPreference='Stop'
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal workflows sequentially.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot=Join-Path $projectRoot ('Saved\Master9\Regression-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot | Out-Null
$tests=@(Get-Content -LiteralPath (Join-Path $projectRoot 'Saved\Master6\RegressionTests.txt'))+@(
 'Dominonline.Master7.Reconnect.OwnershipSecurity',
 'Dominonline.Master7.Reconnect.SnapshotIntegrityPrivacy',
 'Dominonline.Master7.Reconnect.ClientProofBinding',
 'Dominonline.Master8.Unit.WorkerPresentation',
 'Dominonline.Master8.Unit.RemoteDeadlinePrecision',
 'Dominonline.Master8.Unit.ResolvedHandAndInitial13',
 'Dominonline.Master8.Unit.SameCountDealBarrier',
 'Dominonline.Master8.Unit.ExtendedTargetSnapshots',
 'Dominonline.Master9.Unit.EndpointIsolation'
)
$tests=$tests|Where-Object {![string]::IsNullOrWhiteSpace($_)}|Select-Object -Unique
$tests|Set-Content -LiteralPath (Join-Path $runRoot 'tests.txt')
$selection=($tests|ForEach-Object {'^'+$_+'$'})-join '+'
& $Editor (Join-Path $projectRoot 'Dominonline.uproject') -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -DominoNetworkFixture -Phase9Matches=25 "-ExecCmds=Automation RunTests $selection" '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$runRoot" "-abslog=$runRoot\unreal.log"
if($LASTEXITCODE -ne 0){throw "Unreal test process exit: $LASTEXITCODE"}
$result=Get-Content -LiteralPath (Join-Path $runRoot 'index.json') -Raw|ConvertFrom-Json
if($result.failed -ne 0 -or $result.succeeded -ne @($tests).Count){throw 'Regression acceptance failed; inspect index.json.'}
[ordered]@{status='PASS';succeeded=$result.succeeded;failed=$result.failed;evidence=$runRoot}|ConvertTo-Json
