-- Rollback-only pgTAP for 20261122120050_offline_match_completion.sql.
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table om_users(label text primary key,id uuid not null);
insert into om_users select label,gen_random_uuid() from unnest(array['P','Q','R']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','om_'||lower(label)||substr(replace(id::text,'-',''),1,12)) from om_users;
create temporary table om_out(label text primary key,j jsonb);
grant select on om_users to anon,authenticated;
grant select,insert on om_out to anon,authenticated;

select ok(not has_function_privilege('anon','public.finish_offline_match(uuid,boolean)','EXECUTE'),'anon cannot finish offline matches');
select ok(not has_table_privilege('authenticated','dominonline_private.offline_matches','SELECT,INSERT,UPDATE,DELETE'),'offline match rows are private');

-- P starts two matches: the second cancels the first.
select set_config('request.jwt.claim.sub',(select id::text from om_users where label='P'),true);
set local role authenticated;
insert into om_out values('m1',public.begin_offline_match());
insert into om_out values('m2',public.begin_offline_match());
insert into om_out values('m1_finish',public.finish_offline_match((select (j->>'match_id')::uuid from om_out where label='m1'),true));
insert into om_out values('m2_short',public.finish_offline_match((select (j->>'match_id')::uuid from om_out where label='m2'),true));
reset role;
select ok((select j->>'match_id' is not null and j->>'started_at' is not null from om_out where label='m1'),'begin returns a server id and start time');
select is((select j->>'error' from om_out where label='m1_finish'),'offline_match_cancelled','a new begin cancels the open match');
select is((select j->>'error' from om_out where label='m2_short'),'offline_match_too_short','finish before 3 minutes is refused');
select ok((select (j->>'seconds_left')::integer between 170 and 180 from om_out where label='m2_short'),'refusal says how long to wait');
select is((select count(*) from public.match_reward_events where user_id=(select id from om_users where label='P')),0::bigint,'refused finish registers nothing');

-- Q cannot finish P's match.
select set_config('request.jwt.claim.sub',(select id::text from om_users where label='Q'),true);
set local role authenticated;
insert into om_out values('q_steal',public.finish_offline_match((select (j->>'match_id')::uuid from om_out where label='m2'),true));
reset role;
select is((select j->>'error' from om_out where label='q_steal'),'offline_match_not_found','another player''s match is refused');

-- After 4 minutes P finishes and claims 10 coins + 5 XP.
update dominonline_private.offline_matches set started_at=clock_timestamp()-interval '4 minute'
 where id=(select (j->>'match_id')::uuid from om_out where label='m2');
select set_config('request.jwt.claim.sub',(select id::text from om_users where label='P'),true);
set local role authenticated;
insert into om_out values('m2_done',public.finish_offline_match((select (j->>'match_id')::uuid from om_out where label='m2'),true));
insert into om_out values('m2_again',public.finish_offline_match((select (j->>'match_id')::uuid from om_out where label='m2'),false));
insert into om_out values('m2_claim',public.claim_my_match_reward((select (j->>'reward_event_id')::uuid from om_out where label='m2_done'),'normal'));
reset role;
select is((select j->>'rewarded' from om_out where label='m2_done'),'true','first offline match of the day is paid');
select is((select j->>'duplicate' from om_out where label='m2_again'),'true','repeat finish is idempotent');
select is((select j->>'reward_event_id' from om_out where label='m2_again'),(select j->>'reward_event_id' from om_out where label='m2_done'),'repeat finish returns the same reward event');
select is((select j->>'won' from om_out where label='m2_again'),'true','repeat finish cannot change the result');
select is((select j->>'coins_gained' from om_out where label='m2_claim'),'10','offline match pays 10 coins');
select is((select j->>'xp_gained' from om_out where label='m2_claim'),'5','offline match pays vs_computer XP');

-- A match older than 2 hours expires.
select set_config('request.jwt.claim.sub',(select id::text from om_users where label='P'),true);
set local role authenticated;
insert into om_out values('m3',public.begin_offline_match());
reset role;
update dominonline_private.offline_matches set started_at=clock_timestamp()-interval '3 hour'
 where id=(select (j->>'match_id')::uuid from om_out where label='m3');
set local role authenticated;
insert into om_out values('m3_late',public.finish_offline_match((select (j->>'match_id')::uuid from om_out where label='m3'),true));
reset role;
select is((select j->>'error' from om_out where label='m3_late'),'offline_match_expired','finish after 2 hours is refused');

-- R already has 15 paid matches today: the 16th is recorded but pays nothing.
insert into dominonline_private.offline_matches(user_id,status,started_at,finished_at,won,rewarded)
select (select id from om_users where label='R'),'finished',clock_timestamp()-interval '30 minute',clock_timestamp()-interval '20 minute',false,true
from generate_series(1,15);
select set_config('request.jwt.claim.sub',(select id::text from om_users where label='R'),true);
set local role authenticated;
insert into om_out values('r16',public.begin_offline_match());
reset role;
update dominonline_private.offline_matches set started_at=clock_timestamp()-interval '5 minute'
 where id=(select (j->>'match_id')::uuid from om_out where label='r16');
set local role authenticated;
insert into om_out values('r16_done',public.finish_offline_match((select (j->>'match_id')::uuid from om_out where label='r16'),true));
insert into om_out values('r_ach',public.claim_achievement('first_win'));
reset role;
select is((select j->>'rewarded' from om_out where label='r16_done'),'false','16th match of the day pays no coins');
select ok((select j->>'reward_event_id' is null from om_out where label='r16_done'),'16th match registers no reward event');
select is((select count(*) from public.match_reward_events where user_id=(select id from om_users where label='R')),0::bigint,'no claimable reward for the capped match');
select is((select j->>'claimed' from om_out where label='r_ach'),'true','capped offline matches still count toward achievements');
select is((select count(*) from dominonline_private.offline_matches where user_id=(select id from om_users where label='R') and rewarded),15::bigint,'no more than 15 paid offline matches a day');
select is((select (j->>'daily_paid_limit')::integer*(select normal_amount from public.coin_reward_rules where source='vs_computer_complete') from om_out where label='r16_done'),150::bigint,'daily offline ceiling is 15 x 10 = 150 coins');
select is((select j->>'paid_today' from om_out where label='r16_done'),'15','16th match reports the day as full');

select * from finish();
rollback;
