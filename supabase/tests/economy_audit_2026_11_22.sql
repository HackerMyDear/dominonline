-- Rollback-only pgTAP for the 2026-11-22 economy audit migrations:
--   20261122120000_online_match_coins.sql            (O1 online match coins)
--   20261122120100_verified_achievement_task_claims.sql (O2 claim checks, gift gate)
--   20261122120200_table_cosmetic_verification.sql   (O3 Worker verification RPCs)
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table eco_users(label text primary key,id uuid not null);
insert into eco_users select label,gen_random_uuid() from unnest(array['A','B','C','D','E','F']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','eco_'||lower(label)||substr(replace(id::text,'-',''),1,12),'display_name','Economy QA '||label) from eco_users;
create temporary table eco_results(label text primary key,result jsonb);
create temporary table eco_today(task_key text primary key);
insert into eco_today select t.task_key from dominonline_private.todays_tasks(dominonline_private.baku_today()) t;
grant select on eco_users,eco_today to anon,authenticated,service_role;
grant select,insert on eco_results to anon,authenticated,service_role;

-- O1: rule state
select ok((select enabled and normal_amount=5 and not rewarded_enabled from public.coin_reward_rules where source='online_match_complete'),
 'online_match_complete pays 5 coins and is enabled');
select ok((select enabled and normal_amount=10 and rewarded_total_amount>=normal_amount from public.coin_reward_rules where source='vs_computer_complete'),'vs_computer_complete pays 10 coins');
select ok((select bool_and(enabled) from public.xp_reward_rules where source in('online_match_complete','online_match_win')),
 'online XP rules stay enabled');

-- O1: the Worker records one online match (A,C seats 0,2 = team 0 win; B,D lose)
set local role service_role;
insert into eco_results values('match',public.record_online_match_result(jsonb_build_object(
 'matchId','0123456789abcdef0123456789abcdef','finalizationId','0123456789abcdef0123456789abcdef:final:v1',
 'winner',0,'completedAt',1795000000000,
 'players',jsonb_build_array(
  jsonb_build_object('userId',(select id from eco_users where label='A'),'seat',0,'team',0),
  jsonb_build_object('userId',(select id from eco_users where label='B'),'seat',1,'team',1),
  jsonb_build_object('userId',(select id from eco_users where label='C'),'seat',2,'team',0),
  jsonb_build_object('userId',(select id from eco_users where label='D'),'seat',3,'team',1)))));
reset role;
select is((select result->>'recorded' from eco_results where label='match'),'true','online result recorded');

-- O1: winner A claims normal reward
select set_config('request.jwt.claim.sub',(select id::text from eco_users where label='A'),true);
set local role authenticated;
insert into eco_results values('a_reward',public.claim_my_match_reward(
 (select (public.get_my_match_reward('01234567-89ab-cdef-0123-456789abcdef'::uuid))->>'event_id')::uuid,'normal'));
insert into eco_results values('a_reward_again',public.claim_my_match_reward(
 (select (public.get_my_match_reward('01234567-89ab-cdef-0123-456789abcdef'::uuid))->>'event_id')::uuid,'normal'));
reset role;
select is((select result->>'coins_gained' from eco_results where label='a_reward'),'5','online winner gets 5 coins');
select is((select result->>'xp_gained' from eco_results where label='a_reward'),'15','online winner gets win XP');
select is((select result->>'coin_balance' from eco_results where label='a_reward'),'5','balance rises by 5');
select is((select result->>'duplicate' from eco_results where label='a_reward_again'),'true','repeat claim is idempotent');
select is((select coins from public.profiles where id=(select id from eco_users where label='A')),5::bigint,'repeat claim pays nothing');
select is((select count(*) from public.coin_transactions where user_id=(select id from eco_users where label='A') and source='match_reward'),1::bigint,'one match_reward ledger row');

-- O1: loser B also gets 5 coins and completion XP
select set_config('request.jwt.claim.sub',(select id::text from eco_users where label='B'),true);
set local role authenticated;
insert into eco_results values('b_reward',public.claim_my_match_reward(
 (select (public.get_my_match_reward('01234567-89ab-cdef-0123-456789abcdef'::uuid))->>'event_id')::uuid,'normal'));
reset role;
select is((select result->>'coins_gained' from eco_results where label='b_reward'),'5','online loser gets 5 coins');
select is((select result->>'xp_gained' from eco_results where label='b_reward'),'10','online loser gets completion XP');

-- O2: E has no recorded online play
select set_config('request.jwt.claim.sub',(select id::text from eco_users where label='E'),true);
set local role authenticated;
insert into eco_results values('e_first_win',public.claim_achievement('first_win'));
insert into eco_results values('e_task',public.claim_daily_task((select min(task_key) from eco_today)));
reset role;
select is((select result->>'error' from eco_results where label='e_first_win'),'achievement_not_earned','fresh account cannot claim first_win');
select is((select result->>'matches_needed' from eco_results where label='e_first_win'),'1','error states the requirement');
select is((select result->>'error' from eco_results where label='e_task'),'daily_task_not_earned','fresh account cannot claim a daily task');
select is((select count(*) from dominonline_private.achievement_claims where user_id=(select id from eco_users where label='E')),0::bigint,'refused achievement leaves no claim row');
select is((select count(*) from dominonline_private.daily_task_claims where user_id=(select id from eco_users where label='E')),0::bigint,'refused task leaves no claim row');
select is((select coins from public.profiles where id=(select id from eco_users where label='E')),0::bigint,'refused claims pay nothing');

-- O2: C won one online match and one offline match today
insert into dominonline_private.offline_matches(user_id,status,started_at,finished_at,won)
values((select id from eco_users where label='C'),'finished',now()-interval '10 minute',now(),true);
select set_config('request.jwt.claim.sub',(select id::text from eco_users where label='C'),true);
set local role authenticated;
insert into eco_results values('c_first_win',public.claim_achievement('first_win'));
insert into eco_results values('c_first_win_again',public.claim_achievement('first_win'));
insert into eco_results values('c_online_10',public.claim_achievement('online_10'));
insert into eco_results values('c_legend',public.claim_achievement('legend'));
insert into eco_results values('c_task',public.claim_daily_task((select min(task_key) from eco_today)));
insert into eco_results values('c_task_again',public.claim_daily_task((select min(task_key) from eco_today)));
reset role;
select is((select result->>'claimed' from eco_results where label='c_first_win'),'true','first_win paid after a recorded win');
select is((select result->>'already_claimed' from eco_results where label='c_first_win_again'),'true','achievement claim stays one-time');
select is((select result->>'error' from eco_results where label='c_online_10'),'achievement_not_earned','online_10 needs ten online matches (offline ignored)');
select is((select result->>'matches' from eco_results where label='c_online_10'),'1','online_10 counts only the online match');
select is((select result->>'error' from eco_results where label='c_legend'),'achievement_not_earned','legend needs three recorded matches');
select is((select result->>'claimed' from eco_results where label='c_task'),'true','daily task paid after two matches and two wins today');
select is((select result->>'already_claimed' from eco_results where label='c_task_again'),'true','daily task stays once per day');
select is((select coins from public.profiles where id=(select id from eco_users where label='C')),
 50::bigint+(select coins from public.daily_task_definitions where task_key=(select min(task_key) from eco_today)),'C paid exactly first_win plus one task');

-- O2: yesterday's online play does not count for today's tasks
update public.match_reward_events set created_at=now()-interval '2 days' where user_id=(select id from eco_users where label='D');
select set_config('request.jwt.claim.sub',(select id::text from eco_users where label='D'),true);
set local role authenticated;
insert into eco_results values('d_task',public.claim_daily_task((select min(task_key) from eco_today)));
insert into eco_results values('d_first_win',public.claim_achievement('domino_close'));
reset role;
select is((select result->>'error' from eco_results where label='d_task'),'daily_task_not_earned','older online play does not unlock today''s tasks');
select is((select result->>'claimed' from eco_results where label='d_first_win'),'true','older online play still counts for achievements');

-- O2: requirement data
select ok((select bool_and(min_matches>=1) from public.achievement_definitions),'every achievement needs recorded play');
select is((select min_wins from public.achievement_definitions where achievement_key='first_win'),1,'first_win needs a recorded win');
select is((select min_matches from public.achievement_definitions where achievement_key='regular_25'),25,'regular_25 checked exactly');
select ok((select min_matches=10 and online_only from public.achievement_definitions where achievement_key='online_10'),'online_10 checked exactly, online only');
select ok((select online_only from public.daily_task_definitions where task_key='play_online'),'play_online counts online only');
select is((select min_matches_today from public.daily_task_definitions where task_key='play_online'),
 (select target from public.daily_task_definitions where task_key='play_online'),'play_online checked exactly');
select ok(not has_function_privilege('authenticated','dominonline_private.online_play_record(uuid,timestamptz)','EXECUTE'),'play record helper is private');
select ok(not has_function_privilege('authenticated','dominonline_private.completed_play_record(uuid,timestamptz,boolean)','EXECUTE'),'completed record helper is private');

-- O2: gift gate. E is new with no online matches.
create temporary table eco_gift_target as select username from public.profiles where id=(select id from eco_users where label='F');
grant select on eco_gift_target to authenticated;
update public.profiles set coins=10000 where id=(select id from eco_users where label='E');
-- Offline matches never open the gift gate.
insert into dominonline_private.offline_matches(user_id,status,started_at,finished_at,won)
select (select id from eco_users where label='E'),'finished',now()-interval '1 hour',now()-interval '50 minute',true from generate_series(1,6);
select set_config('request.jwt.claim.sub',(select id::text from eco_users where label='E'),true);
set local role authenticated;
select throws_ok(format('select public.gift_cosmetic(%L,%L,%L::uuid)',
 (select username from eco_gift_target),'drink_lemon_tea',gen_random_uuid()),
 'P0001','gift_sender_too_new','new account without online play cannot gift');
reset role;
select is((select coins from public.profiles where id=(select id from eco_users where label='E')),10000::bigint,'refused gift debits nothing');
update public.profiles set created_at=now()-interval '400 days' where id=(select id from eco_users where label='E');
set local role authenticated;
select throws_ok(format('select public.gift_cosmetic(%L,%L,%L::uuid)',
 (select username from eco_gift_target),'drink_lemon_tea',gen_random_uuid()),
 'P0001','gift_sender_too_new','account age alone no longer opens the gift gate (online matches only)');
reset role;
-- B: 4 online matches on an old account is still not enough; the 5th opens the gate.
insert into public.match_reward_events(user_id,match_id,mode,xp_rule_source,coin_rule_source)
select (select id from eco_users where label='B'),gen_random_uuid(),'online','online_match_complete','online_match_complete' from generate_series(1,3);
update public.profiles set coins=10000,created_at=now()-interval '400 days' where id=(select id from eco_users where label='B');
select set_config('request.jwt.claim.sub',(select id::text from eco_users where label='B'),true);
set local role authenticated;
select throws_ok(format('select public.gift_cosmetic(%L,%L,%L::uuid)',
 (select username from eco_gift_target),'drink_lemon_tea',gen_random_uuid()),
 'P0001','gift_sender_too_new','four online matches are not enough');
reset role;
insert into public.match_reward_events(user_id,match_id,mode,xp_rule_source,coin_rule_source)
values((select id from eco_users where label='B'),gen_random_uuid(),'online','online_match_complete','online_match_complete');
select ok(position('3 days' in pg_get_functiondef('dominonline_private.gift_cosmetic(text,text,uuid,text)'::regprocedure))=0,'live gift_cosmetic has no account-age rule');
set local role authenticated;
select throws_ok(format('select public.gift_cosmetic(%L,%L,%L::uuid)',
 (select username from eco_gift_target),'drink_lemon_tea',gen_random_uuid()),
 'P0001','gift_level_required','five online matches pass the new-sender gate');
reset role;

-- O3: privileges
select ok(not has_function_privilege('anon','public.verify_table_props(uuid,text[])','EXECUTE'),'anon cannot verify props');
select ok(not has_function_privilege('authenticated','public.verify_table_props(uuid,text[])','EXECUTE'),'players cannot verify props');
select ok(not has_function_privilege('authenticated','public.verify_table_gift(uuid,uuid,text)','EXECUTE'),'players cannot verify gifts');
select ok(not has_function_privilege('authenticated','dominonline_private.verify_table_gift(uuid,uuid,text)','EXECUTE'),'private gift check closed to players');
select ok(has_function_privilege('service_role','public.verify_table_props(uuid,text[])','EXECUTE'),'service role verifies props');
select ok(has_function_privilege('service_role','public.verify_table_gift(uuid,uuid,text)','EXECUTE'),'service role verifies gifts');

-- O3: table props. A owns tea and an expired copper hookah.
select dominonline_private.grant_cosmetic((select id from eco_users where label='A'),'drink_classic_tea','admin_grant','eco:tea',1,null);
select dominonline_private.grant_cosmetic((select id from eco_users where label='A'),'prop_hookah_copper','admin_grant','eco:hookah',1,null);
update public.player_inventory set acquired_at=now()-interval '2 days',expires_at=now()-interval '1 day'
 where user_id=(select id from eco_users where label='A') and item_id=(select id from public.cosmetic_items where item_key='prop_hookah_copper');
set local role service_role;
insert into eco_results values('props',to_jsonb(public.verify_table_props((select id from eco_users where label='A'),
 array['prop_hookah_royal','drink_classic_tea','bogus',null,'drink_classic_tea','prop_hookah_copper'])));
insert into eco_results values('props_none',to_jsonb(public.verify_table_props((select id from eco_users where label='B'),array['drink_classic_tea'])));
insert into eco_results values('props_null',to_jsonb(public.verify_table_props((select id from eco_users where label='A'),null)));
reset role;
select is((select result from eco_results where label='props'),'["drink_classic_tea"]'::jsonb,'only owned, unexpired keys come back, once');
select is((select result from eco_results where label='props_none'),'[]'::jsonb,'non-owner gets nothing');
select is((select result from eco_results where label='props_null'),'[]'::jsonb,'null key list gives empty array');

-- O3: table gift receipt. A paid for a lemon tea to C.
create temporary table eco_gift(id uuid primary key);
grant select on eco_gift to service_role;
with debit as (select * from dominonline_private.apply_coins((select id from eco_users where label='A'),-1,'purchase','table_gift:eco'))
insert into dominonline_private.social_table_gifts(id,match_id,from_user,to_user,item_key,coin_cost,coin_balance,coin_transaction_id,idempotency_key,request_fingerprint)
select gen_random_uuid(),gen_random_uuid(),(select id from eco_users where label='A'),(select id from eco_users where label='C'),
 'drink_lemon_tea',30,d.coin_balance,d.transaction_id,gen_random_uuid(),extensions.digest('eco','sha256') from debit d
returning id;
insert into eco_gift select id from dominonline_private.social_table_gifts where from_user=(select id from eco_users where label='A');
set local role service_role;
select ok(public.verify_table_gift((select id from eco_users where label='A'),(select id from eco_gift),'drink_lemon_tea'),'paid receipt verifies');
select ok(not public.verify_table_gift((select id from eco_users where label='A'),(select id from eco_gift),'drink_turkish_coffee'),'receipt for another drink fails');
select ok(not public.verify_table_gift((select id from eco_users where label='C'),(select id from eco_gift),'drink_lemon_tea'),'receipt from another sender fails');
select ok(not public.verify_table_gift((select id from eco_users where label='A'),gen_random_uuid(),'drink_lemon_tea'),'random UUID fails');
select ok(public.verify_table_gift(null,null,null) is false,'null input fails closed');
reset role;

select * from finish();
rollback;
