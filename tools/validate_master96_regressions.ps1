param(
    [string]$Editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
)

$ErrorActionPreference = 'Stop'

if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
    throw 'Run Unreal workflows sequentially.'
}

$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot = Join-Path $projectRoot ('Saved\Master9_6\Regression-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot | Out-Null

$tests = @(
    'Dominonline.Master9_6.Unit.PublicRoundPrivacy',
    'Dominonline.Transport.ProtocolValidation',
    'Dominonline.Transport.MatchViewAndActionLifecycle',
    'Dominonline.Transport.LocalMockProtocolFlow',
    'Dominonline.Master6.Unit.SocketDiagnostics',
    'Dominonline.Master8.Unit.WorkerPresentation',
    'Dominonline.Master8.Unit.ResolvedHandAndInitial13',
    'Dominonline.Master8.Unit.SameCountDealBarrier',
    'Dominonline.Master8.Unit.ExtendedTargetSnapshots',
    'Dominonline.PremiumMenu2.Navigation',
    'Dominonline.PremiumMenu2.Responsive',
    'Dominonline.MainMenu',
    'Dominonline.Account.Unit.OfflineGuest',
    'Dominonline.Account.Visual.OfflineGuestNavigation',
    'Dominonline.MobileUsability.SeatAuthority',
    'Dominonline.Master9.Unit.EndpointIsolation',
    'Dominonline.Master95.Unit.AndroidStagingAccountConfiguration',
    'Dominonline.CafeV2.TablePlacementPreview',
    'Dominonline.CafeV2.TablePlacementTouch',
    'Dominonline.DominoVsComputer'
)

$tests | Set-Content -LiteralPath (Join-Path $runRoot 'tests.txt')
$selection = ($tests | ForEach-Object { '^' + $_ + '$' }) -join '+'

& $Editor (Join-Path $projectRoot 'Dominonline.uproject') -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -DominoNetworkFixture -Phase9Matches=25 "-ExecCmds=Automation RunTests $selection" '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$runRoot" ("-abslog=" + (Join-Path $runRoot 'unreal.log'))

if ($LASTEXITCODE -ne 0) {
    throw "Unreal test process exit: $LASTEXITCODE"
}

$result = Get-Content -LiteralPath (Join-Path $runRoot 'index.json') -Raw | ConvertFrom-Json
$passed = [int]$result.succeeded + [int]$result.succeededWithWarnings
if ($result.failed -ne 0 -or $passed -ne @($tests).Count) {
    throw 'Regression acceptance failed; inspect index.json.'
}

[ordered]@{
    status = 'PASS'
    succeeded = $passed
    succeededWithWarnings = $result.succeededWithWarnings
    failed = $result.failed
    evidence = $runRoot
} | ConvertTo-Json
