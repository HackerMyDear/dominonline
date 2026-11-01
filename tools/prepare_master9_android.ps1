param(
    [string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8',
    [switch]$ExecuteAuthorizedBuild,
    [string]$ArchiveDirectory='',
    [switch]$LimitCompileMemory
)
$ErrorActionPreference='Stop'
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project=Join-Path $projectRoot 'Dominonline.uproject'
$archive=if([string]::IsNullOrWhiteSpace($ArchiveDirectory)){Join-Path $projectRoot 'Saved\Master9\AndroidDevelopment'}else{[IO.Path]::GetFullPath((Join-Path $projectRoot $ArchiveDirectory))}
$uat=Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
$stagingPreflight=Join-Path $projectRoot 'tools\tests\test_master94_android_isolation.ps1'
$buildArgs=@('BuildCookRun',"-project=$project",'-noP4','-platform=Android','-cookflavor=ASTC',
    '-clientconfig=Development','-build','-cook','-stage','-pak','-package','-archive',
    "-archivedirectory=$archive",'-utf8output','-unattended')
if($LimitCompileMemory){$buildArgs+=@('-noxge','-ubtargs=-MaxParallelActions=1 -NoXGE -NoUBA')}
if(!$ExecuteAuthorizedBuild){
    [ordered]@{
        status='BLOCKED'
        reason='Separate explicit APK authorization is required. Preview only; no build/cook/package/sign command was executed.'
        command=$uat
        arguments=$buildArgs
        output=$archive
        identity='com.YourCompany.Dominonline'
        architecture='arm64 only'
        configuration='Development, ASTC, APK, not distribution'
    }|ConvertTo-Json -Depth 3
    return
}
# Only use this switch AFTER the user separately authorizes APK generation.
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Close Unreal before building.'}
if(Test-Path -LiteralPath $archive){throw 'Archive exists; preserve prior artifacts and select a fresh output path in this script.'}
$version=Get-Content -LiteralPath (Join-Path $EngineRoot 'Engine\Build\Build.version') -Raw|ConvertFrom-Json
if($version.MajorVersion -ne 5 -or $version.MinorVersion -ne 8 -or $version.PatchVersion -ne 3){throw 'Re-audit Android compatibility for this engine version.'}
if(-not (Test-Path -LiteralPath $stagingPreflight)){throw 'Android staging isolation preflight is missing.'}
& $stagingPreflight -ProjectRoot $projectRoot
if(-not $?){throw 'Android staging isolation preflight failed.'}
# This host's default TEMP directory rejects Java 21 AF_UNIX selector sockets.
# Override only the socket directory for this process tree. Gradle still uses its
# normal local daemon connection; TLS and Android networking are untouched.
$socketDirectory=Join-Path $env:USERPROFILE '.gradle\dominonline-unix-sockets'
New-Item -ItemType Directory -Force -Path $socketDirectory | Out-Null
if(-not (Test-Path -LiteralPath $socketDirectory -PathType Container)){
    throw 'Private Java socket directory could not be created.'
}
$previousJavaToolOptions=[Environment]::GetEnvironmentVariable('JAVA_TOOL_OPTIONS','Process')
$previousAndroidHome=[Environment]::GetEnvironmentVariable('ANDROID_HOME','Process')
$previousAndroidSdkRoot=[Environment]::GetEnvironmentVariable('ANDROID_SDK_ROOT','Process')
$previousNdkRoot=[Environment]::GetEnvironmentVariable('NDKROOT','Process')
$previousPath=$env:Path
if($previousJavaToolOptions -match '(?i)(^|\s)-Djdk\.net\.unixdomain\.tmpdir='){
    throw 'JAVA_TOOL_OPTIONS already selects a Java Unix-domain socket directory; resolve the conflict before building.'
}
try {
    if((-not $env:ANDROID_HOME -or -not (Test-Path -LiteralPath $env:ANDROID_HOME)) -and (Test-Path -LiteralPath 'D:\Game\Android\Sdk')){
        $env:ANDROID_HOME='D:\Game\Android\Sdk'
        $env:ANDROID_SDK_ROOT='D:\Game\Android\Sdk'
    }
    if((-not $env:NDKROOT -or -not (Test-Path -LiteralPath $env:NDKROOT)) -and $env:ANDROID_HOME){
        $relocatedNdk=Join-Path $env:ANDROID_HOME 'ndk\27.2.12479018'
        if(Test-Path -LiteralPath $relocatedNdk){$env:NDKROOT=$relocatedNdk}
    }
    $socketOption='-Djdk.net.unixdomain.tmpdir="'+$socketDirectory+'"'
    $env:JAVA_TOOL_OPTIONS=if($previousJavaToolOptions){"$previousJavaToolOptions $socketOption"}else{$socketOption}
    # Some shells do not add JAVA_HOME to PATH. Keep this adjustment local to
    # the script and restore the caller's environment after AutomationTool exits.
    if($env:JAVA_HOME){
        $javaBin=Join-Path $env:JAVA_HOME 'bin'
        if((Test-Path -LiteralPath $javaBin) -and -not (($env:Path -split ';') -contains $javaBin)){
            $env:Path="$javaBin;$env:Path"
        }
    }
    & $uat Turnkey -command=VerifySdk -platform=Android "-project=$project" -utf8output -unattended
    if($LASTEXITCODE -ne 0){throw 'Android SDK verification failed.'}
    & $uat @buildArgs
    if($LASTEXITCODE -ne 0){throw "Android Development build failed: $LASTEXITCODE"}
}
finally {
    [Environment]::SetEnvironmentVariable('JAVA_TOOL_OPTIONS',$previousJavaToolOptions,'Process')
    [Environment]::SetEnvironmentVariable('ANDROID_HOME',$previousAndroidHome,'Process')
    [Environment]::SetEnvironmentVariable('ANDROID_SDK_ROOT',$previousAndroidSdkRoot,'Process')
    [Environment]::SetEnvironmentVariable('NDKROOT',$previousNdkRoot,'Process')
    $env:Path=$previousPath
}
