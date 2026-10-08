# Opens an interactive Unreal window. Credentials belong only in the normal UI.
$ErrorActionPreference='Stop'
$taskProject=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
if($taskProject -ne 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'){throw 'Unexpected checkout.'}
if((Get-Content -LiteralPath (Join-Path $taskProject 'supabase/.temp/project-ref') -Raw).Trim() -ne 'cgrwidizrbruqaturueb'){throw 'Unexpected linked project.'}
$taskOutput=Join-Path $taskProject 'Saved/RealAdminValidation'
[void](New-Item -ItemType Directory -Force -Path $taskOutput)
# Prevent an old UUID/status from authorizing the next observation session.
foreach($taskName in @('ExpectedAdminUuid.txt','InteractiveStatus.json')) {
 $taskFile=Join-Path $taskOutput $taskName
 if(Test-Path -LiteralPath $taskFile){Remove-Item -LiteralPath $taskFile}
}
$taskPreviousOptIn=$env:DOMINONLINE_REAL_ADMIN_VALIDATION
try {
 $env:DOMINONLINE_REAL_ADMIN_VALIDATION='1'
 $taskEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
 $taskArgs=@(('"'+(Join-Path $taskProject 'Dominonline.uproject')+'"'),'-game','-windowed','-ResX=1280','-ResY=720','-NoScreenMessages','-nop4','-nosplash',
  '"-ExecCmds=Automation RunTests Dominonline.Account.Live.InteractiveRealAdmin"',
  ('"-ReportExportPath='+$taskOutput+'/InteractiveReport"'),('"-abslog='+$taskOutput+'/Interactive.log"'))
 # The task explicitly requires user password entry and manual Admin navigation.
 $taskProcess=Start-Process -FilePath $taskEditor -ArgumentList $taskArgs -PassThru
 $taskProcess.Id | Set-Content -LiteralPath (Join-Path $taskOutput 'InteractivePid.txt')
 Write-Output "Interactive Dominonline validation opened (PID $($taskProcess.Id)). Enter passwords only in the game UI."
}
finally{$env:DOMINONLINE_REAL_ADMIN_VALIDATION=$taskPreviousOptIn}
