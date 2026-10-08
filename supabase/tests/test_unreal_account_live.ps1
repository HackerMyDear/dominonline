param([switch]$Rendered, [switch]$AllowFixtureSeed, [switch]$RoleProgression, [switch]$PlayerOnly)
$ErrorActionPreference = 'Stop'
$taskProject = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
$taskExpectedProject = 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline'
if ($taskProject -ne $taskExpectedProject) { throw 'Unexpected Unreal checkout.' }
Set-Location -LiteralPath $taskProject
$taskEditor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$taskOutput = Join-Path $taskProject $(if ($PlayerOnly) { 'Saved/RealAdminValidation/Player' } elseif ($RoleProgression) { 'Saved/RoleProgressionValidation/Live' } else { 'Saved/AccountValidation' })
if ($PlayerOnly -and $RoleProgression) { throw 'Player-only regression cannot assign a temporary Admin role.' }
[void](New-Item -ItemType Directory -Force -Path $taskOutput)
$taskTag = [guid]::NewGuid().ToString('N')
$taskEmail = "qa-$taskTag@example.com"
$taskUsername = 'qa_' + $taskTag.Substring(0,16)
$taskSlot = [guid]::NewGuid().ToString()
$taskRandomBytes = New-Object byte[] 24
$taskGenerator = [Security.Cryptography.RandomNumberGenerator]::Create()
$taskGenerator.GetBytes($taskRandomBytes)
$taskPassword = [Convert]::ToBase64String($taskRandomBytes) + 'aA7!'
$taskGenerator.GetBytes($taskRandomBytes)
$taskNewPassword = [Convert]::ToBase64String($taskRandomBytes) + 'bB8!'
[Array]::Clear($taskRandomBytes,0,$taskRandomBytes.Length)
$taskGenerator.Dispose()
$taskFixtureId = $null

