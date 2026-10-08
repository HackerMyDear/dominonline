param([switch]$AllowFixtureSeed,[switch]$Unreal,[switch]$Interactive)
$ErrorActionPreference='Stop'
$taskProject=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
Set-Location -LiteralPath $taskProject
if ($taskProject -ne 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline' -or
 (Get-Content supabase/.temp/project-ref -Raw).Trim() -ne 'cgrwidizrbruqaturueb') { throw 'Unexpected project.' }
if (-not $AllowFixtureSeed) { throw 'Pass -AllowFixtureSeed for one disposable account.' }
$taskOutput=Join-Path $taskProject ('Saved/InventoryValidation/' + $(if($Interactive){'ManualLive'}elseif($Unreal){'UnrealLive'}else{'HttpLive'}))
[void](New-Item -ItemType Directory -Force -Path $taskOutput)
function Invoke-InventorySql([string]$Sql) {
 $taskQueryId=[guid]::NewGuid().ToString('N'); $taskQueryFile=Join-Path $taskOutput "$taskQueryId.sql"
 try {
  [IO.File]::WriteAllText($taskQueryFile,$Sql,(New-Object Text.UTF8Encoding $false))
  $taskOldAction=$ErrorActionPreference
  try { $ErrorActionPreference='Continue'; $taskRaw=& npx.cmd --yes supabase@2.120.0 db query --linked --file $taskQueryFile -o json 2> (Join-Path $taskOutput "$taskQueryId.log"); $taskExit=$LASTEXITCODE }
  finally { $ErrorActionPreference=$taskOldAction }
  if($taskExit -ne 0){throw 'Fixture SQL failed; inspect the ignored CLI log.'}
  return (($taskRaw -join "`n") | ConvertFrom-Json).rows
 } finally { if(Test-Path -LiteralPath $taskQueryFile){Remove-Item -LiteralPath $taskQueryFile} }
}
function Assert-Inventory([bool]$Pass,[string]$Label) { if(-not $Pass){throw "Inventory check failed: $Label"}; $taskChecks.Add($Label) }
$taskChecks=New-Object 'Collections.Generic.List[string]'
$taskPlayerSessionFile=Join-Path $taskProject 'Saved/Accounts/Session.dpapi'
$taskPlayerSessionHash=if(Test-Path -LiteralPath $taskPlayerSessionFile){(Get-FileHash -LiteralPath $taskPlayerSessionFile -Algorithm SHA256).Hash}else{$null}
$taskId=[guid]::NewGuid().ToString(); $taskTag=[guid]::NewGuid().ToString('N'); $taskSlot=[guid]::NewGuid().ToString()
$taskEmail="qa-inventory-$taskTag@example.com"; $taskUsername='iqa_'+$taskTag.Substring(0,16)
$taskBytes=New-Object byte[] 24; $taskRng=[Security.Cryptography.RandomNumberGenerator]::Create()
$taskRng.GetBytes($taskBytes); $taskPassword=[Convert]::ToBase64String($taskBytes)+'aA7!'; [Array]::Clear($taskBytes,0,24); $taskRng.Dispose()
$taskAdminBefore=@(Invoke-InventorySql "select p.id,p.xp,p.level,p.coins,r.role,u.email_confirmed_at from public.profiles p join public.user_roles r on r.user_id=p.id join auth.users u on u.id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5'")
$env:DOMINONLINE_TEST_EMAIL=$taskEmail; $env:DOMINONLINE_TEST_PASSWORD=$taskPassword; $env:DOMINONLINE_TEST_SLOT=$taskSlot
try {
 $taskPython='C:\Users\Senan Ehmedov\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
 $taskDependencies=Join-Path $taskProject 'Saved/RoleProgressionValidation/Live/Dependencies'
 if(-not(Test-Path -LiteralPath (Join-Path $taskDependencies 'bcrypt'))){throw 'Existing isolated bcrypt dependency missing.'}
 $taskOldPythonPath=$env:PYTHONPATH
 try { $env:PYTHONPATH=$taskDependencies; $taskHashEncoded=& $taskPython -c "import os,bcrypt,base64; print(base64.b64encode(bcrypt.hashpw(os.environ['DOMINONLINE_TEST_PASSWORD'].encode(),bcrypt.gensalt(rounds=12))).decode())" }
 finally { $env:PYTHONPATH=$taskOldPythonPath }
 $taskHash=[Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($taskHashEncoded.Trim())); $taskHashEncoded=$null
 if($taskHash.Length -ne 60 -or -not $taskHash.StartsWith('$2b$12$')){throw 'Fixture hashing failed.'}
 $taskSeed=@"
begin;
with fixture as (
 insert into auth.users(id,instance_id,aud,role,email,encrypted_password,email_confirmed_at,confirmation_token,recovery_token,
 email_change_token_new,email_change,raw_app_meta_data,raw_user_meta_data,is_super_admin,created_at,updated_at)
 values('$taskId','00000000-0000-0000-0000-000000000000','authenticated','authenticated','$taskEmail','$taskHash',now(),'','','','',
 '{"provider":"email","providers":["email"]}','{"username":"$taskUsername","display_name":"Kosmetika QA"}',false,now(),now()) returning id,email)
insert into auth.identities(provider_id,user_id,identity_data,provider,last_sign_in_at,created_at,updated_at)
 select id::text,id,jsonb_build_object('sub',id::text,'email',email,'email_verified',true,'phone_verified',false),'email',now(),now(),now() from fixture;
select dominonline_private.apply_xp('$taskId',400,'admin_grant','fixture:$taskTag');
select dominonline_private.apply_coins('$taskId',2000,'admin_grant','fixture:$taskTag');
commit;
select level,coins,(select count(*) from public.player_inventory where user_id='$taskId') as owned from public.profiles where id='$taskId';
"@
 $taskSeedResult=@(Invoke-InventorySql $taskSeed); $taskHash=$null; $taskSeed=$null
 Assert-Inventory ($taskSeedResult[0].level -eq 5 -and $taskSeedResult[0].coins -eq 2000 -and $taskSeedResult[0].owned -eq 1) 'New player Standard trigger and trusted fixture seed'
 if($Unreal -or $Interactive) {
  $taskEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
  $taskTest='Dominonline.Inventory.Live.PlayerFixture'; $taskInteractiveFlags=@('-unattended')
  if($Interactive){$taskEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe';$taskTest='Dominonline.Inventory.Manual.PlayerFixture';$taskInteractiveFlags=@()}
  $taskArguments=@(('"'+(Join-Path $taskProject 'Dominonline.uproject')+'"'),'-game','-windowed','-ResX=1280','-ResY=720','-NoScreenMessages') + $taskInteractiveFlags + @('-nop4','-nosplash',('"-ExecCmds=Automation RunTests '+$taskTest+'"'),'"-TestExit=Automation Test Queue Empty"',('"-ReportExportPath='+$taskOutput+'/Report"'),('"-abslog='+$taskOutput+'/Live.log"'))
  $taskWindowStyle=if($Interactive){'Normal'}else{'Hidden'}
  $taskProcess=Start-Process -FilePath $taskEditor -ArgumentList $taskArguments -WindowStyle $taskWindowStyle -PassThru -Wait -RedirectStandardOutput (Join-Path $taskOutput 'Launcher.log') -RedirectStandardError (Join-Path $taskOutput 'Launcher-error.log')
  if($taskProcess.ExitCode -ne 0){throw 'Unreal inventory live test failed.'}
  $taskReport=Get-Content (Join-Path $taskOutput 'Report/index.json') -Raw | ConvertFrom-Json
  Assert-Inventory ($taskReport.failed -eq 0 -and $taskReport.succeeded -eq 1) 'Unreal live inventory flow'
 } else {
  $taskConfig=Get-Content Config/DefaultAccount.ini -Raw
  $taskKey=[regex]::Match($taskConfig,'PublishableKey=(.+)').Groups[1].Value.Trim().Trim('"')
  $taskUrl='https://cgrwidizrbruqaturueb.supabase.co'; $taskHeaders=@{apikey=$taskKey}
  function Invoke-InventoryHttp([string]$Path,$Body) {
   try { return Invoke-RestMethod -Uri ($taskUrl+$Path) -Method Post -Headers $taskHeaders -ContentType 'application/json' -Body ($Body|ConvertTo-Json -Compress) }
   catch { throw 'Live HTTP request failed (response suppressed to protect session data).' }
  }
  $taskSession=Invoke-InventoryHttp '/auth/v1/token?grant_type=password' @{email=$taskEmail;password=$taskPassword}
  Assert-Inventory ($taskSession.user.id -eq $taskId) 'Live password Auth UUID'
  $taskHeaders.Authorization='Bearer '+$taskSession.access_token
  $taskSnapshot=Invoke-InventoryHttp '/rest/v1/rpc/get_my_cosmetics' @{}
  Assert-Inventory ($taskSnapshot.catalog.Count -eq 6 -and $taskSnapshot.owned.Count -eq 1 -and $taskSnapshot.equipped.Count -eq 1) 'Own catalog inventory and default equipment'
  $taskPurchase=[guid]::NewGuid().ToString()
  # Two simultaneous authenticated requests prove the profile lock / UUID receipt under a real race.
  Add-Type -AssemblyName System.Net.Http
  $taskClient=New-Object Net.Http.HttpClient
  try {
   $taskClient.Timeout=[TimeSpan]::FromSeconds(30)
   $taskClient.DefaultRequestHeaders.Add('apikey',$taskKey)
   $taskClient.DefaultRequestHeaders.Add('Authorization',$taskHeaders.Authorization)
   $taskBody=@{cosmetic_key='name_gold';purchase_reference=$taskPurchase}|ConvertTo-Json -Compress
   $taskContentA=New-Object Net.Http.StringContent($taskBody,[Text.Encoding]::UTF8,'application/json')
   $taskContentB=New-Object Net.Http.StringContent($taskBody,[Text.Encoding]::UTF8,'application/json')
   $taskCallA=$taskClient.PostAsync(($taskUrl+'/rest/v1/rpc/purchase_cosmetic_with_coins'),$taskContentA)
   $taskCallB=$taskClient.PostAsync(($taskUrl+'/rest/v1/rpc/purchase_cosmetic_with_coins'),$taskContentB)
   $taskResponseA=$taskCallA.GetAwaiter().GetResult();$taskResponseB=$taskCallB.GetAwaiter().GetResult()
   if(-not $taskResponseA.IsSuccessStatusCode -or -not $taskResponseB.IsSuccessStatusCode){throw 'Concurrent fixture purchase failed.'}
   $taskPair=@(($taskResponseA.Content.ReadAsStringAsync().GetAwaiter().GetResult()|ConvertFrom-Json),($taskResponseB.Content.ReadAsStringAsync().GetAwaiter().GetResult()|ConvertFrom-Json))
   Assert-Inventory (@($taskPair|Where-Object {-not $_.duplicate}).Count -eq 1 -and @($taskPair|Where-Object {$_.duplicate}).Count -eq 1 -and $taskPair[0].inventory_id -eq $taskPair[1].inventory_id) 'Concurrent identical UUID yields one purchase and one replay'
   $taskReceipt=@($taskPair|Where-Object {-not $_.duplicate})[0]
  } finally {if($taskResponseA){$taskResponseA.Dispose()};if($taskResponseB){$taskResponseB.Dispose()};$taskClient.Dispose();$taskContentA=$null;$taskContentB=$null;$taskBody=$null}
  Assert-Inventory ($taskReceipt.amount_paid -eq 1000 -and $taskReceipt.coin_balance -eq 1000 -and -not $taskReceipt.duplicate) 'Exact live Gold purchase'
  $taskRetry=Invoke-InventoryHttp '/rest/v1/rpc/purchase_cosmetic_with_coins' @{cosmetic_key='name_gold';purchase_reference=$taskPurchase}
  Assert-Inventory ($taskRetry.duplicate -and $taskRetry.inventory_id -eq $taskReceipt.inventory_id) 'Live idempotent replay'
  $taskEquipped=Invoke-InventoryHttp '/rest/v1/rpc/equip_cosmetic' @{cosmetic_key='name_gold';slot_category='name_style'}
  Assert-Inventory ($taskEquipped.equipped[0].item_id -eq $taskReceipt.item_id) 'Live Gold equip'
  $taskSession=Invoke-InventoryHttp '/auth/v1/token?grant_type=refresh_token' @{refresh_token=$taskSession.refresh_token}
  $taskHeaders.Authorization='Bearer '+$taskSession.access_token
  $taskAfterRefresh=Invoke-InventoryHttp '/rest/v1/rpc/get_my_cosmetics' @{}
  Assert-Inventory ($taskAfterRefresh.owned.Count -eq 2) 'Session refresh preserves ownership'
  $null=Invoke-InventoryHttp '/auth/v1/logout?scope=local' @{}
  $taskHeaders.Remove('Authorization')
  $taskSession=Invoke-InventoryHttp '/auth/v1/token?grant_type=password' @{email=$taskEmail;password=$taskPassword}
  $taskHeaders.Authorization='Bearer '+$taskSession.access_token
  $taskAfterLogin=Invoke-InventoryHttp '/rest/v1/rpc/get_my_cosmetics' @{}
  Assert-Inventory ($taskAfterLogin.owned.Count -eq 2 -and $taskAfterLogin.equipped[0].item_id -eq $taskReceipt.item_id) 'Logout login inventory and equipment persistence'
  $null=Invoke-InventoryHttp '/auth/v1/logout?scope=local' @{}
  $taskSession=$null; $taskHeaders=$null
 }
 $taskRemote=@(Invoke-InventorySql "select p.coins,p.xp,p.level,(select count(*) from public.player_inventory v where v.user_id=p.id) as owned,(select count(*) from public.coin_transactions t where t.user_id=p.id and t.source='purchase') as debits,(select count(*) from dominonline_private.cosmetic_purchase_receipts r where r.user_id=p.id) as receipts from public.profiles p where id='$taskId'")
 Assert-Inventory ($taskRemote[0].coins -eq 1000 -and $taskRemote[0].xp -eq 400 -and $taskRemote[0].level -eq 5 -and $taskRemote[0].owned -eq 2 -and $taskRemote[0].debits -eq 1 -and $taskRemote[0].receipts -eq 1) 'Remote exact balance one debit one receipt one Gold'
 $taskRemote[0] | ConvertTo-Json | Set-Content (Join-Path $taskOutput 'RemoteResult.json')
} finally {
 try {
  $null=Invoke-InventorySql "delete from auth.users where id='$taskId' and email='$taskEmail' and raw_user_meta_data->>'username'='$taskUsername'; select (select count(*) from auth.users where id='$taskId')+(select count(*) from public.player_inventory where user_id='$taskId')+(select count(*) from public.player_equipped_cosmetics where user_id='$taskId')+(select count(*) from dominonline_private.cosmetic_acquisitions where user_id='$taskId')+(select count(*) from dominonline_private.cosmetic_purchase_receipts where user_id='$taskId') as remaining"
  $taskCleanup=@(Invoke-InventorySql "select (select count(*) from auth.users where id='$taskId')+(select count(*) from public.player_inventory where user_id='$taskId')+(select count(*) from dominonline_private.cosmetic_purchase_receipts where user_id='$taskId') as remaining")
  Assert-Inventory ($taskCleanup[0].remaining -eq 0) 'Disposable fixture cleanup'
  $taskAdminAfter=@(Invoke-InventorySql "select p.id,p.xp,p.level,p.coins,r.role,u.email_confirmed_at from public.profiles p join public.user_roles r on r.user_id=p.id join auth.users u on u.id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5'")
  Assert-Inventory ((ConvertTo-Json -InputObject $taskAdminBefore -Compress) -eq (ConvertTo-Json -InputObject $taskAdminAfter -Compress)) 'Real Admin Auth role and economy unchanged'
  $taskPlayerSessionAfter=if(Test-Path -LiteralPath $taskPlayerSessionFile){(Get-FileHash -LiteralPath $taskPlayerSessionFile -Algorithm SHA256).Hash}else{$null}
  Assert-Inventory ($taskPlayerSessionHash -eq $taskPlayerSessionAfter) 'Real encrypted session bytes unchanged'
  $taskChecks | ConvertTo-Json | Set-Content (Join-Path $taskOutput 'Checks.json')
  Write-Output "Verified $($taskChecks.Count) live inventory checks; disposable fixture removed."
 } finally {
  $taskProtected=Join-Path $taskProject ('Saved/Accounts/Test-'+([guid]::Parse($taskSlot).ToString('N')).ToUpperInvariant()+'.dpapi')
  if(Test-Path -LiteralPath $taskProtected){Remove-Item -LiteralPath $taskProtected}
  $env:DOMINONLINE_TEST_EMAIL=$null; $env:DOMINONLINE_TEST_PASSWORD=$null; $env:DOMINONLINE_TEST_SLOT=$null
  $taskPassword=$null; $taskHash=$null; $taskSession=$null; $taskHeaders=$null; $taskSeed=$null
 }
}
