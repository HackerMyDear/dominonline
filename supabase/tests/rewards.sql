-- Trusted simulation only. Every fixture, ad-rule enablement, and proof rolls back.
begin;
create temporary table reward_checks(label text primary key);
grant insert,select on reward_checks to authenticated,anon,service_role;
create function pg_temp.reward_check(passed boolean,label text) returns void language plpgsql security invoker set search_path='' as $$
begin if passed is distinct from true then raise exception 'FAIL: %',label; end if; insert into pg_temp.reward_checks values(label); end $$;
create function pg_temp.reward_deny(statement text,expected text,label text) returns void language plpgsql security invoker set search_path='' as $$
declare denied boolean:=false;
begin begin execute statement; exception when others then
 if sqlstate<>expected then raise exception 'FAIL: % (expected %, received %)',label,expected,sqlstate; end if; denied:=true;
 end; perform pg_temp.reward_check(denied,label); end $$;
grant execute on function pg_temp.reward_check(boolean,text),pg_temp.reward_deny(text,text,text) to anon,authenticated,service_role;
create temporary table reward_users(label text primary key,id uuid not null);
insert into reward_users values('A',gen_random_uuid()),('B',gen_random_uuid()),('C',gen_random_uuid());
grant select on reward_users to anon,authenticated,service_role;
insert into auth.users(id,email,raw_user_meta_data) select id,'reward-'||id::text||'@example.invalid',
 jsonb_build_object('username','rq_'||substr(md5(id::text),1,16),'display_name','Rollback reward fixture') from reward_users;
create temporary table reward_events(label text primary key,event_id uuid not null,match_id uuid not null);
grant select on reward_events to anon,authenticated,service_role;
insert into reward_events select label,gen_random_uuid(),gen_random_uuid()
 from (values('normal'),('rewarded'),('unverified'),('atomic'),('overflow'),('foreign'),('disabled')) e(label);
insert into public.match_reward_events(id,user_id,match_id,mode,xp_rule_source,coin_rule_source)
 select event_id,(select id from reward_users where label=case when e.label='foreign' then 'B' when e.label='rewarded' then 'C' else 'A' end),
 match_id,'vs_computer','vs_computer_complete','vs_computer_complete' from reward_events e;
