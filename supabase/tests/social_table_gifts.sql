-- Rollback-only pgTAP. WRITTEN, NOT EXECUTED: no migrations applied by Codex.
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();
create temporary table stg_users(label text primary key,id uuid not null);
insert into stg_users select label,gen_random_uuid() from unnest(array['A','B','C','D']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','tq_'||substr(replace(id::text,'-',''),1,17),'display_name','Table Gift QA '||label) from stg_users;
update public.profiles set coins=1000 where id in(select id from stg_users);
grant select on stg_users to authenticated,service_role;
create temporary table stg_session(id uuid primary key);
insert into public.match_sessions(id,session_type,status,expected_player_count,server_instance_id,last_heartbeat_at,expires_at)
values('96666666-6666-4666-8666-666666666666','normal_online','in_progress',2,'97777777-7777-4777-8777-777777777777',clock_timestamp(),clock_timestamp()+interval '1 hour');
insert into stg_session values('96666666-6666-4666-8666-666666666666');
grant select on stg_session to authenticated;
insert into dominonline_private.match_server_credentials(session_id,proof_hash,instance_id,startup_nonce,registered_at)
select id,extensions.digest('static-rollback-fixture','sha256'),'97777777-7777-4777-8777-777777777777',gen_random_uuid(),clock_timestamp() from stg_session;
insert into public.match_session_players(match_session_id,user_id,seat_index,team_index,assignment_status)
select (select id from stg_session),id,case label when 'A' then 0 else 1 end,case label when 'A' then 0 else 1 end,'connected'
from stg_users where label in('A','B');
create temporary table stg_results(label text primary key,result jsonb);
grant select,insert on stg_results to authenticated;
select ok(not has_function_privilege('anon','public.send_table_gift(uuid,uuid,text,uuid)','EXECUTE'),'anon cannot spend coins');
select ok(not has_function_privilege('service_role','public.send_table_gift(uuid,uuid,text,uuid)','EXECUTE'),'no service-role social gift RPC exposure');
select ok(not has_table_privilege('authenticated','dominonline_private.social_table_gifts','SELECT,INSERT,UPDATE,DELETE'),'financial receipts stay private');
select set_config('request.jwt.claim.sub',(select id::text from stg_users where label='A'),true);
select set_config('request.jwt.claims',(select jsonb_build_object('sub',id,'role','authenticated','is_anonymous',false)::text from stg_users where label='A'),true);
set local role authenticated;
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='A'),'drink_classic_tea',gen_random_uuid())->>'error','social_self_denied','self gift denied');
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='C'),'drink_classic_tea',gen_random_uuid())->>'error','social_match_member_required','unassigned recipient denied');
select is(public.send_table_gift(gen_random_uuid(),(select id from stg_users where label='B'),'drink_classic_tea',gen_random_uuid())->>'error','social_match_unavailable','unknown/listen/Cloudflare match fails closed without trusted roster');
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_cola',gen_random_uuid())->>'error','social_gift_item_invalid','only three temporary drink options');
insert into stg_results values('first',public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea','98888888-8888-4888-8888-888888888888'));
select is((select result->>'coin_cost' from stg_results where label='first'),'0','first classic tea of the Baku day is free');
select is((select result->>'coin_balance' from stg_results where label='first'),'1000','free daily tea debits nothing');
select is((select result->>'duplicate' from stg_results where label='first'),'false','initial receipt is new');
insert into stg_results values('retry',public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea','98888888-8888-4888-8888-888888888888'));
select is((select result->>'id' from stg_results where label='retry'),(select result->>'id' from stg_results where label='first'),'identical retry reuses receipt event UUID');
select is((select result->>'duplicate' from stg_results where label='retry'),'true','identical retry is duplicate');
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_lemon_tea','98888888-8888-4888-8888-888888888888')->>'error','social_gift_reference_conflict','same request UUID different item denied');
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='C'),'drink_classic_tea','98888888-8888-4888-8888-888888888888')->>'error','social_gift_reference_conflict','same request UUID different recipient denied');
insert into stg_results values('lemon',public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_lemon_tea',gen_random_uuid()));
insert into stg_results values('coffee',public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_turkish_coffee',gen_random_uuid()));
select is((select result->>'coin_cost' from stg_results where label='lemon'),'30','lemon tea costs exactly30');
select is((select result->>'coin_cost' from stg_results where label='coffee'),'40','coffee costs exactly40');
insert into stg_results values('tea2',public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea',gen_random_uuid()));
select is((select result->>'coin_cost' from stg_results where label='tea2'),'20','second classic tea of the day costs exactly20');
reset role;
select is((select coins::integer from public.profiles where id=(select id from stg_users where label='A')),910,'free tea plus three paid gifts total90 coins');
select is((select count(*)::integer from public.coin_transactions where user_id=(select id from stg_users where label='A') and reference_id like 'table_gift:%'),3,'only the three paid gifts produce ledger rows');
select is((select coins::integer from public.profiles where id=(select id from stg_users where label='B')),1000,'recipient balance unchanged');
update public.match_session_players set assignment_status='disconnected' where user_id=(select id from stg_users where label='B');
set local role authenticated;
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea',gen_random_uuid())->>'error','social_match_member_required','disconnected recipient cannot receive a new paid gift');
reset role;
update public.match_session_players set assignment_status='connected' where user_id=(select id from stg_users where label='B');
update public.match_sessions set last_heartbeat_at=clock_timestamp()-interval '91 seconds' where id=(select id from stg_session);
set local role authenticated;
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea',gen_random_uuid())->>'error','social_match_unavailable','stale server heartbeat cannot authorize spending');
reset role;
update public.match_sessions set last_heartbeat_at=clock_timestamp() where id=(select id from stg_session);
update public.profiles set coins=19 where id=(select id from stg_users where label='A');
set local role authenticated;
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea',gen_random_uuid())->>'error','social_insufficient_coins','insufficient balance rejects without debit');
reset role;
update public.profiles set coins=910 where id=(select id from stg_users where label='A');
-- An audit insertion failure occurs after apply_coins; the entire call must roll back.
create function pg_temp.stg_fail() returns trigger language plpgsql as $$ begin raise exception 'stg_induced_failure'; end $$;
create trigger stg_failure before insert on dominonline_private.social_table_gifts for each row execute function pg_temp.stg_fail();
set local role authenticated;
select throws_ok(format('select public.send_table_gift(%L,%L,%L,%L)',(select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea',gen_random_uuid()),'P0001','stg_induced_failure','audit failure rolls back prior debit');
reset role;
drop trigger stg_failure on dominonline_private.social_table_gifts;
select is((select coins::integer from public.profiles where id=(select id from stg_users where label='A')),910,'failed send left sender balance intact');
set local role authenticated;
select public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea',gen_random_uuid()) from generate_series(1,7);
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea',gen_random_uuid())->>'error','social_gift_daily_limit','eleventh daily gift denied');
reset role;
update public.match_sessions set status='completed' where id=(select id from stg_session);
set local role authenticated;
select is(public.send_table_gift((select id from stg_session),(select id from stg_users where label='B'),'drink_classic_tea','98888888-8888-4888-8888-888888888888')->>'duplicate','true','historical retry remains valid after match completion');
reset role;
select ok(not has_function_privilege('authenticated','public.sync_social_match_roster(uuid,jsonb,boolean)','EXECUTE'),'players cannot manufacture a trusted Cloudflare roster');
set local role authenticated;
select throws_ok('select public.sync_social_match_roster(gen_random_uuid(),''[]''::jsonb,true)','42501',null,'direct client roster sync denied');
reset role;
set local role service_role;
select is(public.sync_social_match_roster('99999999-9999-4999-8999-999999999999',
 (select jsonb_agg(jsonb_build_object('userId',id,'seat',seat)) from
  (select id,(row_number() over(order by label)-1)::integer seat from stg_users) p),true)->>'active','true','trusted service establishes short-lived four-seat roster');
reset role;
select set_config('request.jwt.claim.sub',(select id::text from stg_users where label='C'),true);
select set_config('request.jwt.claims',(select jsonb_build_object('sub',id,'role','authenticated','is_anonymous',false)::text from stg_users where label='C'),true);
set local role authenticated;
insert into stg_results values('cf',public.send_table_gift('99999999-9999-4999-8999-999999999999',(select id from stg_users where label='D'),'drink_classic_tea','9aaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa'));
select is((select result->>'coin_cost' from stg_results where label='cf'),'0','fresh trusted Cloudflare roster authorizes same-match gift (sender''s free daily tea)');
reset role;
update dominonline_private.social_match_rosters set expires_at=clock_timestamp()-interval '1 second' where match_id='99999999-9999-4999-8999-999999999999';
set local role authenticated;
select is(public.send_table_gift('99999999-9999-4999-8999-999999999999',(select id from stg_users where label='D'),'drink_classic_tea',gen_random_uuid())->>'error','social_match_unavailable','expired Cloudflare roster fails closed');
reset role;
set local role service_role;
select is(public.sync_social_match_roster('99999999-9999-4999-8999-999999999999','[]'::jsonb,false)->>'active','false','trusted service deactivates ended match');
reset role;
select is((select count(*)::integer from dominonline_private.social_match_roster_players where match_id='99999999-9999-4999-8999-999999999999'),0,'deactivation removes roster membership');
-- Required two-session companion schedule (UNEXECUTED):
-- 1. Connection A purchases K but leaves the transaction open, holding the
--    dedicated session / Cloudflare roster lock and ordered profile locks.
-- 2. Connection B retries identical K: initial unlocked lookup sees no row,
--    then blocks acquiring that lifecycle lock.
-- 3. A commits. A third connection completes/expires/deactivates the match
--    before B obtains the lock (or let its TTL expire while B waits).
-- 4. B MUST return the original receipt duplicate=true, not a lifecycle/member
--    error; debit/audit counts remain one. Repeat for dedicated and Cloudflare.
-- The function therefore rechecks the receipt immediately after either
-- lifecycle lock, before ANY lifecycle/member rejection, and after profiles.
-- This single-connection rollback file does not claim concurrent execution.
delete from auth.users where id=(select id from stg_users where label='D');
select ok((select to_user is null from dominonline_private.social_table_gifts where id=(select (result->>'id')::uuid from stg_results where label='cf')),'recipient deletion erases clear UUID but preserves sender receipt');
select is((select count(*)::integer from dominonline_private.social_table_gifts where from_user=(select id from stg_users where label='C')),1,'recipient deletion cannot reset daily count');
set local role authenticated;
select is(public.send_table_gift('99999999-9999-4999-8999-999999999999',(select id from stg_users where label='D'),'drink_classic_tea','9aaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa')->>'duplicate','true','same verified historical request remains replayable after recipient deletion');
select is(public.send_table_gift('99999999-9999-4999-8999-999999999999',(select id from stg_users where label='B'),'drink_classic_tea','9aaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa')->>'error','social_gift_reference_conflict','recipient deletion cannot free an idempotency key for a different recipient');
reset role;
delete from auth.users where id=(select id from stg_users where label='B');
select is((select count(*)::integer from dominonline_private.social_table_gifts where from_user=(select id from stg_users where label='A')),10,'deleting recipients cannot evade the ten-gift daily cap');
delete from auth.users where id=(select id from stg_users where label='A');
select is((select count(*)::integer from dominonline_private.social_table_gifts where from_user=(select id from stg_users where label='A')),0,'sender Auth deletion cascades sender-owned financial receipts');
select * from finish();
rollback;
