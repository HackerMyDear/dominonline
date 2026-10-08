param([switch]$AllowFixtureSeed)
$ErrorActionPreference = 'Stop'
$taskProject = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
if ($taskProject -ne 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline') { throw 'Unexpected checkout.' }
Set-Location -LiteralPath $taskProject
if ((Get-Content -LiteralPath 'supabase/.temp/project-ref' -Raw).Trim() -ne 'cgrwidizrbruqaturueb') { throw 'Unexpected linked project.' }
if (-not $AllowFixtureSeed) { throw 'Pass -AllowFixtureSeed to create and remove one isolated confirmed reward fixture.' }
$taskOutput = Join-Path $taskProject 'Saved/EconomyValidation/Live'
[void](New-Item -ItemType Directory -Force -Path $taskOutput)
$taskTag = [guid]::NewGuid().ToString('N')
$taskId = [guid]::NewGuid().ToString()
$taskMatch = [guid]::NewGuid().ToString()
$taskEmail = "qa-reward-$taskTag@example.com"
$taskUsername = 'rqa_' + $taskTag.Substring(0,16)
$taskSlot = [guid]::NewGuid().ToString()
$taskRandom = New-Object byte[] 24
$taskGenerator = [Security.Cryptography.RandomNumberGenerator]::Create()
$taskGenerator.GetBytes($taskRandom)
$taskPassword = [Convert]::ToBase64String($taskRandom) + 'aA7!'
[Array]::Clear($taskRandom,0,$taskRandom.Length)
$taskGenerator.Dispose()
function Invoke-RewardSql([string]$Sql) {
    $taskQueryTag = [guid]::NewGuid().ToString('N')
    $taskFile = Join-Path $taskOutput "Query-$taskQueryTag.sql"
    try {
        [IO.File]::WriteAllText($taskFile,$Sql,(New-Object Text.UTF8Encoding $false))
        $taskRaw = & npx.cmd --yes supabase@2.120.0 db query --linked --file $taskFile -o json 2> (Join-Path $taskOutput "Cli-$taskQueryTag.log")
        if ($LASTEXITCODE -ne 0) { throw "Reward fixture query failed; see Cli-$taskQueryTag.log." }
        return (($taskRaw -join "`n") | ConvertFrom-Json).rows
    }
    finally { if (Test-Path -LiteralPath $taskFile) { Remove-Item -LiteralPath $taskFile } }
}
try {
    $taskRules = @(Invoke-RewardSql "select x.xp_amount,c.normal_amount,c.rewarded_total_amount,c.rewarded_enabled from public.xp_reward_rules x join public.coin_reward_rules c using(source) where x.source='vs_computer_complete' and x.enabled and c.enabled")
    if ($taskRules.Count -ne 1 -or $taskRules[0].xp_amount -ne 5 -or $taskRules[0].normal_amount -ne 1 -or $taskRules[0].rewarded_total_amount -ne 10 -or $taskRules[0].rewarded_enabled) { throw 'Unexpected reward configuration; fixture will not alter production rules.' }
    $taskPreviewBefore = @(Invoke-RewardSql "select id::text,xp,coins,level from public.profiles where username='preview_f2624529be1a'")
    $env:DOMINONLINE_TEST_EMAIL = $taskEmail
    $env:DOMINONLINE_TEST_PASSWORD = $taskPassword
    $env:DOMINONLINE_TEST_SLOT = $taskSlot
    $env:DOMINONLINE_TEST_MATCH = $taskMatch
    $taskPython = 'C:\Users\Senan Ehmedov\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
    $taskDependencies = Join-Path $taskProject 'Saved/RoleProgressionValidation/Live/Dependencies'
    if (-not (Test-Path -LiteralPath (Join-Path $taskDependencies 'bcrypt'))) {
        $taskDependencies = Join-Path $taskOutput 'Dependencies'
        & $taskPython -m pip install --disable-pip-version-check --no-compile --target $taskDependencies bcrypt==4.3.0 *> (Join-Path $taskOutput 'Dependencies.log')
        if ($LASTEXITCODE -ne 0) { throw 'Could not prepare bcrypt fixture dependency.' }
    }
    $taskPreviousPythonPath = $env:PYTHONPATH
    try {
        $env:PYTHONPATH = $taskDependencies
        $taskHash = & $taskPython -c "import bcrypt,os; print(bcrypt.hashpw(os.environ['DOMINONLINE_TEST_PASSWORD'].encode(), bcrypt.gensalt(rounds=12)).decode())"
        if ($LASTEXITCODE -ne 0 -or $taskHash -notmatch '^\$2b\$12\$[./A-Za-z0-9]{53}$') { throw 'Fixture hashing failed.' }
    }
    finally { $env:PYTHONPATH = $taskPreviousPythonPath }
    $taskSeedSql = @"
begin;
with fixture as (
 insert into auth.users(id,instance_id,aud,role,email,encrypted_password,email_confirmed_at,
  confirmation_token,recovery_token,email_change_token_new,email_change,raw_app_meta_data,raw_user_meta_data,is_super_admin,created_at,updated_at)
 values('$taskId','00000000-0000-0000-0000-000000000000','authenticated','authenticated','$taskEmail','$taskHash',now(),'','','','',
  '{"provider":"email","providers":["email"]}'::jsonb,'{"username":"$taskUsername","display_name":"Temporary Reward QA"}'::jsonb,false,now(),now()) returning id,email
)
insert into auth.identities(provider_id,user_id,identity_data,provider,last_sign_in_at,created_at,updated_at)
select id::text,id,jsonb_build_object('sub',id::text,'email',email,'email_verified',true,'phone_verified',false),'email',now(),now(),now() from fixture;
select dominonline_private.apply_xp('$taskId',95,'admin_grant','qa-seed-$taskTag');
select dominonline_private.register_match_reward('$taskId','$taskMatch','vs_computer','vs_computer_complete');
commit;
select p.id::text,p.username,p.xp,p.level,p.coins,e.id::text as event_id from public.profiles p join public.match_reward_events e on e.user_id=p.id where p.id='$taskId' and p.username='$taskUsername' and e.match_id='$taskMatch';
"@
    $taskSeed = @(Invoke-RewardSql $taskSeedSql)
    $taskHash = $null; $taskSeedSql = $null
    if ($taskSeed.Count -ne 1 -or $taskSeed[0].xp -ne 95 -or $taskSeed[0].coins -ne 0) { throw 'Fixture trigger, XP seed or trusted registration failed.' }
    Write-Output 'Created one confirmed fixture; trigger profile, XP95 and trusted pending match verified.'
    $taskEditor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    & $taskEditor (Join-Path $taskProject 'Dominonline.uproject') -game -windowed -ResX=1280 -ResY=720 -NoScreenMessages -unattended -nop4 -nosplash '-ExecCmds=Automation RunTests Dominonline.Reward.Live.NormalFixture' '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$taskOutput/Report" "-abslog=$taskOutput/Live.log" *> (Join-Path $taskOutput 'Launcher.log')
    if ($LASTEXITCODE -ne 0) { throw 'Live Unreal reward process failed.' }
    $taskReport = Get-Content -LiteralPath (Join-Path $taskOutput 'Report/index.json') -Raw | ConvertFrom-Json
    if ($taskReport.failed -gt 0 -or $taskReport.succeeded -ne 1) { throw 'Live Unreal reward automation did not pass.' }
    $taskRemote = @(Invoke-RewardSql "select p.xp,p.level,p.coins,e.reward_state,e.xp_gained,e.coins_gained,(select count(*) from public.coin_transactions t where t.user_id=p.id) as coin_rows,(select count(*) from public.xp_transactions t where t.user_id=p.id and t.source='vs_computer') as match_xp_rows from public.profiles p join public.match_reward_events e on e.user_id=p.id where p.id='$taskId' and p.username='$taskUsername' and e.match_id='$taskMatch'")
    if ($taskRemote.Count -ne 1 -or $taskRemote[0].xp -ne 100 -or $taskRemote[0].level -ne 2 -or $taskRemote[0].coins -ne 1 -or $taskRemote[0].coin_rows -ne 1 -or $taskRemote[0].match_xp_rows -ne 1 -or $taskRemote[0].reward_state -ne 'normal_claimed') { throw 'Remote balances/ledger duplicate verification failed.' }
    $taskRemote[0] | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $taskOutput 'RemoteResult.json') -Encoding UTF8
    Write-Output 'Verified live Auth -> reward RPC ->1coin/5XP ->XP100/level2 ->profile refresh ->duplicate replay ->logout; one coin and one match-XP ledger row.'
}
finally {
    try {
        $null = Invoke-RewardSql "delete from auth.users where id='$taskId' and email='$taskEmail' and raw_user_meta_data->>'username'='$taskUsername' returning id"
        $taskCleanup = @(Invoke-RewardSql "select (select count(*) from auth.users where id='$taskId') as auth_count,(select count(*) from public.profiles where id='$taskId') as profile_count,(select count(*) from public.match_reward_events where user_id='$taskId') as event_count,(select count(*) from public.coin_transactions where user_id='$taskId') as coin_count,(select count(*) from public.xp_transactions where user_id='$taskId') as xp_count")
        $taskCleanup[0] | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $taskOutput 'Cleanup.json') -Encoding UTF8
        foreach ($taskCount in $taskCleanup[0].PSObject.Properties) { if ($taskCount.Value -ne 0) { throw 'Reward fixture cleanup incomplete.' } }
        $taskPreviewAfter = @(Invoke-RewardSql "select id::text,xp,coins,level from public.profiles where username='preview_f2624529be1a'")
        if ($null -ne $taskPreviewBefore -and (ConvertTo-Json -InputObject $taskPreviewBefore -Compress) -ne (ConvertTo-Json -InputObject $taskPreviewAfter -Compress)) { throw 'Existing preview profile changed.' }
        Write-Output 'Cleanup verified: no fixture Auth/profile/events/coin/XP rows; existing preview preserved.'
    }
    finally {
        $taskProtected = Join-Path $taskProject ('Saved/Accounts/Test-' + ([guid]::Parse($taskSlot).ToString('N')).ToUpperInvariant() + '.dpapi')
        if (Test-Path -LiteralPath $taskProtected) { Remove-Item -LiteralPath $taskProtected }
        $env:DOMINONLINE_TEST_EMAIL=$null; $env:DOMINONLINE_TEST_PASSWORD=$null; $env:DOMINONLINE_TEST_SLOT=$null; $env:DOMINONLINE_TEST_MATCH=$null
        $taskPassword=$null; $taskHash=$null; $taskSeedSql=$null
    }
}
