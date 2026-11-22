-- Rollback-only pgTAP for 20261122150000_friends_vs_bots_daily_limit.sql (O11).
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table fv_users(label text primary key,id uuid not null);
insert into fv_users select label,gen_random_uuid() from unnest(array['F1','F2','F3','F4','G1','G2','S1']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','fv_'||lower(label)||substr(replace(id::text,'-',''),1,12)) from fv_users;
create temporary table fv_out(label text primary key,j jsonb);
grant select on fv_users to service_role,authenticated;
grant select,insert on fv_out to service_role,authenticated;
create temporary table fv_day as select dominonline_private.baku_today()::timestamp at time zone 'Asia/Baku' as day_start;
grant select on fv_day to service_role,authenticated;

-- p_players: [[seat, label], ...]; p_bots / p_mode: jsonb or null (field omitted).
create function pg_temp.result(p_key text,p_players jsonb,p_bots jsonb,p_mode jsonb,p_winner integer default 0) returns jsonb language sql as $$
 select jsonb_build_object('matchId',md5(p_key),'finalizationId',md5(p_key)||':final:v1','winner',p_winner,'completedAt',1795000000000,
  'players',(select jsonb_agg(jsonb_build_object('seat',(e->>0)::integer,'team',(e->>0)::integer%2,
     'userId',coalesce((select id::text from pg_temp.fv_users where label=e->>1),e->>1))) from jsonb_array_elements(p_players) e))
 || case when p_bots is null then '{}'::jsonb else jsonb_build_object('bot_seats',p_bots) end
 || case when p_mode is null then '{}'::jsonb else jsonb_build_object('mode',p_mode) end $$;
grant execute on function pg_temp.result(text,jsonb,jsonb,jsonb,integer) to service_role;
create function pg_temp.mid(p_key text) returns uuid language sql as $$
 select (substr(md5(p_key),1,8)||'-'||substr(md5(p_key),9,4)||'-'||substr(md5(p_key),13,4)||'-'||substr(md5(p_key),17,4)||'-'||substr(md5(p_key),21,12))::uuid $$;
create function pg_temp.uid(p_label text) returns uuid language sql as $$ select id from pg_temp.fv_users where label=p_label $$;

select ok(not has_table_privilege('authenticated','dominonline_private.fvb_match_players','SELECT,INSERT,UPDATE,DELETE'),'friends_vs_bots rows are private');
select ok(not has_function_privilege('authenticated','public.record_online_match_result(jsonb)','EXECUTE'),'players still cannot record results');

-- Fixtures: G1 already has 14 paid offline matches today; F3 had 15 yesterday.
insert into dominonline_private.offline_matches(user_id,status,started_at,finished_at,won,rewarded)
select pg_temp.uid('G1'),'finished',now()-interval '10 minute',now()-interval '5 minute',false,true from generate_series(1,14);
insert into dominonline_private.offline_matches(user_id,status,started_at,finished_at,won,rewarded)
select pg_temp.uid('F3'),'finished',(select day_start from fv_day)-interval '2 hour',(select day_start from fv_day)-interval '1 hour',false,true
from generate_series(1,15);

set local role service_role;
-- Two friends on team 0 against bots on seats 1 and 3.
insert into fv_out values('basic',public.record_online_match_result(pg_temp.result('basic','[[0,"F1"],[2,"F2"]]','[1,3]','"friends_vs_bots"')));
insert into fv_out values('basic_dup',public.record_online_match_result(pg_temp.result('basic','[[0,"F1"],[2,"F2"]]','[1,3]','"friends_vs_bots"')));
-- Bot entries present with synthetic ids, friends on team 1, bots win.
insert into fv_out values('team1',public.record_online_match_result(pg_temp.result('team1','[[0,"bot-0"],[1,"F3"],[2,"bot-2"],[3,"F4"]]','[0,2]','"friends_vs_bots"',0)));
-- G1 (14 paid today) + G2: first match pays both (G1 reaches 15), second pays only G2.
insert into fv_out values('lim1',public.record_online_match_result(pg_temp.result('lim1','[[0,"G1"],[2,"G2"]]','[1,3]','"friends_vs_bots"')));
insert into fv_out values('lim2',public.record_online_match_result(pg_temp.result('lim2','[[0,"G1"],[2,"G2"]]','[1,3]','"friends_vs_bots"')));
-- Quick Play shape (bot_seats, no mode) is not limited.
insert into fv_out values('qp',public.record_online_match_result(pg_temp.result('qp','[[0,"G1"],[2,"G2"]]','[1,3]',null)));
-- One human + 3 bots in friends_vs_bots: recorded, nothing paid.
insert into fv_out values('solo',public.record_online_match_result(pg_temp.result('solo','[[0,"S1"]]','[1,2,3]','"friends_vs_bots"')));
-- Explicit "online" mode = old flow.
insert into fv_out values('explicit_online',public.record_online_match_result(pg_temp.result('eo','[[0,"F1"],[1,"F2"],[2,"F3"],[3,"F4"]]',null,'"online"')));
insert into fv_out values('null_mode',public.record_online_match_result(pg_temp.result('nm','[[0,"F1"],[1,"F2"],[2,"F3"],[3,"F4"]]',null,'null')));
-- Invalid payloads.
insert into fv_out values('bad_no_bots',public.record_online_match_result(pg_temp.result('b1','[[0,"F1"],[1,"F2"],[2,"F3"],[3,"F4"]]',null,'"friends_vs_bots"')));
insert into fv_out values('bad_split',public.record_online_match_result(pg_temp.result('b2','[[0,"F1"],[1,"F2"]]','[2,3]','"friends_vs_bots"')));
insert into fv_out values('bad_mode',public.record_online_match_result(pg_temp.result('b3','[[0,"F1"],[2,"F2"]]','[1,3]','"ranked"')));
insert into fv_out values('bad_mode_type',public.record_online_match_result(pg_temp.result('b4','[[0,"F1"],[2,"F2"]]','[1,3]','5')));
reset role;

select is((select j->>'recorded' from fv_out where label='basic'),'true','friends_vs_bots result recorded');
select is((select j->>'mode' from fv_out where label='basic'),'friends_vs_bots','response echoes the mode');
select is((select j->>'rated' from fv_out where label='basic'),'false','friends_vs_bots is never rated');
select is((select j->>'rewarded' from fv_out where label='basic'),'true','both friends paid');
select is((select jsonb_array_length(j->'paid_users') from fv_out where label='basic'),2,'paid_users lists both friends');
select is((select j->>'daily_paid_limit' from fv_out where label='basic'),'15','response states the shared limit');
select is((select count(*) from public.match_reward_events where match_id=pg_temp.mid('basic')),2::bigint,'two reward events');
select is((select count(distinct coin_rule_source) from public.match_reward_events where match_id=pg_temp.mid('basic') and coin_rule_source='online_match_complete'),1::bigint,'friends_vs_bots uses the online coin rule');
select is((select xp_rule_source from public.match_reward_events where match_id=pg_temp.mid('basic') and user_id=pg_temp.uid('F1')),'online_match_win','winner gets the win rule');
select is((select count(*) from dominonline_private.fvb_match_players where match_id=pg_temp.mid('basic') and paid),2::bigint,'shared counter rows written');
select is((select mode from dominonline_private.online_match_results where match_id=pg_temp.mid('basic')),'friends_vs_bots','mode stored');
select is((select j->>'duplicate' from fv_out where label='basic_dup'),'true','duplicate delivery is idempotent');
select is((select count(*) from dominonline_private.fvb_match_players where match_id=pg_temp.mid('basic')),2::bigint,'duplicate adds no counter rows');
select is((select j->'rating_changes' from fv_out where label='basic'),'[]'::jsonb,'no rating changes');
select is((select count(*) from public.player_ratings where user_id in(pg_temp.uid('G1'),pg_temp.uid('G2'))),0::bigint,'no rating rows for friends_vs_bots-only players');

select is((select j->>'rewarded' from fv_out where label='team1'),'true','friends on team 1 are valid');
select is((select xp_rule_source from public.match_reward_events where match_id=pg_temp.mid('team1') and user_id=pg_temp.uid('F4')),'online_match_complete','losing friends get the complete rule');
select is((select j->>'rewarded' from fv_out where label='team1'),'true','yesterday''s offline matches do not use today''s limit');

select is((select jsonb_array_length(j->'paid_users') from fv_out where label='lim1'),2,'15th paid match of the day still pays');
select is((select j->'unpaid_users' from fv_out where label='lim2'),jsonb_build_array(pg_temp.uid('G1')),'16th match: G1 over the shared limit');
select is((select j->'paid_users' from fv_out where label='lim2'),jsonb_build_array(pg_temp.uid('G2')),'16th match: G2 still paid');
select is((select j->>'rewarded' from fv_out where label='lim2'),'true','match counts as rewarded while one friend is paid');
select is((select count(*) from public.match_reward_events where match_id=pg_temp.mid('lim2')),1::bigint,'only one reward event over the limit');
select is((select paid from dominonline_private.fvb_match_players where match_id=pg_temp.mid('lim2') and user_id=pg_temp.uid('G1')),false,'unpaid row recorded for G1');
select is(dominonline_private.daily_paid_matches(pg_temp.uid('G1'),(select day_start from fv_day)),15,'G1 counter: 14 offline + 1 friends_vs_bots');
select is(dominonline_private.daily_paid_matches(pg_temp.uid('G2'),(select day_start from fv_day)),2,'G2 counter: two paid friends_vs_bots');

select is((select j->>'rewarded' from fv_out where label='qp'),'true','Quick Play pair is not limited');
select is((select count(*) from public.match_reward_events where match_id=pg_temp.mid('qp')),2::bigint,'Quick Play pays both');
select is((select count(*) from dominonline_private.fvb_match_players where match_id=pg_temp.mid('qp')),0::bigint,'Quick Play does not use the shared counter');
select is((select mode from dominonline_private.online_match_results where match_id=pg_temp.mid('qp')),'online','Quick Play stored as online');
select is((select j ? 'mode' from fv_out where label='qp'),false,'old response shape unchanged');

select is((select j->>'recorded' from fv_out where label='solo'),'true','one friend + 3 bots recorded');
select is((select j->>'rewarded' from fv_out where label='solo'),'false','one friend + 3 bots pays nothing');
select is((select count(*) from dominonline_private.fvb_match_players where match_id=pg_temp.mid('solo')),0::bigint,'solo uses no counter slot');

select is((select j->>'rated' from fv_out where label='explicit_online'),'true','explicit online mode = old flow');
select is((select j->>'rated' from fv_out where label='null_mode'),'true','null mode = old flow');
select is((select j->>'error' from fv_out where label='bad_no_bots'),'result_invalid','friends_vs_bots without bots refused');
select is((select j->>'error' from fv_out where label='bad_split'),'result_invalid','friends on opposite teams refused');
select is((select j->>'error' from fv_out where label='bad_mode'),'result_invalid','unknown mode refused');
select is((select j->>'error' from fv_out where label='bad_mode_type'),'result_invalid','non-string mode refused');

-- Offline after the limit: G1's offline match is recorded but unpaid.
insert into dominonline_private.offline_matches(user_id,started_at) values(pg_temp.uid('G1'),clock_timestamp()-interval '5 minute');
insert into fv_out select 'g1_open',jsonb_build_object('id',id) from dominonline_private.offline_matches where user_id=pg_temp.uid('G1') and status='open';
select set_config('request.jwt.claim.sub',pg_temp.uid('G1')::text,true);
set local role authenticated;
insert into fv_out values('g1_offline',public.finish_offline_match(
 (select (j->>'id')::uuid from fv_out where label='g1_open'),false));
reset role;
select is((select j->>'rewarded' from fv_out where label='g1_offline'),'false','offline match after the shared limit pays nothing');
select is((select j->>'paid_today' from fv_out where label='g1_offline'),'15','offline paid_today includes friends_vs_bots');

-- G2 has 2 paid friends_vs_bots; an offline match still pays.
insert into dominonline_private.offline_matches(user_id,started_at) values(pg_temp.uid('G2'),clock_timestamp()-interval '5 minute');
insert into fv_out select 'g2_open',jsonb_build_object('id',id) from dominonline_private.offline_matches where user_id=pg_temp.uid('G2') and status='open';
select set_config('request.jwt.claim.sub',pg_temp.uid('G2')::text,true);
set local role authenticated;
insert into fv_out values('g2_offline',public.finish_offline_match(
 (select (j->>'id')::uuid from fv_out where label='g2_open'),true));
reset role;
select is((select j->>'rewarded' from fv_out where label='g2_offline'),'true','offline under the limit still pays');
select is((select j->>'paid_today' from fv_out where label='g2_offline'),'3','offline paid_today: 2 friends_vs_bots + 1 offline');

-- Achievements / daily tasks: G1 today = 15 offline + 2 friends_vs_bots (one paid, one unpaid) + 1 Quick Play.
select is((select matches from dominonline_private.completed_play_record(pg_temp.uid('G1'),(select day_start from fv_day))),18::bigint,'unpaid friends_vs_bots still counts toward tasks');
select is((select wins from dominonline_private.completed_play_record(pg_temp.uid('G1'),(select day_start from fv_day))),3::bigint,'friends_vs_bots wins count');
select is((select matches from dominonline_private.completed_play_record(pg_temp.uid('G1'),null,true)),3::bigint,'online-only counts friends_vs_bots and Quick Play');
-- Gift gate: bot matches never count.
select is((select matches from dominonline_private.online_play_record(pg_temp.uid('F1'))),2::bigint,'gift gate counts only the two human-only matches');
select is((select matches from dominonline_private.online_play_record(pg_temp.uid('G1'))),0::bigint,'friends_vs_bots never opens the gift gate');

select * from finish();
rollback;