create temporary table reward_outputs(label text primary key,result jsonb);
grant insert,select on reward_outputs to authenticated;
select pg_temp.reward_check((select bool_and(relrowsecurity) from pg_class where oid in('public.xp_reward_rules'::regclass,'public.coin_reward_rules'::regclass,'public.coin_transactions'::regclass,'public.match_reward_events'::regclass,'dominonline_private.rewarded_ad_verifications'::regclass)),'All economy tables have RLS');
select pg_temp.reward_check((select normal_amount=10 and rewarded_total_amount=10 and not rewarded_enabled from public.coin_reward_rules where source='vs_computer_complete'),'Production vs computer 10 / rewarded total 10 / ads disabled');
select pg_temp.reward_check((select enabled and normal_amount=5 and rewarded_total_amount=5 and not rewarded_enabled from public.coin_reward_rules where source='online_match_complete'),'Production online 5 / rewarded total 5 / ads disabled');
set local role anon;
select pg_temp.reward_deny('select public.claim_my_match_reward(gen_random_uuid(),''normal'')','42501','Anon claim denied');
select pg_temp.reward_deny('select public.get_my_match_reward(gen_random_uuid())','42501','Anon lookup denied');
select pg_temp.reward_deny('select * from dominonline_private.apply_coins(gen_random_uuid(),1,''admin_grant'',null)','42501','Anon coin function denied');
reset role;
select set_config('request.jwt.claims',jsonb_build_object('sub',id,'role','authenticated')::text,true) from reward_users where label='A';
set local role authenticated;
select pg_temp.reward_deny('update public.profiles set coins=100','42501','Client coins UPDATE denied');
select pg_temp.reward_deny('update public.profiles set xp=100','42501','Client XP UPDATE denied');
select pg_temp.reward_deny('update public.profiles set level=100','42501','Client Level UPDATE denied');
select pg_temp.reward_deny('insert into public.coin_transactions(user_id,amount,source,balance_after) values(auth.uid(),1,''admin_grant'',1)','42501','Client coin audit INSERT denied');
select pg_temp.reward_deny('update public.coin_transactions set amount=100','42501','Client coin audit UPDATE denied');
select pg_temp.reward_deny('delete from public.coin_transactions','42501','Client coin audit DELETE denied');
select pg_temp.reward_deny('update public.xp_reward_rules set xp_amount=100000','42501','Client XP rules UPDATE denied');
select pg_temp.reward_deny('insert into public.xp_reward_rules(source,xp_amount) values(''admin_grant'',100)','42501','Client XP rules INSERT denied');
select pg_temp.reward_deny('delete from public.xp_reward_rules','42501','Client XP rules DELETE denied');
select pg_temp.reward_deny('update public.coin_reward_rules set normal_amount=100,rewarded_total_amount=100','42501','Client coin rules UPDATE denied');
select pg_temp.reward_deny('insert into public.coin_reward_rules(source,normal_amount,rewarded_total_amount) values(''online_match_complete'',1,10)','42501','Client coin rules INSERT denied');
select pg_temp.reward_deny('delete from public.coin_reward_rules','42501','Client coin rules DELETE denied');
select pg_temp.reward_deny('insert into public.match_reward_events(user_id,match_id,mode,xp_rule_source,coin_rule_source) values(auth.uid(),gen_random_uuid(),''vs_computer'',''vs_computer_complete'',''vs_computer_complete'')','42501','Client completion creation denied');
select pg_temp.reward_deny('update public.match_reward_events set reward_state=''pending''','42501','Client event reset denied');
select pg_temp.reward_deny('delete from public.match_reward_events','42501','Client event DELETE denied');
select pg_temp.reward_deny('select * from dominonline_private.apply_coins(auth.uid(),100,''admin_grant'',null)','42501','Client arbitrary coin apply denied');
select pg_temp.reward_deny('select * from dominonline_private.apply_xp(auth.uid(),100,''admin_grant'',null)','42501','Client arbitrary XP apply denied');
select pg_temp.reward_deny('select dominonline_private.register_match_reward(auth.uid(),gen_random_uuid(),''vs_computer'',''vs_computer_complete'')','42501','Client verified-event registration denied');
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''foreign''),''normal'')','42501','User A cannot claim User B event');
select pg_temp.reward_check(not exists(select 1 from public.match_reward_events where id=(select event_id from reward_events where label='foreign')),'User A cannot read User B event');
select pg_temp.reward_deny('select public.get_my_match_reward(gen_random_uuid())','P0001','Unverified local completion cannot earn reward');
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''unverified''),''rewarded'')','P0001','Production ad claim disabled');
select pg_temp.reward_deny('insert into dominonline_private.rewarded_ad_verifications(event_id,provider,provider_transaction_id,expires_at) select event_id,''fake'',''fake'',now()+interval ''1 hour'' from pg_temp.reward_events where label=''unverified''','42501','Client cannot attest watched ad');
select pg_temp.reward_check((public.get_my_match_reward((select match_id from reward_events where label='normal'))->>'xp_amount')::bigint=5,'Own event looks up backend XP rule');
reset role;
update public.profiles set xp=95 where id=(select id from reward_users where label='A');
set local role authenticated;
insert into reward_outputs values('normal',public.claim_my_match_reward((select event_id from reward_events where label='normal'),'normal'));
select pg_temp.reward_check((select (result->>'coins_gained')::bigint=10 and (result->>'xp_gained')::bigint=5 and (result->>'coin_balance')::bigint=10 and (result->>'total_xp')::bigint=100 and (result->>'level')::integer=2 and (result->>'level_up')::boolean from reward_outputs where label='normal'),'Normal gives 10 Coins and rule-derived 5 XP / level-up');
insert into reward_outputs values('normal_retry',public.claim_my_match_reward((select event_id from reward_events where label='normal'),'normal'));
select pg_temp.reward_check((select (result->>'duplicate')::boolean and (result->>'coin_balance')::bigint=10 from reward_outputs where label='normal_retry'),'Same normal retry is idempotent');
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''normal''),''rewarded'')','P0001','Normal then rewarded denied');
reset role;
select pg_temp.reward_check((select count(*)=1 from public.coin_transactions where user_id=(select id from reward_users where label='A')) and (select count(*)=1 from public.xp_transactions where user_id=(select id from reward_users where label='A')),'Duplicate writes neither ledger twice');
select pg_temp.reward_check((select coins=0 and xp=0 from public.profiles where id=(select id from reward_users where label='B')),'Other user balances unchanged');

