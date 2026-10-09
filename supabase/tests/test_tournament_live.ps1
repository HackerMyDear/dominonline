param([switch]$AllowFixtureSeed,[switch]$Unreal)
$ErrorActionPreference='Stop'
$taskProject=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
Set-Location -LiteralPath $taskProject
if($taskProject -ne 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline' -or (Get-Content supabase/.temp/project-ref -Raw).Trim() -ne 'cgrwidizrbruqaturueb'){throw 'Unexpected project'}
if(-not $AllowFixtureSeed){throw 'Disposable fixtures require -AllowFixtureSeed'}
$taskOutput=Join-Path $taskProject ('Saved/TournamentValidation/'+$(if($Unreal){'UnrealLive'}else{'HttpLive'}))
[void](New-Item -ItemType Directory -Force -Path $taskOutput)
$taskChecks=New-Object 'Collections.Generic.List[string]';$taskFinished=$false
function Assert-Tour([bool]$Ok,[string]$Label){if(-not $Ok){throw "Tournament check failed: $Label"};$taskChecks.Add($Label)}
function Invoke-TourSql([string]$Sql){
 $taskQueryTag=[guid]::NewGuid().ToString('N');$taskQuery=Join-Path $taskOutput ($taskQueryTag+'.sql')
 try{[IO.File]::WriteAllText($taskQuery,$Sql,[Text.UTF8Encoding]::new($false));$taskOldAction=$ErrorActionPreference
  try{$ErrorActionPreference='Continue';$taskRaw=& npx.cmd --yes supabase@2.120.0 db query --linked --file $taskQuery -o json 2> (Join-Path $taskOutput ($taskQueryTag+'.log'));$taskExit=$LASTEXITCODE}finally{$ErrorActionPreference=$taskOldAction}
  if($taskExit -ne 0){throw 'Fixture SQL failed; inspect ignored log'};return (($taskRaw -join "`n")|ConvertFrom-Json).rows
 }finally{if(Test-Path -LiteralPath $taskQuery){Remove-Item -LiteralPath $taskQuery}}
}
$taskIds=@([guid]::NewGuid().ToString(),[guid]::NewGuid().ToString(),[guid]::NewGuid().ToString());$taskTag=[guid]::NewGuid().ToString('N');$taskSlot=[guid]::NewGuid().ToString()
$taskEmails=@("qa-tour-admin-$taskTag@example.com","qa-tour-a-$taskTag@example.com","qa-tour-b-$taskTag@example.com")
$taskNames=@(('ta_'+$taskTag.Substring(0,16)),('tp_'+$taskTag.Substring(0,16)),('tq_'+$taskTag.Substring(0,16)))
$taskKey='qa_tour_'+$taskTag;$taskItem='qa_badge_'+$taskTag
$taskBytes=New-Object byte[] 24;$taskRng=[Security.Cryptography.RandomNumberGenerator]::Create();$taskRng.GetBytes($taskBytes);$taskPassword=[Convert]::ToBase64String($taskBytes)+'aA7!';[Array]::Clear($taskBytes,0,24);$taskRng.Dispose()
$taskSessionPath=Join-Path $taskProject 'Saved/Accounts/Session.dpapi';$taskSessionBefore=if(Test-Path $taskSessionPath){(Get-FileHash $taskSessionPath).Hash}else{$null}
$taskAdminSql="select p.*,r.role,u.email_confirmed_at,(select jsonb_agg(v order by v.id) from public.player_inventory v where v.user_id=p.id) as inventory from public.profiles p join public.user_roles r on r.user_id=p.id join auth.users u on u.id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5'"
$taskAdminBefore=@(Invoke-TourSql $taskAdminSql)|ConvertTo-Json -Depth 10 -Compress
$env:DOMINONLINE_TEST_EMAIL=$taskEmails[1];$env:DOMINONLINE_TEST_PASSWORD=$taskPassword;$env:DOMINONLINE_TEST_SLOT=$taskSlot
$env:DOMINONLINE_TOUR_ADMIN_EMAIL=$taskEmails[0];$env:DOMINONLINE_TOUR_B_EMAIL=$taskEmails[2];$env:DOMINONLINE_TOUR_KEY=$taskKey;$env:DOMINONLINE_TOUR_BADGE=$taskItem
$taskTokens=@();$taskHeaders=$null
try{
 $taskPython='C:\Users\Senan Ehmedov\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe';$taskOldPath=$env:PYTHONPATH
 try{$env:PYTHONPATH=Join-Path $taskProject 'Saved/RoleProgressionValidation/Live/Dependencies';$taskHash64=& $taskPython -c "import os,bcrypt,base64; print(base64.b64encode(bcrypt.hashpw(os.environ['DOMINONLINE_TEST_PASSWORD'].encode(),bcrypt.gensalt(rounds=12))).decode())"}finally{$env:PYTHONPATH=$taskOldPath}
 $taskHash=[Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($taskHash64.Trim()));$taskHash64=$null
 if($taskHash.Length -ne 60){throw 'Fixture hashing failed'}
 $taskValues=for($i=0;$i -lt 3;$i++){"('$($taskIds[$i])','00000000-0000-0000-0000-000000000000','authenticated','authenticated','$($taskEmails[$i])','$taskHash',now(),'','','','','{""provider"":""email"",""providers"":[""email""]}','{""username"":""$($taskNames[$i])"",""display_name"":""Turnir QA $i""}',false,now(),now())"}
 $taskSeed="begin;with fixture as(insert into auth.users(id,instance_id,aud,role,email,encrypted_password,email_confirmed_at,confirmation_token,recovery_token,email_change_token_new,email_change,raw_app_meta_data,raw_user_meta_data,is_super_admin,created_at,updated_at) values $($taskValues -join ',') returning id,email) insert into auth.identities(provider_id,user_id,identity_data,provider,last_sign_in_at,created_at,updated_at) select id::text,id,jsonb_build_object('sub',id::text,'email',email,'email_verified',true,'phone_verified',false),'email',now(),now(),now() from fixture;
 insert into public.user_roles(user_id,role) values('$($taskIds[0])','admin') on conflict(user_id) do update set role='admin';
 select dominonline_private.apply_coins('$($taskIds[1])',200,'admin_grant','tour-fixture:$taskTag');select dominonline_private.apply_coins('$($taskIds[2])',200,'admin_grant','tour-fixture:$taskTag');
 insert into public.cosmetic_items(item_key,display_name,category,rarity,is_tournament_exclusive,is_purchasable_with_coins,is_giftable,metadata) values('$taskItem','Foundation Champion','badge','exclusive',true,false,false,'{""fixture"":""$taskTag""}');commit;select count(*) as seeded from public.profiles where id in('$($taskIds -join "','")');"
 Assert-Tour (@(Invoke-TourSql $taskSeed)[0].seeded -eq 3) 'Disposable Admin and two confirmed Players seeded';$taskHash=$null;$taskValues=$null;$taskSeed=$null
 if($Unreal){
  $taskEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
  $taskArguments=@(('"'+(Join-Path $taskProject 'Dominonline.uproject')+'"'),'-game','-windowed','-ResX=1280','-ResY=720','-NoScreenMessages','-unattended','-nop4','-nosplash','"-ExecCmds=Automation RunTests Dominonline.Tournament.Live.Foundation"','"-TestExit=Automation Test Queue Empty"',('"-ReportExportPath='+$taskOutput+'/Report"'),('"-abslog='+$taskOutput+'/Live.log"'))
  $taskProcess=Start-Process -FilePath $taskEditor -ArgumentList $taskArguments -WindowStyle Hidden -PassThru -Wait -RedirectStandardOutput (Join-Path $taskOutput 'Launcher.log') -RedirectStandardError (Join-Path $taskOutput 'Launcher-error.log')
  $taskReport=Get-Content (Join-Path $taskOutput 'Report/index.json') -Raw|ConvertFrom-Json
  Assert-Tour ($taskProcess.ExitCode -eq 0 -and $taskReport.failed -eq 0 -and $taskReport.succeeded -eq 1) 'Unreal live Admin A B tournament flow and rendered screens'
 }else{
  $taskConfig=Get-Content Config/DefaultAccount.ini -Raw;$taskPublishable=[regex]::Match($taskConfig,'PublishableKey=(.+)').Groups[1].Value.Trim().Trim('"');$taskUrl='https://cgrwidizrbruqaturueb.supabase.co';$taskHeaders=@{apikey=$taskPublishable}
  function Invoke-TourHttp([string]$Rpc,$Body){try{return Invoke-RestMethod -Uri ($taskUrl+$Rpc) -Method Post -Headers $taskHeaders -ContentType 'application/json' -Body ([Text.Encoding]::UTF8.GetBytes(($Body|ConvertTo-Json -Depth 10 -Compress)))}catch{throw ('Live HTTP failed at '+$Rpc+'; Auth response suppressed')}}
  function Reject-Tour([string]$Rpc,$Body,[string]$Code){try{$null=Invoke-RestMethod -Uri ($taskUrl+'/rest/v1/rpc/'+$Rpc) -Method Post -Headers $taskHeaders -ContentType 'application/json' -Body ([Text.Encoding]::UTF8.GetBytes(($Body|ConvertTo-Json -Depth 10 -Compress)));throw 'Unexpected successful RPC'}catch{if($_.ErrorDetails.Message){$taskFailure=$_.ErrorDetails.Message|ConvertFrom-Json;Assert-Tour ($taskFailure.message -eq $Code) $Code}else{throw 'Expected rejection absent'}}}
  for($i=0;$i -lt 3;$i++){$taskAuth=Invoke-TourHttp '/auth/v1/token?grant_type=password' @{email=$taskEmails[$i];password=$taskPassword};Assert-Tour ($taskAuth.user.id -eq $taskIds[$i]) "Fixture $i own Auth identity";$taskTokens+=,$taskAuth.access_token;$taskAuth=$null}
  $taskHeaders.Authorization='Bearer '+$taskTokens[0];$taskEnd=[DateTime]::UtcNow.AddSeconds(25)
  $taskPayload=@{tournament_key=$taskKey;name='Foundation Test Championship';description='Backend QA';format='single_elimination';team_mode='solo_1v1';registration_start=[DateTime]::UtcNow.AddMinutes(-1).ToString('o');registration_end=$taskEnd.ToString('o');start_at=$taskEnd.ToString('o');minimum_level=1;max_participants=8;entry_coin_cost=10;is_visible=$true}
  $taskTournament=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$null;action='create';payload=$taskPayload};$taskT=$taskTournament.id
  Assert-Tour ($taskTournament.status -eq 'draft') 'Admin create draft'
  $taskRewardId=[guid]::NewGuid().ToString();$null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='reward';payload=@{id=$taskRewardId;placement_from=1;placement_to=1;coin_reward=100;xp_reward=25;badge_key=$taskItem}}
  $null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='reward';payload=@{id=[guid]::NewGuid().ToString();placement_from=2;placement_to=2;coin_reward=50}}
  $null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='open'}
  $taskHeaders.Authorization='Bearer '+$taskTokens[1];Reject-Tour 'admin_tournament_action' @{tournament_id=$taskT;action='cancel'} 'tournament_admin_denied'
  $taskRequest=[guid]::NewGuid().ToString();$taskBody=@{tournament_id=$taskT;request_id=$taskRequest}
  # Send two identical real HTTP calls concurrently; no client-side serialization.
  Add-Type -AssemblyName System.Net.Http;$taskClient=New-Object Net.Http.HttpClient
  try{
   $taskCalls=for($i=0;$i -lt 2;$i++){$q=New-Object Net.Http.HttpRequestMessage([Net.Http.HttpMethod]::Post,($taskUrl+'/rest/v1/rpc/register_for_tournament'));[void]$q.Headers.TryAddWithoutValidation('apikey',$taskPublishable);[void]$q.Headers.TryAddWithoutValidation('Authorization',$taskHeaders.Authorization);$q.Content=New-Object Net.Http.StringContent(($taskBody|ConvertTo-Json -Compress),[Text.Encoding]::UTF8,'application/json');$taskClient.SendAsync($q)}
   $taskReceipts=foreach($call in $taskCalls){$response=$call.GetAwaiter().GetResult();Assert-Tour $response.IsSuccessStatusCode 'Concurrent join HTTP succeeds';($response.Content.ReadAsStringAsync().GetAwaiter().GetResult()|ConvertFrom-Json)}
  }finally{$taskClient.Dispose()}
  Assert-Tour ($taskReceipts[0].participant_id -eq $taskReceipts[1].participant_id -and @($taskReceipts|Where-Object duplicate).Count -eq 1) 'Concurrent joins one receipt and one duplicate'
  $taskJoinA=$taskReceipts[0];Assert-Tour ($taskJoinA.fee_paid -eq 10 -and $taskJoinA.balance_after -eq 190) 'A exact ten Coin debit'
  $taskDetails=Invoke-TourHttp '/rest/v1/rpc/get_tournament_details' @{tournament_id=$taskT};Assert-Tour ($taskDetails.own_registration.user_id -eq $taskIds[1]) 'Own registration identity'
  $taskHeaders.Authorization='Bearer '+$taskTokens[2];$taskJoinB=Invoke-TourHttp '/rest/v1/rpc/register_for_tournament' @{tournament_id=$taskT;request_id=[guid]::NewGuid().ToString()};Assert-Tour ($taskJoinB.participant_count -eq 2 -and $taskJoinB.balance_after -eq 190) 'B join exact debit and count'
  Reject-Tour 'finalize_tournament_rewards' @{tournament_id=$taskT} 'tournament_admin_denied'
  $taskHeaders.Authorization='Bearer '+$taskTokens[0];$null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='close'};$null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='bracket'}
  $taskDetails=Invoke-TourHttp '/rest/v1/rpc/get_tournament_details' @{tournament_id=$taskT};Assert-Tour ($taskDetails.matches.Count -eq 1 -and $taskDetails.matches[0].status -eq 'ready') 'Trusted bracket scaffold'
  $taskDelay=[Math]::Max(0,[Math]::Ceiling(($taskEnd-[DateTime]::UtcNow).TotalSeconds));if($taskDelay -gt 0){Start-Sleep -Seconds $taskDelay}
  $null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='start'}
  $null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='placement';payload=@{participant_id=$taskJoinA.participant_id;rank=1;score=3;wins=1;losses=0}}
  $null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='placement';payload=@{participant_id=$taskJoinB.participant_id;rank=2;score=0;wins=0;losses=1}}
  $null=Invoke-TourHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$taskT;action='complete'}
  $taskFinal=Invoke-TourHttp '/rest/v1/rpc/finalize_tournament_rewards' @{tournament_id=$taskT};Assert-Tour ($taskFinal.new_grants -eq 2) 'Coin XP exclusive badge trusted delivery'
  $taskFinal=Invoke-TourHttp '/rest/v1/rpc/finalize_tournament_rewards' @{tournament_id=$taskT};Assert-Tour ($taskFinal.duplicate -and $taskFinal.new_grants -eq 0) 'Finalization replay no extra reward'
  $taskHeaders.Authorization='Bearer '+$taskTokens[1];$taskDetails=Invoke-TourHttp '/rest/v1/rpc/get_tournament_details' @{tournament_id=$taskT};Assert-Tour ($taskDetails.own_rewards.Count -eq 1 -and $taskDetails.own_rewards[0].coin_amount -eq 100 -and $taskDetails.own_rewards[0].xp_amount -eq 25) 'Player own completed reward audit'
 }
 $taskRemote=@(Invoke-TourSql "select (select coins from public.profiles where id='$($taskIds[1])') as a_coins,(select xp from public.profiles where id='$($taskIds[1])') as a_xp,(select coins from public.profiles where id='$($taskIds[2])') as b_coins,(select count(*) from public.tournament_reward_grants g join public.tournaments t on t.id=g.tournament_id where t.tournament_key='$taskKey') as grants,(select count(*) from public.coin_transactions where user_id in('$($taskIds[1])','$($taskIds[2])') and source='purchase') as debits,(select count(*) from public.player_inventory v join public.cosmetic_items i on i.id=v.item_id where i.item_key='$taskItem' and v.acquisition_source='tournament_reward') as badges;")
 Assert-Tour ($taskRemote[0].a_coins -eq 290 -and $taskRemote[0].a_xp -eq 25 -and $taskRemote[0].b_coins -eq 240 -and $taskRemote[0].grants -eq 2 -and $taskRemote[0].debits -eq 2 -and $taskRemote[0].badges -eq 1) 'Remote exact fees Coin XP badge ledgers and grant counts';$taskRemote|ConvertTo-Json|Set-Content (Join-Path $taskOutput 'RemoteResult.json');$taskFinished=$true
}finally{
 try{
  # Best effort local sign-out before deleting fixtures. Secrets never enter logs.
  if($taskHeaders){foreach($token in $taskTokens){try{$taskHeaders.Authorization='Bearer '+$token;$null=Invoke-TourHttp '/auth/v1/logout?scope=local' @{}}catch{}}}
  $taskGuards=for($i=0;$i -lt 3;$i++){"(id='$($taskIds[$i])' and email='$($taskEmails[$i])' and raw_user_meta_data->>'username'='$($taskNames[$i])')"}
  $taskCleanup=@(Invoke-TourSql "begin;delete from public.tournaments where tournament_key='$taskKey' and created_by='$($taskIds[0])';delete from auth.users where $($taskGuards -join ' or ');delete from public.cosmetic_items where item_key='$taskItem' and metadata->>'fixture'='$taskTag';commit;select (select count(*) from auth.users where id in('$($taskIds -join "','")'))+(select count(*) from public.tournaments where tournament_key='$taskKey')+(select count(*) from public.cosmetic_items where item_key='$taskItem') as remaining;")
  Assert-Tour ($taskCleanup[0].remaining -eq 0) 'All guarded disposable fixtures removed'
  $taskAdminAfter=@(Invoke-TourSql $taskAdminSql)|ConvertTo-Json -Depth 10 -Compress;Assert-Tour ($taskAdminBefore -eq $taskAdminAfter) 'Real Admin Auth role progression inventory unchanged'
  $taskSessionAfter=if(Test-Path $taskSessionPath){(Get-FileHash $taskSessionPath).Hash}else{$null};Assert-Tour ($taskSessionBefore -eq $taskSessionAfter) 'Real encrypted session unchanged'
  $taskChecks|ConvertTo-Json|Set-Content (Join-Path $taskOutput 'Checks.json');@{passed=$taskFinished;checks=$taskChecks.Count;fixtures_remaining=$taskCleanup[0].remaining}|ConvertTo-Json|Set-Content (Join-Path $taskOutput 'Completion.json');Write-Output "Tournament live checks: $($taskChecks.Count); complete=$taskFinished; fixtures=0."
 }finally{
  foreach($id in $taskIds){$taskIntent=Join-Path $taskProject ('Saved/Accounts/Tournament-'+$id+'.json');if(Test-Path $taskIntent){Remove-Item -LiteralPath $taskIntent}}
  $taskProtected=Join-Path $taskProject ('Saved/Accounts/Test-'+([guid]::Parse($taskSlot).ToString('N')).ToUpperInvariant()+'.dpapi');if(Test-Path $taskProtected){Remove-Item -LiteralPath $taskProtected}
  foreach($name in @('DOMINONLINE_TEST_EMAIL','DOMINONLINE_TEST_PASSWORD','DOMINONLINE_TEST_SLOT','DOMINONLINE_TOUR_ADMIN_EMAIL','DOMINONLINE_TOUR_B_EMAIL','DOMINONLINE_TOUR_KEY','DOMINONLINE_TOUR_BADGE')){[Environment]::SetEnvironmentVariable($name,$null,'Process')}
  $taskPassword=$null;$taskHash=$null;$taskTokens=$null;$taskHeaders=$null
 }
}