function Invoke-TaskSql([string]$Sql) {
    $taskQueryTag = [guid]::NewGuid().ToString('N')
    $taskQueryFile = Join-Path $taskOutput "Query-$taskQueryTag.sql"
    try {
        # SQL never contains a plaintext password. A file preserves JSON quotes
        # and actual newlines across the npx.cmd boundary on Windows.
        [IO.File]::WriteAllText($taskQueryFile,$Sql,(New-Object Text.UTF8Encoding $false))
        $taskRaw = & npx.cmd --yes supabase@2.120.0 db query --linked --file $taskQueryFile -o json 2> (Join-Path $taskOutput "Cli-$taskQueryTag.log")
        if ($LASTEXITCODE -ne 0) { throw "Test fixture database query failed; see Cli-$taskQueryTag.log." }
        return (($taskRaw -join "`n") | ConvertFrom-Json).rows
    }
    finally { if (Test-Path -LiteralPath $taskQueryFile) { Remove-Item -LiteralPath $taskQueryFile } }
}
function Invoke-TaskUnreal([string]$Mode, [bool]$UseRenderer) {
    $taskArgs = @((Join-Path $taskProject 'Dominonline.uproject'), '-unattended', '-nop4', '-nosplash',
        "-ExecCmds=Automation RunTests Dominonline.Account.Live.$Mode", '-TestExit=Automation Test Queue Empty',
        "-ReportExportPath=$taskOutput/$Mode-Report", "-abslog=$taskOutput/$Mode.log")
    if ($UseRenderer) { $taskArgs += @('-game','-windowed','-ResX=1280','-ResY=720','-NoScreenMessages') }
    else { $taskArgs += '-NullRHI' }
    & $taskEditor @taskArgs *> (Join-Path $taskOutput "$Mode-Launcher.log")
    if ($LASTEXITCODE -ne 0) { throw "Unreal $Mode validation failed; see its report." }
    $taskReport = Get-Content -LiteralPath (Join-Path $taskOutput "$Mode-Report/index.json") -Raw | ConvertFrom-Json
    if ($taskReport.failed -gt 0) { throw "Unreal $Mode automation reported a failed test." }
}
try {
    $env:DOMINONLINE_TEST_EMAIL = $taskEmail
    $env:DOMINONLINE_TEST_USERNAME = $taskUsername
    $env:DOMINONLINE_TEST_PASSWORD = $taskPassword
    $env:DOMINONLINE_TEST_NEW_PASSWORD = $taskNewPassword
    $env:DOMINONLINE_TEST_SLOT = $taskSlot
    if ($RoleProgression -or $PlayerOnly) {
        $taskRegistration = @{ auth_status=0; state=0; error_code='outside_this_task' }
        Write-Output 'Role/Player validation uses one isolated fixture; public signup is outside this fixture test.'
    }
    else {
        Invoke-TaskUnreal 'Register' $false
        $taskRegistration = Get-Content -LiteralPath (Join-Path $taskOutput 'Register.json') -Raw | ConvertFrom-Json
        Write-Output "Signup HTTP status: $($taskRegistration.auth_status); state: $($taskRegistration.state); machine code: $($taskRegistration.error_code)"
    }
    $taskRows = @(Invoke-TaskSql "select u.id::text, u.email_confirmed_at is not null as confirmed, p.username, p.level, p.xp, p.coins from auth.users u left join public.profiles p on p.id=u.id where u.email='$taskEmail' and u.raw_user_meta_data->>'username'='$taskUsername'")
    $taskSeeded = $false
    if ($taskRows.Count -eq 0 -and $AllowFixtureSeed) {
        # Reserved domains cannot sign up publicly. Seed exactly this test fixture
        # with a bcrypt hash; never write or send a plaintext password through SQL.
        $taskPython = 'C:\Users\Senan Ehmedov\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
        $taskDependencies = Join-Path $taskOutput 'Dependencies'
        & $taskPython -m pip install --disable-pip-version-check --no-compile --target $taskDependencies bcrypt==4.3.0 *> (Join-Path $taskOutput 'Dependencies.log')
        if ($LASTEXITCODE -ne 0) { throw 'Could not prepare the isolated bcrypt fixture dependency.' }
        $taskOldPythonPath = $env:PYTHONPATH
        try {
            $env:PYTHONPATH = $taskDependencies
            $taskHash = & $taskPython -c "import bcrypt,os; print(bcrypt.hashpw(os.environ['DOMINONLINE_TEST_PASSWORD'].encode(), bcrypt.gensalt(rounds=12)).decode())"
            if ($LASTEXITCODE -ne 0 -or $taskHash -notmatch '^\$2b\$12\$[./A-Za-z0-9]{53}$') { throw 'Fixture hashing failed.' }
        }
        finally { $env:PYTHONPATH = $taskOldPythonPath }
        $taskSeedId = [guid]::NewGuid().ToString()
        $taskSeedSql = @"
with fixture as (
  insert into auth.users (id,instance_id,aud,role,email,encrypted_password,email_confirmed_at,
    confirmation_token,recovery_token,email_change_token_new,email_change,
    raw_app_meta_data,raw_user_meta_data,is_super_admin,created_at,updated_at)
  values ('$taskSeedId','00000000-0000-0000-0000-000000000000','authenticated','authenticated',
    '$taskEmail','$taskHash',now(),'','','','',
    '{"provider":"email","providers":["email"]}'::jsonb,
    '{"username":"$taskUsername","display_name":"Temporary QA"}'::jsonb,false,now(),now())
  returning id,email
)
insert into auth.identities (provider_id,user_id,identity_data,provider,last_sign_in_at,created_at,updated_at)
select id::text,id,jsonb_build_object('sub',id::text,'email',email,'email_verified',true,'phone_verified',false),
  'email',now(),now(),now() from fixture returning user_id;
"@
        $null = Invoke-TaskSql $taskSeedSql
        $taskHash = $null
        $taskSeedSql = $null
        $taskSeeded = $true
        $taskRows = @(Invoke-TaskSql "select u.id::text, u.email_confirmed_at is not null as confirmed, p.username, p.level, p.xp, p.coins from auth.users u left join public.profiles p on p.id=u.id where u.email='$taskEmail' and u.raw_user_meta_data->>'username'='$taskUsername'")
        Write-Output 'Created one confirmed temporary fixture using only a bcrypt password hash.'
    }
    if ($taskRows.Count -ne 1) { throw 'Exactly one temporary Auth account is required; live login cannot continue.' }
    $taskFixtureId = [guid]::Parse($taskRows[0].id).ToString()
    if ($taskRows[0].username -ne $taskUsername) { throw 'Auth trigger did not create the expected temporary profile.' }
    Write-Output 'Verified: temporary Auth user has its trigger-created profile.'
    $taskConfirmedByHarness = -not $taskRows[0].confirmed
    if ($taskConfirmedByHarness) {
        # Confirm only this test fixture. No global Auth settings or real accounts change.
        $null = Invoke-TaskSql "update auth.users set email_confirmed_at=now(), confirmation_token='' where id='$taskFixtureId'::uuid and email='$taskEmail' and raw_user_meta_data->>'username'='$taskUsername' returning id"
        Write-Output 'Confirmed only the temporary fixture for login testing; normal registration still requires email confirmation.'
    }
    Invoke-TaskUnreal $(if ($RoleProgression) { 'Foundation' } else { 'Session' }) ([bool]$Rendered)
    Write-Output 'Verified: wrong-password denial, live login, own profile, protected persistence, refresh.'
    if ($RoleProgression) {
        Write-Output 'Verified: backend Player role, next-level threshold, Auth password update, old-password denial and new-password login.'
        $env:DOMINONLINE_TEST_PASSWORD = $taskNewPassword
        $null = Invoke-TaskSql "insert into public.user_roles(user_id,role) select id,'admin' from auth.users where id='$taskFixtureId'::uuid and email='$taskEmail' and raw_user_meta_data->>'username'='$taskUsername' returning role"
        Invoke-TaskUnreal 'AdminFixture' ([bool]$Rendered)
        Write-Output 'Verified: ordinary Auth login retrieves backend Admin role and opens placeholder route for the temporary fixture.'
        $null = Invoke-TaskSql "delete from public.user_roles where user_id='$taskFixtureId'::uuid returning role"
    }
    Invoke-TaskUnreal 'RestoreLogout' ([bool]$Rendered)
    Write-Output 'Verified: fresh-process session restore and local logout; remote sign-out is best-effort.'
    $taskSummary = @{ signup_status=$taskRegistration.auth_status; signup_state=$taskRegistration.state;
        signup_error_code=$taskRegistration.error_code; fixture_confirmation_assisted=$taskConfirmedByHarness; fixture_seeded=$taskSeeded;
        live_session_verified=$true; restore_logout_verified=$true; rendered=[bool]$Rendered;
        role_progression_verified=[bool]$RoleProgression; password_update_verified=[bool]$RoleProgression;
        temporary_admin_route_verified=[bool]$RoleProgression }
    $taskSummary | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $taskOutput 'LiveSummary.json') -Encoding UTF8
}
finally {
    try {
    # Discover by unique fixture identifiers as well, so cleanup works after partial signup.
    $taskRemaining = @(Invoke-TaskSql "select id::text from auth.users where email='$taskEmail' and raw_user_meta_data->>'username'='$taskUsername'")
    foreach ($taskRow in $taskRemaining) {
        $taskDeleteId = [guid]::Parse($taskRow.id).ToString()
        $null = Invoke-TaskSql "delete from auth.users where id='$taskDeleteId'::uuid and email='$taskEmail' and raw_user_meta_data->>'username'='$taskUsername' returning id"
    }
    $taskCount = @(Invoke-TaskSql "select (select count(*) from auth.users where email='$taskEmail') as auth_count, (select count(*) from public.profiles where username='$taskUsername') as profile_count")
    Write-Output "Cleanup: temporary Auth users=$($taskCount[0].auth_count); profiles=$($taskCount[0].profile_count)"
    $taskCount[0] | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $taskOutput 'Cleanup.json') -Encoding UTF8
    if ($taskCount[0].auth_count -ne 0 -or $taskCount[0].profile_count -ne 0) { throw 'Temporary account cleanup is incomplete.' }
    }
    finally {
    $taskProtectedFile = Join-Path $taskProject ('Saved/Accounts/Test-' + ([guid]::Parse($taskSlot).ToString('N')).ToUpperInvariant() + '.dpapi')
    if (Test-Path -LiteralPath $taskProtectedFile) { Remove-Item -LiteralPath $taskProtectedFile }
    $env:DOMINONLINE_TEST_EMAIL = $null
    $env:DOMINONLINE_TEST_USERNAME = $null
    $env:DOMINONLINE_TEST_PASSWORD = $null
    $env:DOMINONLINE_TEST_NEW_PASSWORD = $null
    $env:DOMINONLINE_TEST_SLOT = $null
    $taskPassword = $null
    $taskNewPassword = $null
    }
}