-- Trusted test-only simulation inside this transaction; production remains disabled.
update public.coin_reward_rules set rewarded_enabled=true where source='vs_computer_complete';
set local role authenticated;
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''unverified''),''rewarded'')','P0001','Enabled ad path still requires verified proof');
reset role;
insert into dominonline_private.rewarded_ad_verifications(event_id,provider,provider_transaction_id,expires_at)
 select event_id,'rollback_test_simulation',event_id::text,now()+interval '1 hour' from reward_events where label='rewarded';
select set_config('request.jwt.claims',jsonb_build_object('sub',id,'role','authenticated')::text,true) from reward_users where label='C';
set local role authenticated;
insert into reward_outputs values('rewarded',public.claim_my_match_reward((select event_id from reward_events where label='rewarded'),'rewarded'));
select pg_temp.reward_check((select (result->>'coins_gained')::bigint=10 and (result->>'coin_balance')::bigint=10 and (result->>'xp_gained')::bigint=5 from reward_outputs where label='rewarded'),'Rewarded outcome gives exactly 10 total coins / independent 5 XP');
select pg_temp.reward_check((select (result->>'coin_balance')::bigint<>11 from reward_outputs where label='rewarded'),'Rewarded total is 10 not 11');
select pg_temp.reward_check((public.claim_my_match_reward((select event_id from reward_events where label='rewarded'),'rewarded')->>'duplicate')::boolean,'Same rewarded retry is idempotent');
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''rewarded''),''normal'')','P0001','Rewarded then normal denied');
reset role;
select pg_temp.reward_check((select count(*)=1 and sum(amount)=10 from public.coin_transactions where user_id=(select id from reward_users where label='C')),'Exactly one 10-Coin ledger entry');
select pg_temp.reward_check((select consumed_at is not null from dominonline_private.rewarded_ad_verifications where event_id=(select event_id from reward_events where label='rewarded')),'Verified ad proof consumed atomically');
select pg_temp.reward_deny('insert into dominonline_private.rewarded_ad_verifications(event_id,provider,provider_transaction_id,expires_at) select (select event_id from pg_temp.reward_events where label=''unverified''),provider,provider_transaction_id,now()+interval ''1 hour'' from dominonline_private.rewarded_ad_verifications where event_id=(select event_id from pg_temp.reward_events where label=''rewarded'')','23505','Provider transaction cannot verify a second event');
insert into dominonline_private.rewarded_ad_verifications(event_id,provider,provider_transaction_id,verified_at,expires_at)
 select event_id,'rollback_test_simulation',event_id::text,now()-interval '2 hours',now()-interval '1 hour' from reward_events where label='unverified';
select set_config('request.jwt.claims',jsonb_build_object('sub',id,'role','authenticated')::text,true) from reward_users where label='A';
set local role authenticated;
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''unverified''),''rewarded'')','P0001','Expired ad proof cannot award');
reset role;
update dominonline_private.rewarded_ad_verifications set expires_at=now()+interval '1 hour',consumed_at=now() where event_id=(select event_id from reward_events where label='unverified');
set local role authenticated;
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''unverified''),''rewarded'')','P0001','Previously consumed ad proof cannot award');
reset role;

