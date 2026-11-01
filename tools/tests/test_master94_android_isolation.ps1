param([string]$ProjectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path)

$ErrorActionPreference = 'Stop'

function Assert-Master94Match {
    param([string]$Text, [string]$Pattern, [string]$Description)
    if ($Text -notmatch $Pattern) {
        throw "MASTER 9.4 Android isolation check failed: $Description"
    }
}

function Read-RequiredText {
    param([string]$RelativePath)
    $path = Join-Path $ProjectRoot $RelativePath
    if (-not (Test-Path -LiteralPath $path)) {
        throw "MASTER 9.4 Android isolation check failed: missing $RelativePath"
    }
    return Get-Content -LiteralPath $path -Raw
}

$androidGame = Read-RequiredText 'Config\Android\AndroidGame.ini'
$androidEngine = Read-RequiredText 'Config\Android\AndroidEngine.ini'
$endpoint = Read-RequiredText 'Source\Dominonline\DominoOnlineEndpoint.cpp'
$accountServices = Read-RequiredText 'Source\Dominonline\DominonlineAccountServices.cpp'
$androidStore = Read-RequiredText 'Source\Dominonline\DominonlineAccount_Android.xml'
$transport = Read-RequiredText 'Source\Dominonline\DominoOnlineTransport.cpp'
$endpointTests = Read-RequiredText 'Source\Dominonline\DominoMaster9Test.cpp'

# Parse the UPL source too, so malformed XML cannot silently remove the Java bridge.
[xml]$androidStoreXml = $androidStore

Assert-Master94Match $androidGame '(?m)^\s*Environment\s*=\s*Staging\s*$' 'Android Development must explicitly request staging.'
Assert-Master94Match $androidGame '(?m)^\s*BaseUrl\s*=\s*https://dominonline-multiplayer-staging\.poslandika\.workers\.dev\s*$' 'Android Development must use the reviewed staging Worker origin.'
Assert-Master94Match $androidGame '(?m)^\s*ForDistribution\s*=\s*False\s*$' 'The authorized target is Development, not a distribution build.'
Assert-Master94Match $androidEngine '(?m)^\s*bBuildForArm64\s*=\s*True\s*$' 'ARM64 must remain enabled.'
Assert-Master94Match $androidEngine '(?m)^\s*bBuildForX8664\s*=\s*False\s*$' 'x86_64 must remain disabled for this target.'
Assert-Master94Match $androidEngine '(?m)^\s*TargetSDKVersion\s*=\s*36\s*$' 'Android SDK 36 must remain selected.'
Assert-Master94Match $androidEngine 'android\.permission\.INTERNET' 'Network permission is required for HTTPS/WSS.'
Assert-Master94Match $androidEngine 'android\.permission\.ACCESS_NETWORK_STATE' 'Network-state permission is required for reconnect behavior.'
Assert-Master94Match $androidEngine '(?m)^\s*bUseDisplayCutout\s*=\s*True\s*$' 'Cutout safe-area support must remain enabled.'

Assert-Master94Match $endpoint '#if UE_BUILD_DEVELOPMENT && \(PLATFORM_WINDOWS \|\| PLATFORM_ANDROID\)' 'Only Windows/Android Development may accept the compiled staging endpoint.'
Assert-Master94Match $accountServices '#if UE_BUILD_DEVELOPMENT && PLATFORM_ANDROID' 'Android Development must be staging-only and fail closed.'
Assert-Master94Match $accountServices 'Settings->SupabaseUrl = DominoOnlineEndpoint::CompiledStagingSupabaseUrl;' 'Staging must use the compiled staging Supabase project.'
Assert-Master94Match $accountServices 'Settings->PublishableKey = DominoOnlineEndpoint::CompiledStagingSupabasePublishableKey;' 'Staging must use its compiled publishable key.'
Assert-Master94Match $accountServices 'DominoOnlineEndpoint::HasExactStagingProvider\(SupabaseUrl,PublishableKey\)' 'Staging provider verification must reject a production pairing.'
Assert-Master94Match $accountServices 'AndroidThunkJava_DominonlineLoadStagingSession' 'Android staging must use a dedicated encrypted session bridge.'
Assert-Master94Match $accountServices 'AndroidThunkJava_DominonlineLoadStagingOAuthFlow' 'Android staging must use a dedicated encrypted OAuth bridge.'
Assert-Master94Match $androidStore 'public boolean AndroidThunkJava_DominonlineClearStagingSession\(\)' 'Offline guest entry must be able to clear the isolated staging session.'
Assert-Master94Match $androidStore 'DominonlineStagingAccount' 'Android staging session preferences must be isolated.'
Assert-Master94Match $androidStore 'DominonlineStagingGoogleOAuth' 'Android staging OAuth preferences must be isolated.'
Assert-Master94Match $androidStore 'DominonlineStagingAccountSessionV1' 'Android staging session key alias must be isolated.'
Assert-Master94Match $androidStore 'DominonlineStagingOAuthFlowV1' 'Android staging OAuth key alias must be isolated.'
Assert-Master94Match $transport 'IsSafeBaseUrl\(Value\)&&DominoOnlineEndpoint::IsAllowedByCurrentBuild\(Value\)' 'Transport must reject unpinned endpoints.'
Assert-Master94Match $transport '(?s)#if UE_BUILD_DEVELOPMENT && PLATFORM_ANDROID\s+//[^\r\n]*\r?\n\s*//[^\r\n]*\r?\n\s*Value=DominoOnlineEndpoint::CompiledStagingBaseUrl;' 'Android Development transport must use the compiled staging origin.'
Assert-Master94Match $endpointTests 'Staging Worker cannot pair with the production Supabase project' 'Endpoint regression coverage must reject production provider fallback.'

[ordered]@{
    status = 'PASS'
    checks = 25
    endpoint = 'https://dominonline-multiplayer-staging.poslandika.workers.dev'
    provider = 'hlqwjmijgnodkrzsabpm'
    storage = 'separate AndroidKeyStore aliases and SharedPreferences namespaces'
} | ConvertTo-Json
