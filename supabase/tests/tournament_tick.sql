-- Rollback-only pgTAP for 20261122130000_tournament_scheduler_tick.sql (audit 1.7 backend)
-- and 20261122130200_tournaments_team_2v2_only.sql (1x1 on the roadmap).
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table tk_users(label text primary key,id uuid not null);
insert into tk_users select label,gen_random_uuid() from unnest(array['A1','A2','B1','B2','C1','C2','D1','D2','S1','S2','ADM']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','tk_'||lower(label)||substr(replace(id::text,'-',''),1,12)) from tk_users;
insert into public.user_roles(user_id,role) select id,'admin' from tk_users where label='ADM' on conflict(user_id) do update set role='admin';
create temporary table tk_out(label text primary key,j jsonb);
grant select on tk_users to authenticated,service_role;
grant select,insert on tk_out to authenticated,service_role;

-- Privileges
select ok(not has_function_privilege('authenticated','public.tournament_tick()','EXECUTE'),'players cannot run a tick');
select ok(not has_function_privilege('anon','public.tournament_tick()','EXECUTE'),'anon cannot run a tick');
select ok(has_function_privilege('service_role','public.tournament_tick()','EXECUTE'),'service role runs the tick');
select ok(not has_function_privilege('authenticated','dominonline_private.tournament_tick()','EXECUTE'),'private tick closed to players');
select ok(not has_function_privilege('authenticated','public.list_pending_tournament_sessions(integer)','EXECUTE'),'players cannot list host work');

-- Two 2x2 tournaments: "launch" (all four ready, inside the window) and "noshow" (past grace, nobody ready).
insert into public.tournaments(tournament_key,name,status,format,team_mode,registration_start,registration_end,start_at,max_participants,operations_enabled)
values('qa_tick_'||replace(gen_random_uuid()::text,'-',''),'Tick launch QA','in_progress','single_elimination','team_2v2',now()-interval '2 hour',now()-interval '1 hour',now()-interval '30 minute',4,true),
      ('qa_tick_'||replace(gen_random_uuid()::text,'-',''),'Tick noshow QA','in_progress','single_elimination','team_2v2',now()-interval '2 hour',now()-interval '1 hour',now()-interval '30 minute',4,true);
insert into tk_out select case name when 'Tick launch QA' then 'launch' else 'noshow' end,jsonb_build_object('id',id) from public.tournaments where name like 'Tick % QA';
create temporary table tk_teams(label text primary key,tournament_id uuid,team_id uuid);
insert into tk_teams values
 ('A',(select (j->>'id')::uuid from tk_out where label='launch'),gen_random_uuid()),('B',(select (j->>'id')::uuid from tk_out where label='launch'),gen_random_uuid()),
 ('C',(select (j->>'id')::uuid from tk_out where label='noshow'),gen_random_uuid()),('D',(select (j->>'id')::uuid from tk_out where label='noshow'),gen_random_uuid());
insert into public.tournament_teams(id,tournament_id,name,captain_user_id)
select t.team_id,t.tournament_id,'Team '||t.label,(select id from tk_users where label=t.label||'1') from tk_teams t;
insert into public.tournament_participants(tournament_id,user_id,team_id,registration_status)
select t.tournament_id,u.id,t.team_id,'active' from tk_teams t join tk_users u on left(u.label,1)=t.label and u.label<>'ADM';
insert into public.tournament_matches(tournament_id,round_number,match_number,status,team_a_id,team_b_id,scheduled_at,ready_window_opens_at,ready_deadline_at,grace_deadline_at,schedule_revision)
values((select (j->>'id')::uuid from tk_out where label='launch'),1,1,'ready',(select team_id from tk_teams where label='A'),(select team_id from tk_teams where label='B'),
        now()-interval '1 minute',now()-interval '5 minute',now()+interval '3 minute',now()+interval '4 minute',1),
      ((select (j->>'id')::uuid from tk_out where label='noshow'),1,1,'ready',(select team_id from tk_teams where label='C'),(select team_id from tk_teams where label='D'),
        now()-interval '10 minute',now()-interval '11 minute',now()-interval '5 minute',now()-interval '1 minute',1);
insert into public.tournament_match_readiness(match_id,user_id,schedule_revision,ready_at)
select m.id,p.user_id,1,now()-interval '30 second' from public.tournament_matches m join public.tournament_participants p on p.tournament_id=m.tournament_id
where m.tournament_id=(select (j->>'id')::uuid from tk_out where label='launch');

-- An old 1x1 tournament from before the 2x2-only rule (fixture bypasses triggers), in progress,
-- with a ready match whose two players are ready.
set local session_replication_role = replica;
insert into public.tournaments(tournament_key,name,status,format,team_mode,registration_start,registration_end,start_at,max_participants,operations_enabled)
values('qa_tick_'||replace(gen_random_uuid()::text,'-',''),'Tick legacy solo QA','in_progress','single_elimination','solo_1v1',now()-interval '2 hour',now()-interval '1 hour',now()-interval '30 minute',2,true),
      ('qa_tick_'||replace(gen_random_uuid()::text,'-',''),'Tick legacy draft QA','draft','single_elimination','solo_1v1',now()+interval '1 hour',now()+interval '2 hour',now()+interval '3 hour',2,false);
set local session_replication_role = origin;
insert into tk_out select case name when 'Tick legacy solo QA' then 'solo' else 'solo_draft' end,jsonb_build_object('id',id) from public.tournaments where name like 'Tick legacy % QA';
insert into public.tournament_participants(tournament_id,user_id,registration_status)
select (select (j->>'id')::uuid from tk_out where label='solo'),id,'active' from tk_users where label in('S1','S2');
insert into public.tournament_matches(tournament_id,round_number,match_number,status,participant_a_id,participant_b_id,scheduled_at,ready_window_opens_at,ready_deadline_at,grace_deadline_at,schedule_revision)
select t.id,1,1,'ready',
 (select p.id from public.tournament_participants p where p.tournament_id=t.id order by p.user_id limit 1),
 (select p.id from public.tournament_participants p where p.tournament_id=t.id order by p.user_id desc limit 1),
 now()-interval '1 minute',now()-interval '5 minute',now()+interval '3 minute',now()+interval '4 minute',1
from public.tournaments t where t.id=(select (j->>'id')::uuid from tk_out where label='solo');
insert into public.tournament_match_readiness(match_id,user_id,schedule_revision,ready_at)
select m.id,p.user_id,1,now()-interval '30 second' from public.tournament_matches m join public.tournament_participants p on p.tournament_id=m.tournament_id
where m.tournament_id=(select (j->>'id')::uuid from tk_out where label='solo');

-- Players cannot tick.
select set_config('request.jwt.claim.sub',(select id::text from tk_users where label='A1'),true);
set local role authenticated;
select throws_ok('select public.tournament_tick()','42501',null,'authenticated tick denied');
reset role;

set local role service_role;
insert into tk_out values('tick1',public.tournament_tick());
insert into tk_out values('tick2',public.tournament_tick());
insert into tk_out values('pending',public.list_pending_tournament_sessions(10));
reset role;
select is((select j->>'sessions_opened' from tk_out where label='tick1'),'1','first tick opens one session (the 2x2 match)');
select is((select j->'failures' from tk_out where label='tick1'),'[]'::jsonb,'first tick has no failures');
select is((select j->>'sessions_opened' from tk_out where label='tick2'),'0','second tick opens nothing new');
select is((select count(*) from public.match_sessions where tournament_id=(select (j->>'id')::uuid from tk_out where label='launch')),1::bigint,'exactly one session for the ready match');
select is((select status from public.match_sessions where tournament_id=(select (j->>'id')::uuid from tk_out where label='launch')),'requested','session waits for a game host');
select is((select expected_player_count from public.match_sessions where tournament_id=(select (j->>'id')::uuid from tk_out where label='launch')),4,'session is four-player');
select is((select count(*) from public.match_session_players sp join public.match_sessions s on s.id=sp.match_session_id
 where s.tournament_id=(select (j->>'id')::uuid from tk_out where label='launch')),4::bigint,'session carries all four seats');
select is((select count(*) from public.match_sessions where tournament_id=(select (j->>'id')::uuid from tk_out where label='noshow')),0::bigint,'missed match gets no session');
select is((select count(*) from dominonline_private.tournament_operations_audit where tournament_id=(select (j->>'id')::uuid from tk_out where label='noshow') and action='no_show'),1::bigint,'no-show case recorded once across two ticks');
select ok((select count(*)>0 from public.player_notifications where user_id in(select id from tk_users where label in('A1','A2','B1','B2'))),'players get match notifications');
select ok((select bool_and(wins=0 and losses=0) from public.tournament_participants where tournament_id=(select (j->>'id')::uuid from tk_out where label='noshow')),'tick never invents a result');
select is((select jsonb_array_length(j) from tk_out where label='pending'),1,'host sees one unclaimed session');
select is((select j->0->>'expected_player_count' from tk_out where label='pending'),'4','pending session states its size');
select is((select jsonb_array_length(j->0->'players') from tk_out where label='pending'),4,'pending session lists its seats');

-- 1x1 is on the roadmap.
select is((select count(*) from public.match_sessions where tournament_id=(select (j->>'id')::uuid from tk_out where label='solo')),0::bigint,'tick opens no session for an old in-progress 1x1 match');
select throws_ok($$insert into public.tournaments(tournament_key,name,status,format,team_mode,registration_start,registration_end,start_at,max_participants)
 values('qa_solo_new','Solo new','draft','single_elimination','solo_1v1',now(),now()+interval '1 hour',now()+interval '2 hour',2)$$,
 'P0001','tournament_solo_roadmap','new 1x1 tournament refused');
select throws_ok(format('update public.tournaments set team_mode=%L where id=%L','solo_1v1',(select j->>'id' from tk_out where label='launch')),
 'P0001','tournament_solo_roadmap','2x2 tournament cannot switch to 1x1');
select throws_ok(format('update public.tournaments set status=%L where id=%L','in_progress',(select j->>'id' from tk_out where label='solo_draft')),
 'P0001','tournament_solo_roadmap','old 1x1 tournament cannot start');
select throws_ok(format($$insert into public.match_sessions(tournament_id,tournament_match_id,session_type,status,expected_player_count)
 values(%L,(select id from public.tournament_matches where tournament_id=%L),'tournament','requested',2)$$,
 (select j->>'id' from tk_out where label='solo'),(select j->>'id' from tk_out where label='solo')),
 'P0001','tournament_solo_roadmap','no two-player tournament session can be opened');
update public.tournaments set name='Tick legacy draft QA renamed' where id=(select (j->>'id')::uuid from tk_out where label='solo_draft');
select is((select name from public.tournaments where id=(select (j->>'id')::uuid from tk_out where label='solo_draft')),'Tick legacy draft QA renamed','old 1x1 row can still be edited');
update public.tournaments set status='cancelled' where id=(select (j->>'id')::uuid from tk_out where label='solo_draft');
select is((select status from public.tournaments where id=(select (j->>'id')::uuid from tk_out where label='solo_draft')),'cancelled','old 1x1 row can still be cancelled');
select is((select count(*) from public.tournaments where name like 'Tick legacy % QA%'),2::bigint,'old 1x1 rows are kept');

-- The admin create RPC path is refused too.
select set_config('request.jwt.claim.sub',(select id::text from tk_users where label='ADM'),true);
set local role authenticated;
select throws_ok($$select public.admin_tournament_action(null,'create',jsonb_build_object('tournament_key','qa_solo_rpc','name','Solo RPC',
 'format','single_elimination','team_mode','solo_1v1','registration_start',now(),'registration_end',now()+interval '1 hour',
 'start_at',now()+interval '2 hour','max_participants',2))$$,'P0001','tournament_solo_roadmap','admin create of a 1x1 tournament refused');
insert into tk_out values('rpc_2v2',public.admin_tournament_action(null,'create',jsonb_build_object('tournament_key','qa_team_rpc'||substr(md5(random()::text),1,8),'name','Team RPC',
 'format','single_elimination','team_mode','team_2v2','registration_start',now(),'registration_end',now()+interval '1 hour',
 'start_at',now()+interval '2 hour','max_participants',4)));
reset role;
select is((select j->>'team_mode' from tk_out where label='rpc_2v2'),'team_2v2','admin create of a 2x2 tournament still works');

select * from finish();
rollback;
