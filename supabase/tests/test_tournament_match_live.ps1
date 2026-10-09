param([switch]$AllowFixtureSeed,[switch]$Unreal)
$ErrorActionPreference='Stop'
$tmProject=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
Set-Location -LiteralPath $tmProject
if($tmProject -ne 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline' -or (Get-Content 'supabase/.temp/project-ref' -Raw).Trim() -ne 'cgrwidizrbruqaturueb'){throw 'Unexpected checkout or project'}
if(-not $AllowFixtureSeed){throw 'Disposable fixtures require -AllowFixtureSeed'}
$tmRoot=Join-Path $tmProject ('Saved/TournamentMatchValidation/'+$(if($Unreal){'UnrealLive'}else{'BackendLive'}))
[void](New-Item -ItemType Directory -Path $tmRoot -Force)
$tmChecks=New-Object 'Collections.Generic.List[string]';$tmFinished=$false;$tmTokens=@();$tmHeaders=$null;$tmFour=$null;$tmSix=$null
function Assert-TM([bool]$Ok,[string]$Label){if(-not $Ok){throw "Tournament integration check failed: $Label"};$tmChecks.Add($Label)}
function Invoke-TMSql([string]$Sql){$tag=[guid]::NewGuid().ToString('N');$file=Join-Path $tmRoot ($tag+'.sql');try{
 [IO.File]::WriteAllText($file,$Sql,[Text.UTF8Encoding]::new($false));$old=$ErrorActionPreference
 try{$ErrorActionPreference='Continue';$raw=& npx.cmd --yes supabase@2.120.0 db query --linked --file $file -o json 2> (Join-Path $tmRoot ($tag+'.log'));$code=$LASTEXITCODE}finally{$ErrorActionPreference=$old}
 if($code -ne 0){throw "Fixture SQL failed; see $tag.log"};return (($raw -join "`n")|ConvertFrom-Json).rows
}finally{if(Test-Path -LiteralPath $file){Remove-Item -LiteralPath $file}}}
function Invoke-TMHttp([string]$Path,$Body){try{return Invoke-RestMethod -Uri ('https://cgrwidizrbruqaturueb.supabase.co'+$Path) -Method Post -Headers $tmHeaders -ContentType 'application/json' -Body ([Text.Encoding]::UTF8.GetBytes(($Body|ConvertTo-Json -Compress -Depth 12)))}catch{$safe='suppressed';if($Path.StartsWith('/rest/')){try{$failure=$_.ErrorDetails.Message|ConvertFrom-Json;if($failure.message -match '^tournament_[a-z_]+$'){$safe=$failure.message}elseif($failure.code -match '^[0-9A-Z]{5}$'){$safe=$failure.code}}catch{}};throw "Fixture HTTP failed at $Path; $safe"}}
function Invoke-TMAdmin($Tid,[string]$Action,$Payload=@{}){return Invoke-TMHttp '/rest/v1/rpc/admin_tournament_action' @{tournament_id=$Tid;action=$Action;payload=$Payload}}
$tmTag=[guid]::NewGuid().ToString('N');$tmSlot=[guid]::NewGuid().ToString();$tmIds=@(0..6|ForEach-Object{[guid]::NewGuid().ToString()});$tmEmails=@(0..6|ForEach-Object{"qa-tm-$_-$tmTag@example.com"});$tmNames=@(0..6|ForEach-Object{'tm'+$_+'_'+$tmTag.Substring(0,15)});$tmKeys=@(('qa_tm_four_'+$tmTag),('qa_tm_six_'+$tmTag));$tmBadge='qa_tm_badge_'+$tmTag
$tmBytes=New-Object byte[] 24;$tmRng=[Security.Cryptography.RandomNumberGenerator]::Create();$tmRng.GetBytes($tmBytes);$tmPassword=[Convert]::ToBase64String($tmBytes)+'aA7!';[Array]::Clear($tmBytes,0,24);$tmRng.Dispose()
$tmSessionPath=Join-Path $tmProject 'Saved/Accounts/Session.dpapi';$tmSessionBefore=if(Test-Path -LiteralPath $tmSessionPath){(Get-FileHash -LiteralPath $tmSessionPath).Hash}else{$null}
$tmAdminSql="select p.*,r.role,u.email_confirmed_at,(select jsonb_agg(v order by v.id) from public.player_inventory v where v.user_id=p.id) as inventory from public.profiles p join public.user_roles r on r.user_id=p.id join auth.users u on u.id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5';"
$tmAdminBefore=@(Invoke-TMSql $tmAdminSql)|ConvertTo-Json -Depth 12 -Compress
$env:DOMINONLINE_TEST_EMAIL=$tmEmails[1];$env:DOMINONLINE_TEST_PASSWORD=$tmPassword;$env:DOMINONLINE_TEST_SLOT=$tmSlot;$env:DOMINONLINE_TOUR_ADMIN_EMAIL=$tmEmails[0];$env:DOMINONLINE_TM_C_EMAIL=$tmEmails[3];$env:DOMINONLINE_TM_B_EMAIL=$tmEmails[2]
try{
 $tmPython='C:\Users\Senan Ehmedov\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe';$tmOldPythonPath=$env:PYTHONPATH
 try{$env:PYTHONPATH=Join-Path $tmProject 'Saved/RoleProgressionValidation/Live/Dependencies';$tmHash64=& $tmPython -c "import os,bcrypt,base64; print(base64.b64encode(bcrypt.hashpw(os.environ['DOMINONLINE_TEST_PASSWORD'].encode(),bcrypt.gensalt(rounds=12))).decode())"}finally{$env:PYTHONPATH=$tmOldPythonPath}
 $tmHash=[Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($tmHash64.Trim()));$tmHash64=$null;if($tmHash.Length -ne 60){throw 'Fixture hash failed'}
 $tmValues=for($i=0;$i -lt 7;$i++){"('$($tmIds[$i])','00000000-0000-0000-0000-000000000000','authenticated','authenticated','$($tmEmails[$i])','$tmHash',now(),'','','','','{""provider"":""email"",""providers"":[""email""]}','{""username"":""$($tmNames[$i])"",""display_name"":""Turnir Player $i""}',false,now(),now())"}
 $tmSeed="begin;with fixture as(insert into auth.users(id,instance_id,aud,role,email,encrypted_password,email_confirmed_at,confirmation_token,recovery_token,email_change_token_new,email_change,raw_app_meta_data,raw_user_meta_data,is_super_admin,created_at,updated_at) values $($tmValues -join ',') returning id,email) insert into auth.identities(provider_id,user_id,identity_data,provider,last_sign_in_at,created_at,updated_at) select id::text,id,jsonb_build_object('sub',id::text,'email',email,'email_verified',true),'email',now(),now(),now() from fixture;
 insert into public.user_roles(user_id,role) values('$($tmIds[0])','admin') on conflict(user_id) do update set role='admin';
 select dominonline_private.apply_coins(id,200,'admin_grant','tm-fixture:$tmTag') from public.profiles where id in('$($tmIds[1..6] -join "','")');
 insert into public.cosmetic_items(item_key,display_name,category,rarity,is_tournament_exclusive,is_purchasable_with_coins,is_giftable,metadata) values('$tmBadge','Match Champion QA','badge','exclusive',true,false,false,'{""fixture"":""$tmTag""}');commit;select count(*) as seeded from public.profiles where id in('$($tmIds -join "','")');"
 Assert-TM (@(Invoke-TMSql $tmSeed)[0].seeded -eq 7) 'Seven disposable confirmed accounts seeded';$tmHash=$null;$tmValues=$null;$tmSeed=$null
 $tmConfig=Get-Content 'Config/DefaultAccount.ini' -Raw;$tmPublishable=[regex]::Match($tmConfig,'PublishableKey=(.+)').Groups[1].Value.Trim().Trim('"');$tmHeaders=@{apikey=$tmPublishable}
 for($i=0;$i -lt 7;$i++){$auth=Invoke-TMHttp '/auth/v1/token?grant_type=password' @{email=$tmEmails[$i];password=$tmPassword};Assert-TM ($auth.user.id -eq $tmIds[$i]) "Auth identity $i";$tmTokens+=,$auth.access_token;$auth=$null}
 $tmHeaders.Authorization='Bearer '+$tmTokens[0];$tmEnd=[DateTime]::UtcNow.AddSeconds(55)
 $tmPayload=@{tournament_key=$tmKeys[0];name='Live Domino Championship';description='Authoritative completion integration';format='single_elimination';team_mode='solo_1v1';registration_start=[DateTime]::UtcNow.AddMinutes(-1).ToString('o');registration_end=$tmEnd.ToString('o');start_at=$tmEnd.ToString('o');max_participants=8;entry_coin_cost=10;minimum_level=1;is_visible=$true}
 $tmFour=(Invoke-TMAdmin $null 'create' $tmPayload).id;$tmPayload.tournament_key=$tmKeys[1];$tmPayload.name='Six Player Bye QA';$tmPayload.entry_coin_cost=0;$tmSix=(Invoke-TMAdmin $null 'create' $tmPayload).id
 $null=Invoke-TMAdmin $tmFour 'reward' @{id=[guid]::NewGuid().ToString();placement_from=1;placement_to=1;coin_reward=100;xp_reward=25;badge_key=$tmBadge};$null=Invoke-TMAdmin $tmFour 'reward' @{id=[guid]::NewGuid().ToString();placement_from=2;placement_to=2;coin_reward=50};$null=Invoke-TMAdmin $tmFour 'reward' @{id=[guid]::NewGuid().ToString();placement_from=3;placement_to=4;coin_reward=10}
 $null=Invoke-TMAdmin $tmFour 'open';$null=Invoke-TMAdmin $tmSix 'open'
 $tmParticipants=@{}
 for($i=1;$i -le 6;$i++){$tmHeaders.Authorization='Bearer '+$tmTokens[$i];if($i -le 4){$join=Invoke-TMHttp '/rest/v1/rpc/register_for_tournament' @{tournament_id=$tmFour;request_id=[guid]::NewGuid().ToString()};$tmParticipants[[string]([char](64+$i))]=$join.participant_id;Assert-TM ($join.fee_paid -eq 10 -and $join.balance_after -eq 190) "Player $i exact entry debit"};$join=Invoke-TMHttp '/rest/v1/rpc/register_for_tournament' @{tournament_id=$tmSix;request_id=[guid]::NewGuid().ToString()};Assert-TM ($join.fee_paid -eq 0) "Player $i free bye-fixture entry"}
 $tmHeaders.Authorization='Bearer '+$tmTokens[0];$null=Invoke-TMAdmin $tmFour 'close';$null=Invoke-TMAdmin $tmSix 'close'
 $null=Invoke-TMSql "update public.tournament_participants set seed=case id when '$($tmParticipants['A'])' then 1 when '$($tmParticipants['B'])' then 4 when '$($tmParticipants['C'])' then 2 when '$($tmParticipants['D'])' then 3 end where tournament_id='$tmFour';"
 $null=Invoke-TMHttp '/rest/v1/rpc/generate_tournament_bracket' @{tournament_id=$tmFour};$null=Invoke-TMHttp '/rest/v1/rpc/generate_tournament_bracket' @{tournament_id=$tmSix}
 $remaining=[Math]::Max(0,[Math]::Ceiling(($tmEnd-[DateTime]::UtcNow).TotalSeconds));if($remaining -gt 0){Start-Sleep -Seconds $remaining}
 $null=Invoke-TMAdmin $tmFour 'start';$null=Invoke-TMAdmin $tmSix 'start'
 $tmDetails=Invoke-TMHttp '/rest/v1/rpc/get_tournament_details' @{tournament_id=$tmFour};$tmMatches=@($tmDetails.matches|Sort-Object round_number,match_number)
 Assert-TM ($tmMatches.Count -eq 3 -and $tmMatches[0].participant_a_id -eq $tmParticipants['A'] -and $tmMatches[0].participant_b_id -eq $tmParticipants['B']) 'Controlled A B C D seeding'
 if($Unreal){
  $tmSpool=Join-Path $tmRoot $tmTag;[void](New-Item -ItemType Directory -Path (Join-Path $tmSpool 'requests') -Force);[void](New-Item -ItemType Directory -Path (Join-Path $tmSpool 'responses') -Force)
  @{tournament_id=$tmFour;participants=$tmParticipants;match_ids=@($tmMatches.id)}|ConvertTo-Json -Depth 10|Set-Content (Join-Path $tmSpool 'Fixture.json') -Encoding UTF8
  $env:DOMINONLINE_TM_FIXTURE_ROOT=$tmSpool
  $tmEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
  $tmArgs=@(('"'+(Join-Path $tmProject 'Dominonline.uproject')+'"'),'-game','-windowed','-ResX=1280','-ResY=720','-NoScreenMessages','-unattended','-nop4','-nosplash','"-ExecCmds=Automation RunTests Dominonline.Tournament.Live.MatchIntegration"','"-TestExit=Automation Test Queue Empty"',('"-ReportExportPath='+$tmRoot+'/Report"'),('"-abslog='+$tmRoot+'/Live.log"'))
  $tmProcess=Start-Process -FilePath $tmEditor -ArgumentList $tmArgs -PassThru -WindowStyle Hidden -RedirectStandardOutput (Join-Path $tmRoot 'Launcher.log') -RedirectStandardError (Join-Path $tmRoot 'Launcher-error.log')
  $tmProcess.EnableRaisingEvents=$true;$tmProcessHandle=$tmProcess.Handle
  $tmDeadline=[DateTime]::UtcNow.AddMinutes(9)
  while(-not $tmProcess.HasExited){
   if([DateTime]::UtcNow -gt $tmDeadline){Stop-Process -Id $tmProcess.Id;throw 'Unreal fixture deadline exceeded'}
   foreach($file in @(Get-ChildItem -LiteralPath (Join-Path $tmSpool 'requests') -Filter '*.json' -File)){
    $req=Get-Content -LiteralPath $file.FullName -Raw|ConvertFrom-Json;$body=$req.body
    if($req.endpoint -notin @('assign_tournament_match','record_tournament_match_result') -or $body.tournament_match_id -notin $tmMatches.id){throw 'Broker rejected nonfixture match or endpoint'}
    foreach($property in @('tournament_match_id','game_session_id','authoritative_game_session_id','match_instance_id','server_result_reference','winner_participant_id','winner_team_id')){if($body.$property){$parsed=[guid]::Empty;if(-not [guid]::TryParse([string]$body.$property,[ref]$parsed)){throw 'Invalid broker UUID'}}}
    if($req.endpoint -eq 'assign_tournament_match'){$sql="select public.assign_tournament_match('$($body.tournament_match_id)','$($body.game_session_id)','$($body.match_instance_id)','$($body.server_result_reference)') as response;"}
    else{if($body.result_reason -notin @('normal','forfeit','disconnect_forfeit') -or $body.winner_participant_id -notin $tmParticipants.Values -or $body.winner_team_id){throw 'Invalid fixture result'};$meta=($body.result_metadata|ConvertTo-Json -Compress -Depth 8).Replace("'","''");$sql="select public.record_tournament_match_result('$($body.tournament_match_id)','$($body.authoritative_game_session_id)','$($body.match_instance_id)','$($body.server_result_reference)','$($body.winner_participant_id)',null,'$($body.result_reason)','$meta') as response;"}
    # Local trusted operator broker: no server credential is ever passed to Unreal's fixture process.
    $response=@(Invoke-TMSql ("begin;set local role service_role;"+$sql+"commit;"))[0].response
    $responsePath=Join-Path $tmSpool ('responses/'+$file.Name);[IO.File]::WriteAllText($responsePath,($response|ConvertTo-Json -Depth 16 -Compress),[Text.UTF8Encoding]::new($false));Remove-Item -LiteralPath $file.FullName
   }
   Start-Sleep -Milliseconds 200;$tmProcess.Refresh()
  }
  $tmProcess.WaitForExit();$report=Get-Content (Join-Path $tmRoot 'Report/index.json') -Raw|ConvertFrom-Json
  [pscustomobject]@{exit=$tmProcess.ExitCode;passed=$report.succeeded;warnings=$report.succeededWithWarnings;failed=$report.failed}|ConvertTo-Json -Compress
  Assert-TM ($tmProcess.ExitCode -eq 0 -and $report.succeeded -eq 1 -and $report.failed -eq 0 -and $report.succeededWithWarnings -eq 0) 'Unreal authoritative completion forwarding and UI refresh'
 }else{
  $sql="begin;set local role service_role;do `$`$ declare m public.tournament_matches;response jsonb;begin for m in select * from public.tournament_matches where tournament_id='$tmFour' and round_number=1 order by match_number loop perform public.assign_tournament_match(m.id,gen_random_uuid(),gen_random_uuid(),gen_random_uuid());select * into m from public.tournament_matches where id=m.id;response:=public.record_tournament_match_result(m.id,m.game_session_id,m.match_instance_id,m.server_result_reference,m.participant_a_id);end loop;select * into m from public.tournament_matches where tournament_id='$tmFour' and round_number=2;perform public.assign_tournament_match(m.id,gen_random_uuid(),gen_random_uuid(),gen_random_uuid());select * into m from public.tournament_matches where id=m.id;perform public.record_tournament_match_result(m.id,m.game_session_id,m.match_instance_id,m.server_result_reference,m.participant_a_id);end `$`$;commit;select status from public.tournaments where id='$tmFour';"
  Assert-TM (@(Invoke-TMSql $sql)[0].status -eq 'completed') 'Four-player authoritative backend completion'
 }
 # Final replay + conflict keep original stats/rewards; also resolve a real committed six-player bye bracket.
 $sql=@"
begin;set local role service_role;
do `$`$ declare m public.tournament_matches;original jsonb;replay jsonb;conflict jsonb;loser uuid;begin
 select * into m from public.tournament_matches where tournament_id='$tmFour' and round_number=2;
 select result_payload into original from dominonline_private.tournament_result_receipts where match_id=m.id;
 replay:=public.record_tournament_match_result(m.id,m.game_session_id,m.match_instance_id,m.server_result_reference,m.winner_participant_id,null,m.completion_reason,original->'metadata');
 if replay->>'duplicate'<>'true' or replay->>'accepted'<>'true' then raise exception 'live_replay_failed';end if;
 loser:=case when m.winner_participant_id=m.participant_a_id then m.participant_b_id else m.participant_a_id end;
 conflict:=public.record_tournament_match_result(m.id,m.game_session_id,m.match_instance_id,m.server_result_reference,loser,null,m.completion_reason,original->'metadata');
 if conflict->>'conflict'<>'true' or conflict->>'accepted'<>'false' then raise exception 'live_conflict_failed';end if;
end `$`$;
create function pg_temp.tm_live_finish(mid uuid) returns void language plpgsql as `$`$ declare m public.tournament_matches;begin
select * into m from public.tournament_matches where id=mid;perform public.assign_tournament_match(m.id,gen_random_uuid(),gen_random_uuid(),gen_random_uuid());select * into m from public.tournament_matches where id=mid;perform public.record_tournament_match_result(m.id,m.game_session_id,m.match_instance_id,m.server_result_reference,m.participant_a_id);end `$`$;
select pg_temp.tm_live_finish(id) from public.tournament_matches where tournament_id='$tmSix' and round_number=1 and not is_bye;
select pg_temp.tm_live_finish(id) from public.tournament_matches where tournament_id='$tmSix' and round_number=2;
select pg_temp.tm_live_finish(id) from public.tournament_matches where tournament_id='$tmSix' and round_number=3;
select public.retry_tournament_rewards('$tmFour');commit;
select (select status from public.tournaments where id='$tmFour') as status,(select champion_participant_id from public.tournaments where id='$tmFour') as champion,
(select rank from public.tournament_participants where id='$($tmParticipants['C'])') as runner_up,
(select count(*) from public.tournament_participants where tournament_id='$tmFour' and registration_status='eliminated') as eliminated,
(select count(*) from public.tournament_reward_grants where tournament_id='$tmFour') as grants,
(select coins from public.profiles where id='$($tmIds[1])') as a_coins,(select xp from public.profiles where id='$($tmIds[1])') as a_xp,
(select coins from public.profiles where id='$($tmIds[3])') as c_coins,
(select count(*) from public.player_inventory v join public.cosmetic_items i on i.id=v.item_id where i.item_key='$tmBadge' and v.user_id='$($tmIds[1])') as badges,
(select status from public.tournaments where id='$tmSix') as six_status,
(select count(*) from public.tournament_matches where tournament_id='$tmSix' and is_bye and game_session_id is null) as byes,
(select sum(wins) from public.tournament_participants where tournament_id='$tmSix') as six_wins,
(select sum(wins) from public.tournament_participants where tournament_id='$tmFour') as four_wins,
(select sum(losses) from public.tournament_participants where tournament_id='$tmFour') as four_losses,
(select count(*) from public.tournament_match_result_audit a join public.tournament_matches m on m.id=a.tournament_match_id where m.tournament_id='$tmFour' and a.source='conflict') as conflicts;
"@
 $result=@(Invoke-TMSql $sql)[0]
 Assert-TM ($result.status -eq 'completed' -and $result.champion -eq $tmParticipants['A'] -and $result.runner_up -eq 2 -and $result.eliminated -eq 3) 'A champion C second B D eliminated'
 Assert-TM ($result.grants -eq 4 -and $result.a_coins -eq 290 -and $result.a_xp -eq 25 -and $result.c_coins -eq 240 -and $result.badges -eq 1) 'Exact once Coin XP badge rewards'
 Assert-TM ($result.conflicts -eq 1 -and $result.four_wins -eq 3 -and $result.four_losses -eq 3) 'Committed exact replay and conflict preserve stats and rewards'
 Assert-TM ($result.six_status -eq 'completed' -and $result.byes -eq 2 -and $result.six_wins -eq 5) 'Six players two byes five games'
 $result|ConvertTo-Json|Set-Content (Join-Path $tmRoot 'RemoteResult.json');$tmFinished=$true
}finally{
 try{
  if($tmProcess -and -not $tmProcess.HasExited){Stop-Process -Id $tmProcess.Id;$tmProcess.WaitForExit()}
  if($tmHeaders){foreach($token in $tmTokens){try{$tmHeaders.Authorization='Bearer '+$token;$null=Invoke-TMHttp '/auth/v1/logout?scope=local' @{}}catch{}}}
  $guards=for($i=0;$i -lt 7;$i++){"(id='$($tmIds[$i])' and email='$($tmEmails[$i])' and raw_user_meta_data->>'username'='$($tmNames[$i])')"}
  $clean=@(Invoke-TMSql "begin;delete from public.tournaments where tournament_key in('$($tmKeys -join "','")') and created_by='$($tmIds[0])';delete from auth.users where $($guards -join ' or ');delete from public.cosmetic_items where item_key='$tmBadge' and metadata->>'fixture'='$tmTag';commit;select (select count(*) from auth.users where id in('$($tmIds -join "','")'))+(select count(*) from public.tournaments where tournament_key in('$($tmKeys -join "','")'))+(select count(*) from public.cosmetic_items where item_key='$tmBadge') as remaining;")[0]
  Assert-TM ($clean.remaining -eq 0) 'All guarded fixtures cleaned'
  $after=@(Invoke-TMSql $tmAdminSql)|ConvertTo-Json -Depth 12 -Compress;Assert-TM ($after -eq $tmAdminBefore) 'Real Admin unchanged'
  $sessionAfter=if(Test-Path -LiteralPath $tmSessionPath){(Get-FileHash -LiteralPath $tmSessionPath).Hash}else{$null};Assert-TM ($sessionAfter -eq $tmSessionBefore) 'Real protected session unchanged'
  $tmChecks|ConvertTo-Json|Set-Content (Join-Path $tmRoot 'Checks.json');@{passed=$tmFinished;checks=$tmChecks.Count;fixtures_remaining=$clean.remaining}|ConvertTo-Json|Set-Content (Join-Path $tmRoot 'Completion.json')
  Write-Output "Tournament match live: complete=$tmFinished; checks=$($tmChecks.Count); fixtures=$($clean.remaining)."
 }finally{
  foreach($name in @('DOMINONLINE_TEST_EMAIL','DOMINONLINE_TEST_PASSWORD','DOMINONLINE_TEST_SLOT','DOMINONLINE_TOUR_ADMIN_EMAIL','DOMINONLINE_TM_C_EMAIL','DOMINONLINE_TM_B_EMAIL','DOMINONLINE_TM_FIXTURE_ROOT')){[Environment]::SetEnvironmentVariable($name,$null,'Process')}
  $protected=Join-Path $tmProject ('Saved/Accounts/Test-'+([guid]::Parse($tmSlot).ToString('N')).ToUpperInvariant()+'.dpapi');if(Test-Path -LiteralPath $protected){Remove-Item -LiteralPath $protected}
  $tmPassword=$null;$tmHash=$null;$tmTokens=$null;$tmHeaders=$null
 }
}
