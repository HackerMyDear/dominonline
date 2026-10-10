param(
 [Parameter(Mandatory=$true)][string]$SourceEngine,
 [Parameter(Mandatory=$true)][string]$ArtifactDirectory
)
$ErrorActionPreference='Stop'
$projectRoot=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$engineRoot=(Resolve-Path -LiteralPath $SourceEngine).Path
$version=Get-Content -LiteralPath (Join-Path $engineRoot 'Engine/Build/Build.version') -Raw|ConvertFrom-Json
if($version.MajorVersion -ne 5 -or $version.MinorVersion -ne 8 -or $version.PatchVersion -ne 3){throw 'Exactly UE 5.8.3 is required'}
if(Test-Path -LiteralPath (Join-Path $engineRoot 'Engine/Build/InstalledBuild.txt')){throw 'Supply the matching source checkout; Launcher/installed distributions are not accepted by this workflow'}
foreach($required in @('Setup.bat','GenerateProjectFiles.bat','Engine/Build/BatchFiles/Build.bat','Engine/Build/BatchFiles/RunUAT.bat','Engine/Binaries/Win64/UnrealEditor-Cmd.exe')){
 if(-not(Test-Path -LiteralPath (Join-Path $engineRoot $required))){throw "Source engine is not ready: missing $required"}
}
$artifactRoot=[IO.Path]::GetFullPath($ArtifactDirectory)
if($artifactRoot -eq $projectRoot -or $artifactRoot.StartsWith($projectRoot+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){
 if(-not $artifactRoot.StartsWith((Join-Path $projectRoot 'Saved')+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'An artifact inside the repository must be under ignored Saved/'}
}
if(Test-Path -LiteralPath $artifactRoot){if(Get-ChildItem -LiteralPath $artifactRoot -Force|Select-Object -First 1){throw 'Use a new empty artifact directory; existing artifacts are never overwritten'}}
$uproject=Join-Path $projectRoot 'Dominonline.uproject'
& (Join-Path $engineRoot 'Engine/Build/BatchFiles/Build.bat') DominonlineServer Win64 Development "-Project=$uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=2
if($LASTEXITCODE -ne 0){throw 'Dedicated Server target build failed'}
if(-not(Test-Path -LiteralPath (Join-Path $projectRoot 'Binaries/Win64/DominonlineServer.exe'))){throw 'Server target did not produce DominonlineServer.exe'}
& (Join-Path $engineRoot 'Engine/Build/BatchFiles/RunUAT.bat') BuildCookRun "-project=$uproject" -noP4 -utf8output -unattended -build -cook -stage -pak -prereqs -archive -server -noclient -serverplatform=Win64 -serverconfig=Development -target=DominonlineServer '-map=/Game/Maps/CafeGameplay_V2' "-archivedirectory=$artifactRoot"
if($LASTEXITCODE -ne 0){throw 'Dedicated cook/stage/archive failed'}
& python (Join-Path $PSScriptRoot 'verify_server_artifact.py') $artifactRoot --engine-root $engineRoot
if($LASTEXITCODE -ne 0){throw 'Artifact contract verification failed'}
