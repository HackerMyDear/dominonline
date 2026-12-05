-- Rollback-only pgTAP for 20261129190000_computer_level_rewards.sql.
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table cl_users(label text primary key,id uuid not null);
insert into cl_users select label,gen_random_uuid() from unnest(array['W','L','O']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','cl_'||lower(label)||substr(replace(id::text,'-',''),1,12)) from cl_users;
create temporary table cl_out(label text primary key,j jsonb);
grant select on cl_users to anon,authenticated;
grant select,insert on cl_out to anon,authenticated;

select is((select count(*) from public.computer_level_rewards),7::bigint,'seven ladder levels have rewards');
select ok((select bool_and(b.win_coins>a.win_coins and b.win_xp>a.win_xp) from public.computer_level_rewards a
  join public.computer_level_rewards b on b.level=a.level+1),'each harder level pays more coins and XP');
select ok(not has_function_privilege('anon','public.begin_offline_match(integer)','EXECUTE'),'anon cannot begin a level match');
select ok(not has_table_privilege('authenticated','public.computer_level_rewards','INSERT,UPDATE,DELETE'),'players cannot change level rewards');

-- W wins level 7, L loses level 7, O uses the old no-level call.
select set_config('request.jwt.claim.sub',(select id::text from cl_users where label='W'),true);
set local role authenticated;
insert into cl_out values('w_bad',public.begin_offline_match(8));
insert into cl_out values('w',public.begin_offline_match(7));
reset role;
select set_config('request.jwt.claim.sub',(select id::text from cl_users where label='L'),true);
set local role authenticated;
insert into cl_out values('l',public.begin_offline_match(7));
reset role;
select set_config('request.jwt.claim.sub',(select id::text from cl_users where label='O'),true);
set local role authenticated;
insert into cl_out values('o',public.begin_offline_match());
reset role;
select is((select j->>'error' from cl_out where label='w_bad'),'offline_level_invalid','a level outside 1-7 is refused');
select is((select j->>'computer_level' from cl_out where label='w'),'7','begin echoes the level');
update dominonline_private.offline_matches set started_at=clock_timestamp()-interval '4 minute'
 where id in (select (j->>'match_id')::uuid from cl_out where label in ('w','l','o'));

select set_config('request.jwt.claim.sub',(select id::text from cl_users where label='W'),true);
set local role authenticated;
insert into cl_out values('w_done',public.finish_offline_match((select (j->>'match_id')::uuid from cl_out where label='w'),true));
insert into cl_out values('w_claim',public.claim_my_match_reward((select (j->>'reward_event_id')::uuid from cl_out where label='w_done'),'normal'));
reset role;
select set_config('request.jwt.claim.sub',(select id::text from cl_users where label='L'),true);
set local role authenticated;
insert into cl_out values('l_done',public.finish_offline_match((select (j->>'match_id')::uuid from cl_out where label='l'),false));
insert into cl_out values('l_claim',public.claim_my_match_reward((select (j->>'reward_event_id')::uuid from cl_out where label='l_done'),'normal'));
reset role;
select set_config('request.jwt.claim.sub',(select id::text from cl_users where label='O'),true);
set local role authenticated;
insert into cl_out values('o_done',public.finish_offline_match((select (j->>'match_id')::uuid from cl_out where label='o'),true));
insert into cl_out values('o_claim',public.claim_my_match_reward((select (j->>'reward_event_id')::uuid from cl_out where label='o_done'),'normal'));
reset role;

select is((select j->>'computer_level' from cl_out where label='w_done'),'7','finish reports the level');
select is((select j->>'coins_gained' from cl_out where label='w_claim'),'25','winning level 7 pays 25 coins');
select is((select j->>'xp_gained' from cl_out where label='w_claim'),'15','winning level 7 pays 15 XP');
select is((select j->>'coins_gained' from cl_out where label='l_claim'),'5','losing pays 5 coins');
select is((select j->>'xp_gained' from cl_out where label='l_claim'),'3','losing pays 3 XP');
select is((select j->>'coins_gained' from cl_out where label='o_claim'),'10','old app without a level keeps 10 coins');
select is((select j->>'xp_gained' from cl_out where label='o_claim'),'5','old app without a level keeps 5 XP');
select is((select coins from public.profiles where id=(select id from cl_users where label='W'))
  -(select coins from public.profiles where id=(select id from cl_users where label='L')),20::bigint,'balances differ by exactly the win bonus');

select * from finish();
rollback;
