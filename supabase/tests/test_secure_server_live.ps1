param([switch]$AllowFixtureSeed,[ValidateSet('Complete','PreMatchCrash','InProgressCrash')][string]$Scenario='Complete')
$Unreal=$true
$ErrorActionPreference='Stop'
$opProject=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
Set-Location -LiteralPath $opProject
if($opProject -ne 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline' -or (Get-Content 'supabase/.temp/project-ref' -Raw).Trim() -ne 'cgrwidizrbruqaturueb'){throw 'Unexpected checkout or project'}
if(-not $AllowFixtureSeed){throw 'Disposable fixtures require -AllowFixtureSeed'}
$opRoot=Join-Path $opProject ('Saved/DedicatedServerValidation/Live')
[void](New-Item -ItemType Directory -Path $opRoot -Force)
$opChecks=New-Object 'Collections.Generic.List[string]';$opFinished=$false;$opTokens=@();$routeProcesses=@();$routeTokens=@();$routeWorker=$null;$routeCompletionClient=$null;$opHeaders=$null;$opProcess=$null
function Assert-OP([bool]$Ok,[string]$Label){if(-not $Ok){throw "Operations check failed: $Label"};$opChecks.Add($Label)}
function Invoke-OPSql([string]$Sql){$tag=[guid]::NewGuid().ToString('N');$file=Join-Path $opRoot ($tag+'.sql');try{
 [void](New-Item -ItemType File -Path $file -Force);$identity=[Security.Principal.WindowsIdentity]::GetCurrent().Name;$null=& icacls.exe $file /inheritance:r /grant:r ($identity+':F');if($LASTEXITCODE -ne 0){throw 'Could not secure fixture SQL'};[IO.File]::WriteAllText($file,$Sql,[Text.UTF8Encoding]::new($false));$old=$ErrorActionPreference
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
$opTag=[guid]::NewGuid().ToString('N');$opSlot=[guid]::NewGuid().ToString();$opIds=@(0..5|ForEach-Object{[guid]::NewGuid().ToString()});$opEmails=@(0..5|ForEach-Object{"qa-op-$_-$opTag@example.com"});$opNames=@(0..5|ForEach-Object{'op'+$_+'_'+$opTag.Substring(0,15)});$opKeys=@(('qa_op_core_'+$opTag),('qa_op_ui_'+$opTag));$opTours=@()
$opBytes=New-Object byte[] 24;$opRng=[Security.Cryptography.RandomNumberGenerator]::Create();$opRng.GetBytes($opBytes);$opPassword=[Convert]::ToBase64String($opBytes)+'aA7!';[Array]::Clear($opBytes,0,24);$opRng.Dispose()
$opSessionPath=Join-Path $opProject 'Saved/Accounts/Session.dpapi';$opSessionBefore=if(Test-Path -LiteralPath $opSessionPath){(Get-FileHash -LiteralPath $opSessionPath).Hash}else{$null}
$opAdminSql="select p.*,r.role,u.email_confirmed_at,(select jsonb_agg(v order by v.id) from public.player_inventory v where v.user_id=p.id) as inventory from public.profiles p join public.user_roles r on r.user_id=p.id join auth.users u on u.id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5';"
$opAdminBefore=@(Invoke-OPSql $opAdminSql)|ConvertTo-Json -Depth 12 -Compress
$env:DOMINONLINE_TEST_EMAIL=$opEmails[1];$env:DOMINONLINE_TEST_PASSWORD=$opPassword;$env:DOMINONLINE_TEST_SLOT=$opSlot;$env:DOMINONLINE_TOUR_ADMIN_EMAIL=$opEmails[0];$env:DOMINONLINE_OP_B_EMAIL=$opEmails[2]
try{
 $opPython='C:\Users\Senan Ehmedov\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe';$opOldPythonPath=$env:PYTHONPATH
 try{$env:PYTHONPATH=Join-Path $opProject 'Saved/RoleProgressionValidation/Live/Dependencies';$opHash64=& $opPython -c "import os,bcrypt,base64; print(base64.b64encode(bcrypt.hashpw(os.environ['DOMINONLINE_TEST_PASSWORD'].encode(),bcrypt.gensalt(rounds=12))).decode())"}finally{$env:PYTHONPATH=$opOldPythonPath}
 $opHash=[Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($opHash64.Trim()));$opHash64=$null;if($opHash.Length -ne 60){throw 'Fixture hash failed'}
 $opValues=for($i=0;$i -lt 6;$i++){"('$($opIds[$i])','00000000-0000-0000-0000-000000000000','authenticated','authenticated','$($opEmails[$i])','$opHash',now(),'','','','','{""provider"":""email"",""providers"":[""email""]}','{""username"":""$($opNames[$i])"",""display_name"":""Əməliyyat Player $i""}',false,now(),now())"}
 $opSeed="begin;with fixture as(insert into auth.users(id,instance_id,aud,role,email,encrypted_password,email_confirmed_at,confirmation_token,recovery_token,email_change_token_new,email_change,raw_app_meta_data,raw_user_meta_data,is_super_admin,created_at,updated_at) values $($opValues -join ',') returning id,email) insert into auth.identities(provider_id,user_id,identity_data,provider,last_sign_in_at,created_at,updated_at) select id::text,id,jsonb_build_object('sub',id::text,'email',email,'email_verified',true),'email',now(),now(),now() from fixture;insert into public.user_roles(user_id,role) values('$($opIds[0])','admin') on conflict(user_id) do update set role='admin';select dominonline_private.apply_coins(id,1000,'admin_grant','op-fixture:$opTag') from public.profiles where id in('$($opIds[1..4] -join "','")');commit;select count(*) as seeded from public.profiles where id in('$($opIds -join "','")');"
 Assert-OP (@(Invoke-OPSql $opSeed)[0].seeded -eq 6) 'Six disposable confirmed accounts seeded';$opHash=$null;$opValues=$null;$opSeed=$null
 $opConfig=Get-Content 'Config/DefaultAccount.ini' -Raw;$opPublishable=[regex]::Match($opConfig,'PublishableKey=(.+)').Groups[1].Value.Trim().Trim('"');$opHeaders=@{apikey=$opPublishable}
 for($i=0;$i -lt 6;$i++){try{$auth=Invoke-RestMethod -Uri 'https://cgrwidizrbruqaturueb.supabase.co/auth/v1/token?grant_type=password' -Method Post -Headers $opHeaders -ContentType 'application/json' -Body (@{email=$opEmails[$i];password=$opPassword}|ConvertTo-Json -Compress)}catch{throw 'Fixture Auth failed; details suppressed'};Assert-OP ($auth.user.id -eq $opIds[$i]) "Auth identity $i";$opTokens+=,$auth.access_token;$auth=$null}

 $key=$opKeys[0]
 $payload=@{tournament_key=$key;name='Dedicated routing fixture';description='Disposable dedicated integration';format='single_elimination';team_mode='team_2v2';registration_start=[DateTime]::UtcNow.AddMinutes(-1).ToString('o');registration_end=[DateTime]::UtcNow.AddMinutes(15).ToString('o');start_at=[DateTime]::UtcNow.AddMinutes(16).ToString('o');max_participants=8;entry_coin_cost=100;minimum_level=1;is_visible=$true}
 $tour=Invoke-OPAdmin $null 'create' $payload;$opTour=$tour.id;$opTours+=,$opTour
 $null=Invoke-OPOperations $opTour 'configure' @{check_in_required=$true;check_in_opens_at=[DateTime]::UtcNow.AddHours(1).ToString('o');check_in_closes_at=[DateTime]::UtcNow.AddHours(2).ToString('o')}
 $null=Invoke-OPAdmin $opTour 'open'
 $null=New-OPTeam $opTour 1 2 'AB Dedicated';$null=New-OPTeam $opTour 3 4 'CD Dedicated'
 $opMatch=Prepare-OPMatch $opTour
 for($i=1;$i -le 4;$i++){$null=Invoke-OPRpc $i 'check_in_to_tournament' @{tournament_id=$opTour;request_id=[guid]::NewGuid().ToString()};$null=Invoke-OPRpc $i 'mark_tournament_match_ready' @{match_id=$opMatch;request_id=[guid]::NewGuid().ToString()}}
 $env:DOMINONLINE_TEST_TOURNAMENT_ID=$opTour
 $opEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
 $workerArgs=@(('"'+(Join-Path $opProject 'tools/server_allocator.py')+'"'),'--local-development','--match-id',$opMatch,'--server-exe',('"'+$opEditor+'"'),'--editor-server','--port','7787','--timeout','420')
 if($Scenario -eq 'Complete'){$workerArgs+=@('--simulate-fixture','--fixture-completion-delay','100')}
 $routeWorker=Start-Process -FilePath (Get-Command python).Source -ArgumentList $workerArgs -PassThru -WindowStyle Hidden -RedirectStandardOutput (Join-Path $opRoot 'Allocator.log') -RedirectStandardError (Join-Path $opRoot 'Allocator-error.log');$routeWorker.EnableRaisingEvents=$true;$null=$routeWorker.Handle
 $deadline=[DateTime]::UtcNow.AddMinutes(3);$session=$null
 while([DateTime]::UtcNow -lt $deadline){
  $route=Invoke-OPRpc 0 'get_match_routing' @{tournament_match_id=$opMatch}
  if($route.session){$session=$route.session;if($session.status -eq 'ready'){break};if($session.status -in @('failed','expired')){throw 'Dedicated startup failed'}}
  if($routeWorker.HasExited){throw 'Allocator exited before server ready'};Start-Sleep -Seconds 2
 }
 Assert-OP ($session.status -eq 'ready') 'Real headless dedicated process registered'
 $sid=$session.id
 $nativeServer=@(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor-Cmd.exe'" | Where-Object {$_.CommandLine -and $_.CommandLine.Contains('-MatchSessionId='+$sid)})
 if($nativeServer.Count -ne 1){throw 'Expected exactly one native fixture server'}
 $routeServer=Get-Process -Id $nativeServer[0].ProcessId;$routeServer.EnableRaisingEvents=$true;$null=$routeServer.Handle
 function Start-RouteClient($join,[string]$TestFlag=""){
  $env:DOMINONLINE_DEV_JOIN=$join|ConvertTo-Json -Compress -Depth 8;$script:routeTokens+=,$join.join_token;$script:routeTokens+=,$join.encryption_key
  $env:DOMINONLINE_TEST_SLOT=[guid]::NewGuid().ToString()
  $args=@(('"'+(Join-Path $opProject 'Dominonline.uproject')+'"'),'-game','-NullRHI','-NoSound','-unattended','-nosplash','-nop4','-DominonlineRoutingHarness',('-SessionName=FixtureClient'),('"-abslog='+$opRoot+'/'+$join.user_id+'.log"'))
  if($TestFlag){$args+=('-'+$TestFlag)}
  $report=Join-Path $opRoot ($join.user_id+'.json');if(Test-Path -LiteralPath $report){Remove-Item -LiteralPath $report}
  try{$p=Start-Process -FilePath $opEditor -ArgumentList $args -PassThru -WindowStyle Hidden;$p.EnableRaisingEvents=$true;$null=$p.Handle;return $p}finally{$env:DOMINONLINE_DEV_JOIN=$null}
 }
 function Wait-ClientReport($uid){
  $file=Join-Path $opRoot ($uid+'.json');$until=[DateTime]::UtcNow.AddSeconds(65)
  while(-not(Test-Path -LiteralPath $file) -and [DateTime]::UtcNow -lt $until){Start-Sleep -Milliseconds 500}
  if(-not(Test-Path -LiteralPath $file)){throw 'Native client report timed out'}
  Get-Content -LiteralPath $file -Raw|ConvertFrom-Json
 }
 function Kill-FixtureServer{
  $servers=@(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor-Cmd.exe'" | Where-Object {$_.CommandLine -and $_.CommandLine.Contains('-MatchSessionId='+$sid)})
  Assert-OP ($servers.Count -eq 1) 'Exact native fixture server selected'
  Stop-Process -Id $servers[0].ProcessId
 }
 function Assert-CrashState{
  $beat=(Invoke-OPRpc 0 'get_match_routing' @{tournament_match_id=$opMatch}).session.last_heartbeat_at
  Start-Sleep -Seconds 20
  $after=(Invoke-OPRpc 0 'get_match_routing' @{tournament_match_id=$opMatch}).session.last_heartbeat_at
  Assert-OP ($beat -eq $after) 'Heartbeat stops after native kill'
  $until=[DateTime]::UtcNow.AddSeconds(80)
  while([DateTime]::UtcNow -lt $until){Start-Sleep -Seconds 10}
  $null=Invoke-OPSql 'begin;set local role service_role;select public.expire_match_sessions();commit;'
  $crash=@(Invoke-OPSql "select s.status,s.metadata,m.winner_team_id,m.winner_participant_id,m.status as match_status,(select count(*) from dominonline_private.tournament_result_receipts where match_id=m.id) as receipts,t.reward_distribution_status from public.match_sessions s join public.tournament_matches m on m.id=s.tournament_match_id join public.tournaments t on t.id=s.tournament_id where s.id='$sid';")[0]
  Assert-OP ($crash.status -eq 'failed' -and $crash.receipts -eq 0 -and -not $crash.winner_team_id -and -not $crash.winner_participant_id -and $crash.match_status -eq 'in_progress' -and $crash.reward_distribution_status -eq 'pending') 'Native crash leaves bracket unresolved and creates no winner or reward'
  $crash|ConvertTo-Json -Depth 8|Set-Content (Join-Path $opRoot 'CrashResult.json')
  return $crash
 }
 if($Scenario -eq 'PreMatchCrash'){
  $oldJoin=Invoke-OPRpc 1 'request_match_join' @{match_session_id=$sid};$oldSid=$sid
  $roster=@(Invoke-OPSql "select user_id,seat_index,team_index,participant_id,tournament_team_id from public.match_session_players where match_session_id='$sid' order by seat_index;")|ConvertTo-Json -Compress
  Kill-FixtureServer;$crash=Assert-CrashState
  Assert-OP (-not $crash.metadata.requires_review) 'Pre-game crash permits replacement'
  $replacement=@(Invoke-OPSql "begin;set local role service_role;select public.replace_pre_match_session('$sid') as session;commit;")[0].session
  Assert-OP ($replacement.id -ne $sid -and $replacement.status -eq 'requested') 'Pre-game replacement allocates a new session'
  $sid=$replacement.id
  $newRoster=@(Invoke-OPSql "select user_id,seat_index,team_index,participant_id,tournament_team_id from public.match_session_players where match_session_id='$sid' order by seat_index;")|ConvertTo-Json -Compress
  Assert-OP ($newRoster -eq $roster) 'Replacement keeps every frozen player seat and team'
  $denied=$false;try{$null=Invoke-OPRpc 1 'request_match_join' @{match_session_id=$oldSid}}catch{$denied=$true};Assert-OP $denied 'Old session join authorization revoked'
  $routeWorker=Start-Process -FilePath (Get-Command python).Source -ArgumentList $workerArgs -PassThru -WindowStyle Hidden -RedirectStandardOutput (Join-Path $opRoot 'Allocator.log') -RedirectStandardError (Join-Path $opRoot 'Allocator-error.log');$routeWorker.EnableRaisingEvents=$true;$null=$routeWorker.Handle
  $until=[DateTime]::UtcNow.AddSeconds(75)
  do{Start-Sleep -Seconds 2;$replacementState=(Invoke-OPRpc 0 'get_match_routing' @{tournament_match_id=$opMatch}).session}while($replacementState.status -ne 'ready' -and [DateTime]::UtcNow -lt $until)
  Assert-OP ($replacementState.id -eq $sid -and $replacementState.status -eq 'ready') 'Replacement native server registers with a fresh context'
  $routeProcesses+=,(Start-RouteClient $oldJoin);$report=Wait-ClientReport $oldJoin.user_id
  Assert-OP ($report.result -ne 'connected') 'Old session key cannot join replacement native server'
  $newJoin=Invoke-OPRpc 1 'request_match_join' @{match_session_id=$sid};$routeProcesses+=,(Start-RouteClient $newJoin);$report=Wait-ClientReport $newJoin.user_id
  Assert-OP ($report.result -eq 'connected' -and $report.encrypted -and $report.seat -eq $newJoin.seat_index) 'Fresh authorization joins restarted native server at preserved seat'
  $oldJoin=$null;$newJoin=$null;$opFinished=$true;return
 }
 $denied=$false;try{$null=Invoke-OPRpc 5 'request_match_join' @{match_session_id=$sid}}catch{$denied=$true};Assert-OP $denied 'Fifth user cannot obtain join token'
 $bad=Invoke-OPRpc 1 'request_match_join' @{match_session_id=$sid};$routeTokens+=,$bad.join_token;$bad.user_id=$opIds[5]
 $routeProcesses+=,(Start-RouteClient $bad)
 $fifthFile=Join-Path $opRoot ($opIds[5]+'.json');$deadline=[DateTime]::UtcNow.AddSeconds(75)
 while(-not(Test-Path -LiteralPath $fifthFile) -and [DateTime]::UtcNow -lt $deadline){Start-Sleep -Milliseconds 500}
 if(-not(Test-Path -LiteralPath $fifthFile)){throw 'Fifth native client admission timed out'}
 $fifth=Get-Content -LiteralPath $fifthFile -Raw|ConvertFrom-Json;Assert-OP ($fifth.result -eq 'denied') 'Native PreLogin rejected mismatched fifth identity'
 if($Scenario -eq 'Complete'){
  foreach($flag in @('DominonlineUnencryptedHarness','DominonlineWrongKeyHarness')){
   $probe=Invoke-OPRpc 1 'request_match_join' @{match_session_id=$sid};$p=Start-RouteClient $probe $flag;$routeProcesses+=,$p
   if($flag -eq 'DominonlineWrongKeyHarness'){
    # A wrong key cannot decrypt the challenge; observe non-admission for 12 seconds.
    Start-Sleep -Seconds 12
    $nativeFile=Join-Path $opRoot ($probe.user_id+'.json')
    $admitted=(Test-Path -LiteralPath $nativeFile) -and ((Get-Content -LiteralPath $nativeFile -Raw|ConvertFrom-Json).result -eq 'connected')
    Assert-OP (-not $admitted) 'Wrong AES key cannot reach native login'
   }else{$report=Wait-ClientReport $probe.user_id;Assert-OP ($report.result -ne 'connected') 'Unencrypted native client rejected'}
   if(-not $p.HasExited){Stop-Process -Id $p.Id;$p.WaitForExit()}
  }
 }
 $joinAssignments=@()
 for($i=1;$i -le 4;$i++){$join=Invoke-OPRpc $i 'request_match_join' @{match_session_id=$sid};$script:routeTokens+=,$join.join_token;$script:routeTokens+=,$join.encryption_key;$joinAssignments+=,@{user_id=$join.user_id;seat=$join.seat_index;team=$join.team_index};if($i -eq 1){$replayJoin=$join};$routeProcesses+=,(Start-RouteClient $join)}
 $startDeadline=[DateTime]::UtcNow.AddSeconds(75)
 do{Start-Sleep -Seconds 2;$started=(Invoke-OPRpc 0 'get_match_routing' @{tournament_match_id=$opMatch}).session}while($started.status -ne 'in_progress' -and [DateTime]::UtcNow -lt $startDeadline)
 Assert-OP ($started.status -eq 'in_progress' -and $started.connected_player_count -eq 4) 'Native encrypted four-player gameplay starts'
 foreach($assignment in $joinAssignments){$report=Wait-ClientReport $assignment.user_id;Assert-OP ($report.result -eq 'connected' -and $report.encrypted -and $report.seat -eq $assignment.seat) 'Native connection encryption and fixed seat verified'}
 if($Scenario -eq 'InProgressCrash'){
  Kill-FixtureServer;$crash=Assert-CrashState
  Assert-OP ($crash.metadata.requires_review) 'In-progress native crash requires review'
  $denied=$false;try{$null=Invoke-OPSql "begin;set local role service_role;select public.replace_pre_match_session('$sid');commit;"}catch{$denied=$true};Assert-OP $denied 'In-progress replacement denied'
  $opFinished=$true;return
 }
 $denied=$false;try{$null=Invoke-OPRpc 1 'request_match_join' @{match_session_id=$sid}}catch{$denied=$true};Assert-OP $denied 'Duplicate live connection cannot obtain a new credential'
 # Kill the actual first player's process, wait for the server's Logout ACK,
 # request a new token/key and reconnect a new native process within 120 seconds.
 $first=@($routeProcesses|Where-Object {-not $_.HasExited})[-4];Stop-Process -Id $first.Id;$first.WaitForExit()
 $until=[DateTime]::UtcNow.AddSeconds(35)
 do{Start-Sleep -Seconds 1;$routing=Invoke-OPRpc 1 'get_match_routing' @{tournament_match_id=$opMatch}}while($routing.player.assignment_status -ne 'disconnected' -and [DateTime]::UtcNow -lt $until)
 Assert-OP ($routing.player.assignment_status -eq 'disconnected') 'Native disconnect acknowledged by backend'
 $fresh=Invoke-OPRpc 1 'request_match_join' @{match_session_id=$sid}
 Assert-OP ($fresh.join_token -ne $replayJoin.join_token -and $fresh.encryption_key -ne $replayJoin.encryption_key -and $fresh.seat_index -eq $replayJoin.seat_index -and $fresh.team_index -eq $replayJoin.team_index) 'Reconnect gets fresh key and original assignment'
 $routeProcesses+=,(Start-RouteClient $fresh);$report=Wait-ClientReport $fresh.user_id
 Assert-OP ($report.result -eq 'connected' -and $report.encrypted -and $report.seat -eq $fresh.seat_index) 'Native encrypted reconnect restores the original seat'
 $deadline=[DateTime]::UtcNow.AddMinutes(3)
 do{Start-Sleep -Seconds 2;$state=(Invoke-OPRpc 0 'get_match_routing' @{tournament_match_id=$opMatch}).session;if($state.status -in @('failed','expired')){throw 'Native match session failed'}}while($state.status -ne 'completed' -and [DateTime]::UtcNow -lt $deadline)
 $serverDeadline=[DateTime]::UtcNow.AddSeconds(45);while(-not $routeServer.HasExited -and [DateTime]::UtcNow -lt $serverDeadline){Start-Sleep -Seconds 1;$routeServer.Refresh()}
 Assert-OP $routeServer.HasExited 'Server exits naturally after accepted result and completion ACK'
 $routeServer.WaitForExit();Assert-OP ($routeServer.ExitCode -eq 0) 'Native server completes with zero exit code'
 $workerDeadline=[DateTime]::UtcNow.AddSeconds(150);while(-not $routeWorker.HasExited -and [DateTime]::UtcNow -lt $workerDeadline){Start-Sleep -Seconds 1;$routeWorker.Refresh()}
 Assert-OP $routeWorker.HasExited 'Allocator finishes after acknowledged native server exit'
 $routeWorker.WaitForExit();Assert-OP ($routeWorker.ExitCode -eq 0) 'Allocator observes a successful acknowledged server exit'
 $state=@(Invoke-OPSql "select s.status,s.started_at,s.completed_at,s.connected_player_count,t.status as tournament_status,(select count(*) from dominonline_private.tournament_result_receipts where match_id='$opMatch') as receipts from public.match_sessions s join public.tournaments t on t.id=s.tournament_id where s.id='$sid';")[0]

 Assert-OP ($state.status -eq 'completed' -and $state.started_at -and $state.completed_at -and $state.receipts -eq 1 -and $state.tournament_status -eq 'completed') 'Native server completion bridge acknowledged once and bracket completed'
 for($i=1;$i -le 4;$i++){$report=Get-Content -LiteralPath (Join-Path $opRoot ($opIds[$i]+'.json')) -Raw|ConvertFrom-Json;$assignment=@($joinAssignments|Where-Object user_id -eq $opIds[$i])[0];Assert-OP ($report.result -eq 'connected' -and $report.seat -eq $assignment.seat) "Native player $i fixed seat verified"}
 Assert-OP ($state.connected_player_count -eq 4) 'Real 4/4 connection heartbeat stored'
 foreach($p in $routeProcesses){if($p -and -not $p.HasExited){Stop-Process -Id $p.Id;$p.WaitForExit()}}
 foreach($log in @(Get-ChildItem -LiteralPath $opRoot -Filter '*.log' -File;Get-ChildItem -LiteralPath (Join-Path $opProject 'Saved/DedicatedServerValidation/Allocator') -Filter '*.log' -File)){ $text=[IO.File]::ReadAllText($log.FullName);foreach($token in $routeTokens){if($text.Contains($token)){throw 'Credential detected in native log'}}}
 Assert-OP $true 'No issued join token or AES key in captured native logs'
 $state|ConvertTo-Json|Set-Content (Join-Path $opRoot 'RemoteResult.json');$joinAssignments|ConvertTo-Json|Set-Content (Join-Path $opRoot 'Assignments.json');$opFinished=$true
}finally{
 try{
  foreach($p in $routeProcesses){if($p -and -not $p.HasExited){Stop-Process -Id $p.Id;$p.WaitForExit()}}
  if($routeWorker -and -not $routeWorker.HasExited){Stop-Process -Id $routeWorker.Id;$routeWorker.WaitForExit()}
  # Stop only the exact dedicated fixture process; no generic UE process kill.
  foreach($p in @(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor-Cmd.exe'")){if($opTour -and $p.CommandLine -and $p.CommandLine.Contains('-TournamentId='+$opTour) -and $p.CommandLine.Contains('-MatchSessionId=')){Stop-Process -Id $p.ProcessId}}

  if($opHeaders){for($i=0;$i -lt $opTokens.Count;$i++){try{$null=Invoke-OPHttp $i '/auth/v1/logout?scope=local' @{}}catch{}}}
  $guards=for($i=0;$i -lt 6;$i++){"(id='$($opIds[$i])' and email='$($opEmails[$i])' and raw_user_meta_data->>'username'='$($opNames[$i])')"}
  $clean=@(Invoke-OPSql "begin;delete from public.tournaments where tournament_key in('$($opKeys -join "','")') and created_by='$($opIds[0])';delete from auth.users where $($guards -join ' or ');commit;select (select count(*) from auth.users where id in('$($opIds -join "','")'))+(select count(*) from public.tournaments where tournament_key in('$($opKeys -join "','")')) as remaining;")[0]
  Assert-OP ($clean.remaining -eq 0) 'All guarded fixtures cleaned'
  $after=@(Invoke-OPSql $opAdminSql)|ConvertTo-Json -Depth 12 -Compress;Assert-OP ($after -eq $opAdminBefore) 'Real Admin unchanged'
  $sessionAfter=if(Test-Path -LiteralPath $opSessionPath){(Get-FileHash -LiteralPath $opSessionPath).Hash}else{$null};Assert-OP ($sessionAfter -eq $opSessionBefore) 'Real protected session unchanged'
  $opChecks|ConvertTo-Json|Set-Content (Join-Path $opRoot 'Checks.json');@{passed=$opFinished;checks=$opChecks.Count;fixtures_remaining=$clean.remaining}|ConvertTo-Json|Set-Content (Join-Path $opRoot 'Completion.json')
  $evidence=Join-Path $opProject ('Saved/ProductionServerValidation/'+$Scenario);[void](New-Item -ItemType Directory -Path $evidence -Force);foreach($name in @('Checks.json','Completion.json','CrashResult.json','RemoteResult.json','Assignments.json')){$from=Join-Path $opRoot $name;if(Test-Path -LiteralPath $from){Copy-Item -LiteralPath $from -Destination $evidence -Force}}
  Write-Output "Dedicated routing live: complete=$opFinished; checks=$($opChecks.Count); fixtures=$($clean.remaining)."
 }finally{
  foreach($name in @('DOMINONLINE_TEST_EMAIL','DOMINONLINE_TEST_PASSWORD','DOMINONLINE_TEST_SLOT','DOMINONLINE_TOUR_ADMIN_EMAIL','DOMINONLINE_OP_B_EMAIL','DOMINONLINE_OP_FIXTURE_ROOT','DOMINONLINE_DEV_JOIN','DOMINONLINE_TEST_TOURNAMENT_ID')){[Environment]::SetEnvironmentVariable($name,$null,'Process')}
  $protected=Join-Path $opProject ('Saved/Accounts/Test-'+([guid]::Parse($opSlot).ToString('N')).ToUpperInvariant()+'.dpapi');if(Test-Path -LiteralPath $protected){Remove-Item -LiteralPath $protected}
  foreach($id in $opIds){$intent=Join-Path $opProject ('Saved/Accounts/TournamentOps-'+$id+'.json');if(Test-Path -LiteralPath $intent){Remove-Item -LiteralPath $intent}}
  $opPassword=$null;$opHash=$null;$opTokens=$null;$opHeaders=$null
 }
}
