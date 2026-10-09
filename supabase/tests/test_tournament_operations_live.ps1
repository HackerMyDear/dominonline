param([switch]$AllowFixtureSeed,[switch]$Unreal)
$ErrorActionPreference='Stop'
$opProject=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
Set-Location -LiteralPath $opProject
if($opProject -ne 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline' -or (Get-Content 'supabase/.temp/project-ref' -Raw).Trim() -ne 'cgrwidizrbruqaturueb'){throw 'Unexpected checkout or project'}
if(-not $AllowFixtureSeed){throw 'Disposable fixtures require -AllowFixtureSeed'}
$opRoot=Join-Path $opProject ('Saved/TournamentOperationsValidation/'+$(if($Unreal){'UnrealLive'}else{'BackendLive'}))
[void](New-Item -ItemType Directory -Path $opRoot -Force)
$opChecks=New-Object 'Collections.Generic.List[string]';$opFinished=$false;$opTokens=@();$opHeaders=$null;$opProcess=$null
function Assert-OP([bool]$Ok,[string]$Label){if(-not $Ok){throw "Operations check failed: $Label"};$opChecks.Add($Label)}
function Invoke-OPSql([string]$Sql){$tag=[guid]::NewGuid().ToString('N');$file=Join-Path $opRoot ($tag+'.sql');try{
 [IO.File]::WriteAllText($file,$Sql,[Text.UTF8Encoding]::new($false));$old=$ErrorActionPreference
 try{$ErrorActionPreference='Continue';$raw=& npx.cmd --yes supabase@2.120.0 db query --linked --file $file -o json 2> (Join-Path $opRoot ($tag+'.log'));$code=$LASTEXITCODE}finally{$ErrorActionPreference=$old}
 if($code -ne 0){throw "Fixture SQL failed; see $tag.log"};return (($raw -join "`n")|ConvertFrom-Json).rows
}finally{if(Test-Path -LiteralPath $file){Remove-Item -LiteralPath $file}}}
function Invoke-OPHttp([int]$User,[string]$Path,$Body){$opHeaders.Authorization='Bearer '+$opTokens[$User];try{return Invoke-RestMethod -Uri ('https://cgrwidizrbruqaturueb.supabase.co'+$Path) -Method Post -Headers $opHeaders -ContentType 'application/json' -Body ([Text.Encoding]::UTF8.GetBytes(($Body|ConvertTo-Json -Compress -Depth 12)))}catch{$safe='suppressed';if($Path.StartsWith('/rest/')){try{$failure=$_.ErrorDetails.Message|ConvertFrom-Json;if($failure.message -match '^tournament_[a-z_]+$'){$safe=$failure.message}elseif($failure.code -match '^[0-9A-Z]{5}$'){$safe=$failure.code}}catch{}};throw "Fixture HTTP failed at $Path; $safe"}}
function Invoke-OPRpc([int]$User,[string]$Rpc,$Body){Invoke-OPHttp $User ('/rest/v1/rpc/'+$Rpc) $Body}
function Invoke-OPAdmin($Tid,[string]$Action,$Payload=@{}){Invoke-OPRpc 0 'admin_tournament_action' @{tournament_id=$Tid;action=$Action;payload=$Payload}}
function Invoke-OPOperations($Tid,[string]$Action,$Payload=@{}){$Payload.request_id=[guid]::NewGuid().ToString();Invoke-OPRpc 0 'tournament_operations_admin' @{tournament_id=$Tid;action=$Action;payload=$Payload}}
function New-OPTeam($Tid,[int]$Captain,[int]$Partner,[string]$Name){
 $team=Invoke-OPRpc $Captain 'create_tournament_team' @{tournament_id=$Tid;team_name=$Name;request_id=[guid]::NewGuid().ToString()}
 $invite=Invoke-OPRpc $Captain 'invite_tournament_teammate' @{team_id=$team.team_id;username=$opNames[$Partner];request_id=[guid]::NewGuid().ToString()}
 $accepted=Invoke-OPRpc $Partner 'respond_to_team_invitation' @{invitation_id=$invite.invitation_id;accept=$true}
 Assert-OP ($accepted.status -eq 'accepted') "$Name real invite accepted"
 $body=@{team_id=$team.team_id;request_id=[guid]::NewGuid().ToString()};$reg=Invoke-OPRpc $Captain 'register_team_for_tournament' $body;$again=Invoke-OPRpc $Captain 'register_team_for_tournament' $body
 Assert-OP ($again.duplicate -eq $true) "$Name registration exact replay"
 return $team.team_id
}
function Prepare-OPMatch($Tid){
 $null=Invoke-OPAdmin $Tid 'close'
 $null=Invoke-OPRpc 0 'generate_tournament_bracket' @{tournament_id=$Tid}
 # Fixture clock only: scoped to the generated UUID, key and disposable creator; never touches match/results.
 $null=Invoke-OPSql "update public.tournaments set registration_start=now()-interval '2 hour',registration_end=now()-interval '1 hour',start_at=now()-interval '1 minute' where id='$Tid' and tournament_key in('$($opKeys -join "','")') and created_by='$($opIds[0])';"
 $null=Invoke-OPAdmin $Tid 'start'
 $null=Invoke-OPOperations $Tid 'open_check_in' @{closes_at=[DateTime]::UtcNow.AddMinutes(30).ToString('o')}
 $detail=Invoke-OPRpc 0 'get_tournament_details' @{tournament_id=$Tid};$match=@($detail.matches)[0].id
 $null=Invoke-OPOperations $Tid 'schedule' @{match_id=$match;scheduled_at=[DateTime]::UtcNow.AddSeconds(-1).ToString('o');ready_window_opens_at=[DateTime]::UtcNow.AddMinutes(-1).ToString('o');ready_deadline_at=[DateTime]::UtcNow.AddMinutes(20).ToString('o');grace_deadline_at=[DateTime]::UtcNow.AddMinutes(25).ToString('o')}
 return $match
}
$opTag=[guid]::NewGuid().ToString('N');$opSlot=[guid]::NewGuid().ToString();$opIds=@(0..4|ForEach-Object{[guid]::NewGuid().ToString()});$opEmails=@(0..4|ForEach-Object{"qa-op-$_-$opTag@example.com"});$opNames=@(0..4|ForEach-Object{'op'+$_+'_'+$opTag.Substring(0,15)});$opKeys=@(('qa_op_core_'+$opTag),('qa_op_ui_'+$opTag));$opTours=@()
$opBytes=New-Object byte[] 24;$opRng=[Security.Cryptography.RandomNumberGenerator]::Create();$opRng.GetBytes($opBytes);$opPassword=[Convert]::ToBase64String($opBytes)+'aA7!';[Array]::Clear($opBytes,0,24);$opRng.Dispose()
$opSessionPath=Join-Path $opProject 'Saved/Accounts/Session.dpapi';$opSessionBefore=if(Test-Path -LiteralPath $opSessionPath){(Get-FileHash -LiteralPath $opSessionPath).Hash}else{$null}
$opAdminSql="select p.*,r.role,u.email_confirmed_at,(select jsonb_agg(v order by v.id) from public.player_inventory v where v.user_id=p.id) as inventory from public.profiles p join public.user_roles r on r.user_id=p.id join auth.users u on u.id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5';"
$opAdminBefore=@(Invoke-OPSql $opAdminSql)|ConvertTo-Json -Depth 12 -Compress
$env:DOMINONLINE_TEST_EMAIL=$opEmails[1];$env:DOMINONLINE_TEST_PASSWORD=$opPassword;$env:DOMINONLINE_TEST_SLOT=$opSlot;$env:DOMINONLINE_TOUR_ADMIN_EMAIL=$opEmails[0];$env:DOMINONLINE_OP_B_EMAIL=$opEmails[2]
try{
 $opPython='C:\Users\Senan Ehmedov\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe';$opOldPythonPath=$env:PYTHONPATH
 try{$env:PYTHONPATH=Join-Path $opProject 'Saved/RoleProgressionValidation/Live/Dependencies';$opHash64=& $opPython -c "import os,bcrypt,base64; print(base64.b64encode(bcrypt.hashpw(os.environ['DOMINONLINE_TEST_PASSWORD'].encode(),bcrypt.gensalt(rounds=12))).decode())"}finally{$env:PYTHONPATH=$opOldPythonPath}
 $opHash=[Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($opHash64.Trim()));$opHash64=$null;if($opHash.Length -ne 60){throw 'Fixture hash failed'}
 $opValues=for($i=0;$i -lt 5;$i++){"('$($opIds[$i])','00000000-0000-0000-0000-000000000000','authenticated','authenticated','$($opEmails[$i])','$opHash',now(),'','','','','{""provider"":""email"",""providers"":[""email""]}','{""username"":""$($opNames[$i])"",""display_name"":""Əməliyyat Player $i""}',false,now(),now())"}
 $opSeed="begin;with fixture as(insert into auth.users(id,instance_id,aud,role,email,encrypted_password,email_confirmed_at,confirmation_token,recovery_token,email_change_token_new,email_change,raw_app_meta_data,raw_user_meta_data,is_super_admin,created_at,updated_at) values $($opValues -join ',') returning id,email) insert into auth.identities(provider_id,user_id,identity_data,provider,last_sign_in_at,created_at,updated_at) select id::text,id,jsonb_build_object('sub',id::text,'email',email,'email_verified',true),'email',now(),now(),now() from fixture;insert into public.user_roles(user_id,role) values('$($opIds[0])','admin') on conflict(user_id) do update set role='admin';select dominonline_private.apply_coins(id,1000,'admin_grant','op-fixture:$opTag') from public.profiles where id in('$($opIds[1..4] -join "','")');commit;select count(*) as seeded from public.profiles where id in('$($opIds -join "','")');"
 Assert-OP (@(Invoke-OPSql $opSeed)[0].seeded -eq 5) 'Five disposable confirmed accounts seeded';$opHash=$null;$opValues=$null;$opSeed=$null
 $opConfig=Get-Content 'Config/DefaultAccount.ini' -Raw;$opPublishable=[regex]::Match($opConfig,'PublishableKey=(.+)').Groups[1].Value.Trim().Trim('"');$opHeaders=@{apikey=$opPublishable}
 for($i=0;$i -lt 5;$i++){try{$auth=Invoke-RestMethod -Uri 'https://cgrwidizrbruqaturueb.supabase.co/auth/v1/token?grant_type=password' -Method Post -Headers $opHeaders -ContentType 'application/json' -Body (@{email=$opEmails[$i];password=$opPassword}|ConvertTo-Json -Compress)}catch{throw 'Fixture Auth failed; details suppressed'};Assert-OP ($auth.user.id -eq $opIds[$i]) "Auth identity $i";$opTokens+=,$auth.access_token;$auth=$null}
 foreach($key in $opKeys){
  $payload=@{tournament_key=$key;name=$(if($key -eq $opKeys[0]){'Live Operational 2v2'}else{'İki nəfərlik canlı turnir'});description='Team/check-in/scheduling fixture';format='single_elimination';team_mode='team_2v2';registration_start=[DateTime]::UtcNow.AddMinutes(-1).ToString('o');registration_end=[DateTime]::UtcNow.AddMinutes(15).ToString('o');start_at=[DateTime]::UtcNow.AddMinutes(16).ToString('o');max_participants=8;entry_coin_cost=100;minimum_level=1;is_visible=$true}
  $tid=(Invoke-OPAdmin $null 'create' $payload).id;$opTours+=,$tid
  $null=Invoke-OPOperations $tid 'configure' @{team_entry_fee_policy='per_player';check_in_required=$true;check_in_opens_at=[DateTime]::UtcNow.AddHours(1).ToString('o');check_in_closes_at=[DateTime]::UtcNow.AddHours(2).ToString('o');no_show_policy='manual_admin'}
  $null=Invoke-OPAdmin $tid 'open'
 }
 $opCore=$opTours[0];$opUI=$opTours[1]
 $null=New-OPTeam $opCore 1 2 'Team AB';$null=New-OPTeam $opCore 3 4 'Team CD'
 $coins=@(Invoke-OPSql "select bool_and(coins=900) as exact from public.profiles where id in('$($opIds[1..4] -join "','")');")[0];Assert-OP ($coins.exact) 'Per-player 100 fee once; all balances900'
 $opMatch=Prepare-OPMatch $opCore
 $locked=@(Invoke-OPSql "select count(*) as locked from public.tournament_teams where tournament_id='$opCore' and status='locked';")[0];Assert-OP ($locked.locked -eq 2) 'Two exact rosters locked after close'
 for($i=1;$i -le 4;$i++){$body=@{tournament_id=$opCore;request_id=[guid]::NewGuid().ToString()};$check=Invoke-OPRpc $i 'check_in_to_tournament' $body;$replay=Invoke-OPRpc $i 'check_in_to_tournament' $body;Assert-OP ($check.checked_in -and $replay.duplicate) "Player$i check-in replay";$ready=Invoke-OPRpc $i 'mark_tournament_match_ready' @{match_id=$opMatch;request_id=[guid]::NewGuid().ToString()};Assert-OP ($ready.player_ready) "Player$i own ready"}
 $launch=@(Invoke-OPSql "begin;set local role service_role;select public.process_tournament_operations();select public.process_tournament_operations();select public.can_launch_tournament_match('$opMatch') as response;commit;")[0].response
 Assert-OP ($launch.can_launch -and $launch.ready_count -eq 4) 'Trusted four-player launch eligibility'
 $state=@(Invoke-OPSql "select m.status,m.game_session_id,(select sum(wins+losses) from public.tournament_participants where tournament_id=m.tournament_id) as stats,(select count(*) from public.player_notifications where tournament_id=m.tournament_id) as notices,(select count(*) from (select user_id,dedupe_key from public.player_notifications where tournament_id=m.tournament_id group by user_id,dedupe_key having count(*)>1) x) as duplicates from public.tournament_matches m where id='$opMatch';")[0]
 Assert-OP ($state.status -eq 'ready' -and -not $state.game_session_id -and $state.stats -eq 0 -and $state.notices -gt 0 -and $state.duplicates -eq 0) 'No game assignment/result; durable notices exactly once'
 if($Unreal){
  $opSpool=Join-Path $opRoot $opTag;[void](New-Item -ItemType Directory -Path (Join-Path $opSpool 'requests') -Force);[void](New-Item -ItemType Directory -Path (Join-Path $opSpool 'responses') -Force)
  @{tournament_id=$opUI;partner_username=$opNames[2];users=@{A=$opIds[1];B=$opIds[2];C=$opIds[3];D=$opIds[4]}}|ConvertTo-Json -Depth 8|Set-Content (Join-Path $opSpool 'Fixture.json') -Encoding UTF8
  $env:DOMINONLINE_OP_FIXTURE_ROOT=$opSpool
  $opEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
  $opArgs=@(('"'+(Join-Path $opProject 'Dominonline.uproject')+'"'),'-game','-windowed','-ResX=1280','-ResY=720','-NoScreenMessages','-unattended','-nop4','-nosplash','"-ExecCmds=Automation RunTests Dominonline.Tournament.Live.Operations"','"-TestExit=Automation Test Queue Empty"',('"-ReportExportPath='+$opRoot+'/Report"'),('"-abslog='+$opRoot+'/Live.log"'))
  $opProcess=Start-Process -FilePath $opEditor -ArgumentList $opArgs -PassThru -WindowStyle Hidden -RedirectStandardOutput (Join-Path $opRoot 'Launcher.log') -RedirectStandardError (Join-Path $opRoot 'Launcher-error.log')
  $opProcess.EnableRaisingEvents=$true;$opProcessHandle=$opProcess.Handle;$opDeadline=[DateTime]::UtcNow.AddMinutes(9);$opPrepared=$false;$opUIMatch=$null
  while(-not $opProcess.HasExited){
   if([DateTime]::UtcNow -gt $opDeadline){Stop-Process -Id $opProcess.Id;throw 'Unreal fixture deadline exceeded'}
   foreach($file in @(Get-ChildItem -LiteralPath (Join-Path $opSpool 'requests') -Filter '*.json' -File)){
    $req=Get-Content -LiteralPath $file.FullName -Raw|ConvertFrom-Json
    if($req.tournament_id -ne $opUI -or $req.action -notin @('prepare_ui_fixture','eligibility_only')){throw 'Broker rejected nonfixture request'}
    if($req.action -eq 'prepare_ui_fixture'){
     if(-not $opPrepared){$null=New-OPTeam $opUI 3 4 'CD Qonaqlar';$opUIMatch=Prepare-OPMatch $opUI;for($i=3;$i -le 4;$i++){$null=Invoke-OPRpc $i 'check_in_to_tournament' @{tournament_id=$opUI;request_id=[guid]::NewGuid().ToString()};$null=Invoke-OPRpc $i 'mark_tournament_match_ready' @{match_id=$opUIMatch;request_id=[guid]::NewGuid().ToString()}};$opPrepared=$true}
     $response=@{prepared=$true;match_id=$opUIMatch}
    }else{
     if(-not $opPrepared -or $req.match_id -ne $opUIMatch){throw 'Broker rejected match'}
     $response=@(Invoke-OPSql "begin;set local role service_role;select public.can_launch_tournament_match('$opUIMatch') as response;commit;")[0].response
     Assert-OP ($response.can_launch -and $response.ready_count -eq 4) 'Unreal all4 ready trusted eligibility'
    }
    [IO.File]::WriteAllText((Join-Path $opSpool ('responses/'+$file.Name)),($response|ConvertTo-Json -Depth 16 -Compress),[Text.UTF8Encoding]::new($false));Remove-Item -LiteralPath $file.FullName
   }
   Start-Sleep -Milliseconds 200;$opProcess.Refresh()
  }
  $opProcess.WaitForExit();$report=Get-Content (Join-Path $opRoot 'Report/index.json') -Raw|ConvertFrom-Json
  [pscustomobject]@{exit=$opProcess.ExitCode;passed=$report.succeeded;warnings=$report.succeededWithWarnings;failed=$report.failed}|ConvertTo-Json -Compress
  Assert-OP ($opProcess.ExitCode -eq 0 -and $report.succeeded -eq 1 -and $report.failed -eq 0 -and $report.succeededWithWarnings -eq 0) 'Rendered Unreal operations integration'
  $untouched=@(Invoke-OPSql "select count(*) as games,sum(wins+losses) as stats from public.tournament_participants where tournament_id='$opUI';")[0];Assert-OP ($untouched.games -eq 4 -and $untouched.stats -eq 0) 'UI fixture four players no invented results'
 }
 $state|ConvertTo-Json|Set-Content (Join-Path $opRoot 'RemoteResult.json');$opFinished=$true
}finally{
 try{
  if($opProcess -and -not $opProcess.HasExited){Stop-Process -Id $opProcess.Id;$opProcess.WaitForExit()}
  if($opHeaders){for($i=0;$i -lt $opTokens.Count;$i++){try{$null=Invoke-OPHttp $i '/auth/v1/logout?scope=local' @{}}catch{}}}
  $guards=for($i=0;$i -lt 5;$i++){"(id='$($opIds[$i])' and email='$($opEmails[$i])' and raw_user_meta_data->>'username'='$($opNames[$i])')"}
  $clean=@(Invoke-OPSql "begin;delete from public.tournaments where tournament_key in('$($opKeys -join "','")') and created_by='$($opIds[0])';delete from auth.users where $($guards -join ' or ');commit;select (select count(*) from auth.users where id in('$($opIds -join "','")'))+(select count(*) from public.tournaments where tournament_key in('$($opKeys -join "','")')) as remaining;")[0]
  Assert-OP ($clean.remaining -eq 0) 'All guarded fixtures cleaned'
  $after=@(Invoke-OPSql $opAdminSql)|ConvertTo-Json -Depth 12 -Compress;Assert-OP ($after -eq $opAdminBefore) 'Real Admin unchanged'
  $sessionAfter=if(Test-Path -LiteralPath $opSessionPath){(Get-FileHash -LiteralPath $opSessionPath).Hash}else{$null};Assert-OP ($sessionAfter -eq $opSessionBefore) 'Real protected session unchanged'
  $opChecks|ConvertTo-Json|Set-Content (Join-Path $opRoot 'Checks.json');@{passed=$opFinished;checks=$opChecks.Count;fixtures_remaining=$clean.remaining}|ConvertTo-Json|Set-Content (Join-Path $opRoot 'Completion.json')
  Write-Output "Tournament operations live: complete=$opFinished; checks=$($opChecks.Count); fixtures=$($clean.remaining)."
 }finally{
  foreach($name in @('DOMINONLINE_TEST_EMAIL','DOMINONLINE_TEST_PASSWORD','DOMINONLINE_TEST_SLOT','DOMINONLINE_TOUR_ADMIN_EMAIL','DOMINONLINE_OP_B_EMAIL','DOMINONLINE_OP_FIXTURE_ROOT')){[Environment]::SetEnvironmentVariable($name,$null,'Process')}
  $protected=Join-Path $opProject ('Saved/Accounts/Test-'+([guid]::Parse($opSlot).ToString('N')).ToUpperInvariant()+'.dpapi');if(Test-Path -LiteralPath $protected){Remove-Item -LiteralPath $protected}
  foreach($id in $opIds){$intent=Join-Path $opProject ('Saved/Accounts/TournamentOps-'+$id+'.json');if(Test-Path -LiteralPath $intent){Remove-Item -LiteralPath $intent}}
  $opPassword=$null;$opHash=$null;$opTokens=$null;$opHeaders=$null
 }
}