set local role service_role;
select pg_temp.reward_deny('select * from dominonline_private.apply_coins((select id from pg_temp.reward_users where label=''B''),-1,''correction'',null)','22003','Negative coin balance prevented');
select pg_temp.reward_deny('select * from dominonline_private.apply_coins(gen_random_uuid(),1,''admin_grant'',null)','22023','Missing coin target rejected');
select pg_temp.reward_deny('select * from dominonline_private.apply_coins((select id from pg_temp.reward_users where label=''B''),0,''admin_grant'',null)','22023','Zero coin delta rejected');
select * from dominonline_private.apply_coins((select id from reward_users where label='B'),9223372036854775807,'admin_grant','maximum');
select pg_temp.reward_deny('select * from dominonline_private.apply_coins((select id from pg_temp.reward_users where label=''B''),-1,''admin_grant'',''maximum'')','23505','Trusted coin event reference cannot be applied twice');
select pg_temp.reward_check((select coins=9223372036854775807 from public.profiles where id=(select id from reward_users where label='B')),'Duplicate trusted coin mutation leaves balance unchanged');
select pg_temp.reward_deny('select * from dominonline_private.apply_coins((select id from pg_temp.reward_users where label=''B''),1,''admin_grant'',null)','22003','Coin bigint overflow prevented');
select pg_temp.reward_check((select xp=0 and level=1 from public.profiles where id=(select id from reward_users where label='B')),'Coin grant never derives XP or Level');
select pg_temp.reward_deny('update public.coin_transactions set amount=1','42501','Service coin audit is append-only');
reset role;
select set_config('request.jwt.claims',jsonb_build_object('sub',id,'role','authenticated')::text,true) from reward_users where label='A';
update public.xp_reward_rules set enabled=false where source='vs_computer_complete';
set local role authenticated;
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''disabled''),''normal'')','P0001','Disabled rule cannot award XP or coins');
reset role;
update public.xp_reward_rules set enabled=true,xp_amount=7 where source='vs_computer_complete';
set local role authenticated;
select pg_temp.reward_check((public.claim_my_match_reward((select event_id from reward_events where label='disabled'),'normal')->>'xp_gained')::bigint=7,'Rule edits determine XP amount without client amount');
reset role;
-- Failure on coin update occurs AFTER XP mutation; everything must roll back.
create function pg_temp.fail_coin_reward() returns trigger language plpgsql as $$ begin raise exception using errcode='23514',message='Deliberate atomicity failure'; end $$;
create trigger zz_reward_atomic_failure before update of coins on public.profiles for each row execute function pg_temp.fail_coin_reward();
set local role authenticated;
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''atomic''),''normal'')','23514','Coin failure rolls XP and reward back');
reset role;
drop trigger zz_reward_atomic_failure on public.profiles;
select pg_temp.reward_check((select reward_state='pending' from public.match_reward_events where id=(select event_id from reward_events where label='atomic'))
 and not exists(select 1 from public.coin_transactions where reference_id=(select event_id::text from reward_events where label='atomic'))
 and not exists(select 1 from public.xp_transactions where reference_id=(select event_id::text from reward_events where label='atomic'))
 and (select xp=107 and coins=20 from public.profiles where id=(select id from reward_users where label='A')),'Atomic failure leaves pending event, unchanged balances and no audit rows');
update public.profiles set coins=9223372036854775807 where id=(select id from reward_users where label='A');
set local role authenticated;
select pg_temp.reward_deny('select public.claim_my_match_reward((select event_id from pg_temp.reward_events where label=''overflow''),''normal'')','22003','Combined reward overflow rolls XP back');
reset role;
select pg_temp.reward_check((select xp=107 and coins=9223372036854775807 from public.profiles where id=(select id from reward_users where label='A')),'Overflow leaves XP unchanged');
select pg_temp.reward_check((select reward_state='pending' from public.match_reward_events where id=(select event_id from reward_events where label='overflow')),'Overflow leaves event unclaimed');
select pg_temp.reward_check(dominonline_private.register_match_reward((select id from reward_users where label='A'),(select match_id from reward_events where label='normal'),'vs_computer','vs_computer_complete')=(select event_id from reward_events where label='normal'),'Trusted event registration is idempotent');
select pg_temp.reward_deny('select dominonline_private.register_match_reward((select id from pg_temp.reward_users where label=''A''),(select match_id from pg_temp.reward_events where label=''normal''),''online'',''online_match_win'')','22023','Same match cannot change source/mode to double award');
select jsonb_build_object('passed',count(*),'checks',jsonb_agg(label order by label),'fixtures','rolled back','production_ads','disabled') as verification from reward_checks;
rollback;
