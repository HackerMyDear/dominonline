param([switch]$AllowFixtureSeed,[switch]$Unreal)
$ErrorActionPreference='Stop'
$taskProject=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
Set-Location -LiteralPath $taskProject
if($taskProject -ne 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline' -or (Get-Content supabase/.temp/project-ref -Raw).Trim() -ne 'cgrwidizrbruqaturueb'){throw 'Unexpected linked project'}
if(-not $AllowFixtureSeed){throw 'Pass -AllowFixtureSeed for two disposable Auth accounts'}
$taskOutput=Join-Path $taskProject ('Saved/GiftingValidation/'+$(if($Unreal){'UnrealLive'}else{'HttpLive'}))
[void](New-Item -ItemType Directory -Force -Path $taskOutput)
$taskChecks=New-Object 'Collections.Generic.List[string]'
$taskFinished=$false
function Assert-Gift([bool]$Ok,[string]$Label){if(-not $Ok){throw "Gift check failed: $Label"};$taskChecks.Add($Label)}
function Invoke-GiftSql([string]$Sql){
 $taskQueryTag=[guid]::NewGuid().ToString('N');$taskQuery=Join-Path $taskOutput ($taskQueryTag+'.sql')
 try{
  [IO.File]::WriteAllText($taskQuery,$Sql,(New-Object Text.UTF8Encoding $false))
  $taskOldAction=$ErrorActionPreference
  try{$ErrorActionPreference='Continue';$taskRaw=& npx.cmd --yes supabase@2.120.0 db query --linked --file $taskQuery -o json 2> (Join-Path $taskOutput ($taskQueryTag+'.log'));$taskExit=$LASTEXITCODE}finally{$ErrorActionPreference=$taskOldAction}
  if($taskExit -ne 0){throw 'Fixture SQL failed; inspect ignored log'}
  return (($taskRaw -join "`n")|ConvertFrom-Json).rows
 }finally{if(Test-Path -LiteralPath $taskQuery){Remove-Item -LiteralPath $taskQuery}}
}
$taskA=[guid]::NewGuid().ToString();$taskB=[guid]::NewGuid().ToString();$taskTag=[guid]::NewGuid().ToString('N');$taskSlot=[guid]::NewGuid().ToString()
$taskEmailA="qa-gift-a-$taskTag@example.com";$taskEmailB="qa-gift-b-$taskTag@example.com"
$taskUserA='ga_'+$taskTag.Substring(0,16);$taskUserB='gb_'+$taskTag.Substring(0,16)
$taskBytes=New-Object byte[] 24;$taskRng=[Security.Cryptography.RandomNumberGenerator]::Create();$taskRng.GetBytes($taskBytes)
$taskPassword=[Convert]::ToBase64String($taskBytes)+'aA7!';[Array]::Clear($taskBytes,0,24);$taskRng.Dispose()
$taskSessionPath=Join-Path $taskProject 'Saved/Accounts/Session.dpapi'
$taskSessionBefore=if(Test-Path -LiteralPath $taskSessionPath){(Get-FileHash -LiteralPath $taskSessionPath).Hash}else{$null}
$taskAdminSql="select p.*,r.role,u.email_confirmed_at,(select jsonb_agg(v) from public.player_inventory v where v.user_id=p.id) as inventory from public.profiles p join public.user_roles r on r.user_id=p.id join auth.users u on u.id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5'"
$taskAdminBefore=@(Invoke-GiftSql $taskAdminSql)|ConvertTo-Json -Depth 10 -Compress
$env:DOMINONLINE_TEST_EMAIL=$taskEmailA;$env:DOMINONLINE_TEST_PASSWORD=$taskPassword;$env:DOMINONLINE_TEST_SLOT=$taskSlot
$env:DOMINONLINE_GIFT_EMAIL_B=$taskEmailB;$env:DOMINONLINE_GIFT_PASSWORD_B=$taskPassword;$env:DOMINONLINE_GIFT_USERNAME_B=$taskUserB
try{
 $taskPython='C:\Users\Senan Ehmedov\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe';$taskOldPath=$env:PYTHONPATH
 try{$env:PYTHONPATH=Join-Path $taskProject 'Saved/RoleProgressionValidation/Live/Dependencies';$taskHash64=& $taskPython -c "import os,bcrypt,base64; print(base64.b64encode(bcrypt.hashpw(os.environ['DOMINONLINE_TEST_PASSWORD'].encode(),bcrypt.gensalt(rounds=12))).decode())"}finally{$env:PYTHONPATH=$taskOldPath}
 $taskHash=[Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($taskHash64.Trim()));$taskHash64=$null
 if($taskHash.Length -ne 60 -or -not $taskHash.StartsWith('$2b$12$')){throw 'Fixture hashing failed'}
 $taskSeed=@"
begin;
with fixture as (
 insert into auth.users(id,instance_id,aud,role,email,encrypted_password,email_confirmed_at,confirmation_token,recovery_token,email_change_token_new,email_change,raw_app_meta_data,raw_user_meta_data,is_super_admin,created_at,updated_at)
 values('$taskA','00000000-0000-0000-0000-000000000000','authenticated','authenticated','$taskEmailA','$taskHash',now(),'','','','','{"provider":"email","providers":["email"]}','{"username":"$taskUserA","display_name":"Hədiyyə göndərən"}',false,now(),now()),
 ('$taskB','00000000-0000-0000-0000-000000000000','authenticated','authenticated','$taskEmailB','$taskHash',now(),'','','','','{"provider":"email","providers":["email"]}','{"username":"$taskUserB","display_name":"Əhməd · Alıcı"}',false,now(),now()) returning id,email)
insert into auth.identities(provider_id,user_id,identity_data,provider,last_sign_in_at,created_at,updated_at)
 select id::text,id,jsonb_build_object('sub',id::text,'email',email,'email_verified',true,'phone_verified',false),'email',now(),now(),now() from fixture;
select dominonline_private.apply_xp('$taskA',400,'admin_grant','gift-fixture:$taskTag');
select dominonline_private.apply_coins('$taskA',3000,'admin_grant','gift-fixture:$taskTag');
commit;
select count(*) as seeded from public.profiles where id in('$taskA','$taskB');
"@
 Assert-Gift (@(Invoke-GiftSql $taskSeed)[0].seeded -eq 2) 'Two confirmed disposable Auth fixtures seeded'
 $taskHash=$null;$taskSeed=$null
 if($Unreal){
  $taskEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
  $taskArguments=@(('"'+(Join-Path $taskProject 'Dominonline.uproject')+'"'),'-game','-windowed','-ResX=1280','-ResY=720','-NoScreenMessages','-unattended','-nop4','-nosplash','"-ExecCmds=Automation RunTests Dominonline.Gift.Live.TwoPlayers"','"-TestExit=Automation Test Queue Empty"',('"-ReportExportPath='+$taskOutput+'/Report"'),('"-abslog='+$taskOutput+'/Live.log"'))
  $taskProcess=Start-Process -FilePath $taskEditor -ArgumentList $taskArguments -WindowStyle Hidden -PassThru -Wait -RedirectStandardOutput (Join-Path $taskOutput 'Launcher.log') -RedirectStandardError (Join-Path $taskOutput 'Launcher-error.log')
  if($taskProcess.ExitCode -ne 0){throw 'Unreal live gifting failed'}
  $taskReport=Get-Content (Join-Path $taskOutput 'Report/index.json') -Raw|ConvertFrom-Json
  Assert-Gift ($taskReport.failed -eq 0 -and $taskReport.succeeded -eq 1) 'Unreal live A/B gift flow and eight screenshots'
 }else{
  $taskConfig=Get-Content Config/DefaultAccount.ini -Raw;$taskKey=[regex]::Match($taskConfig,'PublishableKey=(.+)').Groups[1].Value.Trim().Trim('"')
  $taskUrl='https://cgrwidizrbruqaturueb.supabase.co';$taskHeaders=@{apikey=$taskKey}
  function Invoke-GiftHttp([string]$Path,$Body){try{return Invoke-RestMethod -Uri ($taskUrl+$Path) -Method Post -Headers $taskHeaders -ContentType 'application/json' -Body ([Text.Encoding]::UTF8.GetBytes(($Body|ConvertTo-Json -Compress)))}catch{throw ('Live HTTP failed at '+$Path+'; session response suppressed')}}
  function Assert-GiftRejected($Body,[string]$Code){
   try{$null=Invoke-RestMethod -Uri ($taskUrl+'/rest/v1/rpc/gift_cosmetic') -Method Post -Headers $taskHeaders -ContentType 'application/json' -Body ($Body|ConvertTo-Json -Compress);throw 'Unexpected successful gift'}
   catch{if($_.ErrorDetails.Message){$taskFailure=$_.ErrorDetails.Message|ConvertFrom-Json;Assert-Gift ($taskFailure.message -eq $Code) $Code}else{throw 'Expected gift rejection absent'}}
  }
  $taskAuthA=Invoke-GiftHttp '/auth/v1/token?grant_type=password' @{email=$taskEmailA;password=$taskPassword};Assert-Gift ($taskAuthA.user.id -eq $taskA) 'A own Auth UUID'
  $taskHeaders.Authorization='Bearer '+$taskAuthA.access_token
  $taskLookup=Invoke-GiftHttp '/rest/v1/rpc/lookup_gift_recipient' @{exact_username=$taskUserB.ToUpperInvariant()}
  $taskLookup=@($taskLookup | ForEach-Object {$_})
  $taskLookup|ConvertTo-Json -Depth 4|Set-Content (Join-Path $taskOutput 'Lookup.json')
  Assert-Gift ($taskLookup.Count -eq 1 -and $taskLookup[0].user_id -eq $taskB -and $taskLookup[0].level -eq 1 -and @($taskLookup[0].PSObject.Properties).Count -eq 4) 'Exact case insensitive lookup only minimal public identity'
  $taskRequest=[guid]::NewGuid().ToString();$taskBody=@{recipient_username=$taskUserB;cosmetic_key='name_gold';gift_reference=$taskRequest;gift_message='Təbriklər!'}
  Add-Type -AssemblyName System.Net.Http;$taskClient=New-Object Net.Http.HttpClient
  try{
   $taskClient.DefaultRequestHeaders.Add('apikey',$taskKey);$taskClient.DefaultRequestHeaders.Add('Authorization',$taskHeaders.Authorization)
   $taskJson=$taskBody|ConvertTo-Json -Compress;$taskContentA=New-Object Net.Http.StringContent($taskJson,[Text.Encoding]::UTF8,'application/json');$taskContentB=New-Object Net.Http.StringContent($taskJson,[Text.Encoding]::UTF8,'application/json')
   $taskCallA=$taskClient.PostAsync(($taskUrl+'/rest/v1/rpc/gift_cosmetic'),$taskContentA);$taskCallB=$taskClient.PostAsync(($taskUrl+'/rest/v1/rpc/gift_cosmetic'),$taskContentB)
   $taskResponseA=$taskCallA.GetAwaiter().GetResult();$taskResponseB=$taskCallB.GetAwaiter().GetResult()
   if(-not $taskResponseA.IsSuccessStatusCode -or -not $taskResponseB.IsSuccessStatusCode){throw 'Concurrent gift failed'}
   $taskPair=@(($taskResponseA.Content.ReadAsStringAsync().GetAwaiter().GetResult()|ConvertFrom-Json),($taskResponseB.Content.ReadAsStringAsync().GetAwaiter().GetResult()|ConvertFrom-Json))
   Assert-Gift (@($taskPair|Where-Object {$_.duplicate}).Count -eq 1 -and @($taskPair|Where-Object {-not $_.duplicate}).Count -eq 1 -and $taskPair[0].gift_id -eq $taskPair[1].gift_id) 'Concurrent UUID one completion one replay'
   $taskReceipt=$taskPair[0];Assert-Gift ($taskReceipt.coin_cost -eq 1000 -and $taskReceipt.coin_balance -eq 2000) 'Exact 1000 debit and 2000 receipt'
  }finally{if($taskResponseA){$taskResponseA.Dispose()};if($taskResponseB){$taskResponseB.Dispose()};$taskClient.Dispose();$taskContentA=$null;$taskContentB=$null}
  $taskSent=Invoke-GiftHttp '/rest/v1/rpc/get_my_gifts' @{};Assert-Gift ($taskSent.gifts.Count -eq 1 -and -not $taskSent.gifts[0].is_received) 'A sent history'
  Assert-GiftRejected @{recipient_username=$taskUserA;cosmetic_key='name_gold';gift_reference=[guid]::NewGuid().ToString()} 'gift_self_denied'
  Assert-GiftRejected @{recipient_username=$taskUserB;cosmetic_key='name_gold';gift_reference=[guid]::NewGuid().ToString()} 'gift_already_owned'
  Assert-GiftRejected @{recipient_username=$taskUserB;cosmetic_key='name_standard';gift_reference=[guid]::NewGuid().ToString()} 'gift_not_giftable'
  $null=Invoke-GiftHttp '/auth/v1/logout?scope=local' @{};$taskHeaders.Remove('Authorization')
  $taskAuthA=Invoke-GiftHttp '/auth/v1/token?grant_type=password' @{email=$taskEmailA;password=$taskPassword};$taskHeaders.Authorization='Bearer '+$taskAuthA.access_token
  Assert-Gift ((Invoke-GiftHttp '/rest/v1/rpc/gift_cosmetic' $taskBody).duplicate) 'Fresh Auth login original request replay'
  $null=Invoke-GiftHttp '/auth/v1/logout?scope=local' @{};$taskHeaders.Remove('Authorization');$taskAuthA=$null
  $taskAuthB=Invoke-GiftHttp '/auth/v1/token?grant_type=password' @{email=$taskEmailB;password=$taskPassword};$taskHeaders.Authorization='Bearer '+$taskAuthB.access_token
  $taskOwned=Invoke-GiftHttp '/rest/v1/rpc/get_my_cosmetics' @{};Assert-Gift ($taskOwned.owned.Count -eq 2 -and @($taskOwned.owned|Where-Object {$_.acquisition_source -eq 'gift'}).Count -eq 1) 'B exact gift ownership'
  $taskReceived=Invoke-GiftHttp '/rest/v1/rpc/get_my_gifts' @{};Assert-Gift ($taskReceived.gifts.Count -eq 1 -and $taskReceived.gifts[0].is_received -and $taskReceived.unread_count -eq 1) 'B received history unread notification'
  Assert-GiftRejected @{recipient_username=$taskUserA;cosmetic_key='name_gold';gift_reference=[guid]::NewGuid().ToString()} 'gift_level_required'
  Assert-GiftRejected @{recipient_username=$taskUserA;cosmetic_key='drink_classic_tea';gift_reference=[guid]::NewGuid().ToString()} 'gift_insufficient_coins'
  $null=Invoke-GiftHttp '/auth/v1/logout?scope=local' @{};$taskHeaders.Remove('Authorization')
  $taskAuthB=Invoke-GiftHttp '/auth/v1/token?grant_type=password' @{email=$taskEmailB;password=$taskPassword};$taskHeaders.Authorization='Bearer '+$taskAuthB.access_token
  Assert-Gift ((Invoke-GiftHttp '/rest/v1/rpc/get_my_cosmetics' @{}).owned.Count -eq 2) 'B relogin ownership persists'
  $null=Invoke-GiftHttp '/rest/v1/rpc/mark_gift_read' @{gift_id=$taskReceipt.gift_id};Assert-Gift ((Invoke-GiftHttp '/rest/v1/rpc/get_my_gifts' @{}).unread_count -eq 0) 'B own read marker'
  $null=Invoke-GiftHttp '/auth/v1/logout?scope=local' @{};$taskAuthB=$null;$taskHeaders=$null
 }
 $taskRemote=@(Invoke-GiftSql "select (select coins from public.profiles where id='$taskA') as sender_balance,(select level from public.profiles where id='$taskB') as recipient_level,(select count(*) from public.gift_transactions where sender_user_id='$taskA') as gifts,(select count(*) from public.coin_transactions where user_id='$taskA' and source='purchase') as debits,(select count(*) from public.player_inventory where user_id='$taskB') as recipient_owned,(select count(*) from public.player_inventory where user_id='$taskA') as sender_owned;")
 $taskExpectedBalance=if($Unreal){1000}else{2000};$taskExpectedDebits=if($Unreal){2}else{1};$taskExpectedSenderOwned=if($Unreal){2}else{1}
 Assert-Gift ($taskRemote[0].sender_balance -eq $taskExpectedBalance -and $taskRemote[0].gifts -eq 1 -and $taskRemote[0].debits -eq $taskExpectedDebits -and $taskRemote[0].recipient_owned -eq 2 -and $taskRemote[0].sender_owned -eq $taskExpectedSenderOwned -and $taskRemote[0].recipient_level -eq 1) 'Remote exact gift debit and ownership; Unreal also confirms separate self purchase'
 $taskRemote|ConvertTo-Json|Set-Content (Join-Path $taskOutput 'RemoteResult.json')
 $taskFinished=$true
}finally{
 try{
  $taskCleanup=@(Invoke-GiftSql "delete from auth.users where (id='$taskA' and email='$taskEmailA' and raw_user_meta_data->>'username'='$taskUserA') or (id='$taskB' and email='$taskEmailB' and raw_user_meta_data->>'username'='$taskUserB'); select (select count(*) from auth.users where id in('$taskA','$taskB'))+(select count(*) from public.gift_transactions where sender_user_id in('$taskA','$taskB') or recipient_user_id in('$taskA','$taskB'))+(select count(*) from public.player_inventory where user_id in('$taskA','$taskB')) as remaining;")
  Assert-Gift ($taskCleanup[0].remaining -eq 0) 'Disposable Auth inventory audit cleanup'
  $taskAdminAfter=@(Invoke-GiftSql $taskAdminSql)|ConvertTo-Json -Depth 10 -Compress;Assert-Gift ($taskAdminBefore -eq $taskAdminAfter) 'Real Admin profile role Auth inventory preserved'
  $taskSessionAfter=if(Test-Path -LiteralPath $taskSessionPath){(Get-FileHash -LiteralPath $taskSessionPath).Hash}else{$null};Assert-Gift ($taskSessionBefore -eq $taskSessionAfter) 'Real encrypted session unchanged'
  $taskChecks|ConvertTo-Json|Set-Content (Join-Path $taskOutput 'Checks.json')
  @{passed=$taskFinished;checks=$taskChecks.Count;fixtures_remaining=$taskCleanup[0].remaining}|ConvertTo-Json|Set-Content (Join-Path $taskOutput 'Completion.json')
  if($taskFinished){Write-Output "Verified $($taskChecks.Count) live gift checks; both fixtures removed."}else{Write-Output 'Validation incomplete; both fixtures removed.'}
 }finally{
  foreach($taskId in @($taskA,$taskB)){$taskIntent=Join-Path $taskProject ('Saved/Accounts/Gift-'+$taskId+'.json');if(Test-Path -LiteralPath $taskIntent){Remove-Item -LiteralPath $taskIntent}}
  $taskProtected=Join-Path $taskProject ('Saved/Accounts/Test-'+([guid]::Parse($taskSlot).ToString('N')).ToUpperInvariant()+'.dpapi');if(Test-Path -LiteralPath $taskProtected){Remove-Item -LiteralPath $taskProtected}
  $env:DOMINONLINE_TEST_EMAIL=$null;$env:DOMINONLINE_TEST_PASSWORD=$null;$env:DOMINONLINE_TEST_SLOT=$null;$env:DOMINONLINE_GIFT_EMAIL_B=$null;$env:DOMINONLINE_GIFT_PASSWORD_B=$null;$env:DOMINONLINE_GIFT_USERNAME_B=$null
  $taskPassword=$null;$taskHash=$null;$taskAuthA=$null;$taskAuthB=$null;$taskHeaders=$null;$taskSeed=$null
 }
}
