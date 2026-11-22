-- Rollback-only pgTAP for 20261122140100_bot_match_results.sql (O9) and
-- 20261122140200_quickplay_profile.sql (O10).
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table qb_users(label text primary key,id uuid not null);
insert into qb_users select label,gen_random_uuid() from unnest(array['H1','H2','H3','H4','B1','B2','N1','X1','X2']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','qb_'||lower(label)||substr(replace(id::text,'-',''),1,12)) from qb_users;
create temporary table qb_out(label text primary key,j jsonb);
grant select on qb_users to service_role;
grant select,insert on qb_out to service_role;

-- Payload in the Worker's shape. p_players: [[seat, label-or-raw-id], ...]; p_bots: jsonb or null (field omitted).
create function pg_temp.result(p_key text,p_players jsonb,p_bots jsonb,p_winner integer default 0) returns jsonb language sql as $$
 select jsonb_build_object('matchId',md5(p_key),'finalizationId',md5(p_key)||':final:v1','winner',p_winner,'completedAt',1795000000000,
  'players',(select jsonb_agg(jsonb_build_object('seat',(e->>0)::integer,'team',(e->>0)::integer%2,
     'userId',coalesce((select id::text from pg_temp.qb_users where label=e->>1),e->>1))) from jsonb_array_elements(p_players) e))
 || case when p_bots is null then '{}'::jsonb else jsonb_build_object('bot_seats',p_bots) end $$;
grant execute on function pg_temp.result(text,jsonb,jsonb,integer) to service_role;
create function pg_temp.mid(p_key text) returns uuid language sql as $$
 select (substr(md5(p_key),1,8)||'-'||substr(md5(p_key),9,4)||'-'||substr(md5(p_key),13,4)||'-'||substr(md5(p_key),17,4)||'-'||substr(md5(p_key),21,12))::uuid $$;

set local role service_role;
-- Old Worker payload (no bot_seats): unchanged behaviour.
insert into qb_out values('old',public.record_online_match_result(pg_temp.result('old','[[0,"H1"],[1,"H2"],[2,"H3"],[3,"H4"]]',null)));
insert into qb_out values('old_dup',public.record_online_match_result(pg_temp.result('old','[[0,"H1"],[1,"H2"],[2,"H3"],[3,"H4"]]',null)));
insert into qb_out values('old_three',public.record_online_match_result(pg_temp.result('old3','[[0,"H1"],[1,"H2"],[2,"H3"]]',null)));
-- 1 human + 3 bots, bot entries omitted / present with synthetic ids.
insert into qb_out values('solo',public.record_online_match_result(pg_temp.result('solo','[[0,"B1"]]','[1,2,3]')));
insert into qb_out values('solo_ids',public.record_online_match_result(pg_temp.result('solo_ids','[[0,"B1"],[1,"bot-1"],[2,"bot-2"],[3,"bot-3"]]','[1,2,3]')));
-- 2 humans on the same team against 2 bots.
insert into qb_out values('pair',public.record_online_match_result(pg_temp.result('pair','[[0,"B1"],[2,"B2"]]','[1,3]')));
-- 3 humans + 1 bot.
insert into qb_out values('trio',public.record_online_match_result(pg_temp.result('trio','[[0,"X1"],[1,"X2"],[2,"N1"]]','[3]',1)));
-- Invalid bot payloads
insert into qb_out values('bad_seat',public.record_online_match_result(pg_temp.result('bad1','[[0,"H1"],[1,"H2"],[2,"H3"]]','[4]')));
insert into qb_out values('bad_dup',public.record_online_match_result(pg_temp.result('bad2','[[0,"H1"],[1,"H2"]]','[2,2]')));
insert into qb_out values('bad_all',public.record_online_match_result(pg_temp.result('bad3','[]','[0,1,2,3]')));
insert into qb_out values('bad_type',public.record_online_match_result(pg_temp.result('bad4','[[0,"H1"],[1,"H2"],[2,"H3"]]','"3"')));
insert into qb_out values('bad_missing',public.record_online_match_result(pg_temp.result('bad5','[[0,"H1"],[1,"H2"]]','[3]')));
insert into qb_out values('bad_bot_uuid',public.record_online_match_result(pg_temp.result('bad6','[[0,"H1"],[1,"not-a-uuid"],[2,"H3"]]','[3]')));
insert into qb_out values('bad_human_on_bot',public.record_online_match_result(pg_temp.result('bad7','[[0,"H1"],[1,"H2"],[2,"H3"],[3,"H4"]]','[]')));
reset role;

select is((select j->>'recorded' from qb_out where label='old'),'true','old payload still recorded');
select is((select j->>'rated' from qb_out where label='old'),'true','old payload still rated');
select is((select jsonb_array_length(j->'rating_changes') from qb_out where label='old'),4,'old payload moves four ratings');
select is((select count(*) from public.match_reward_events where match_id=pg_temp.mid('old')),4::bigint,'old payload registers four rewards');
select is((select j->>'duplicate' from qb_out where label='old_dup'),'true','duplicate delivery stays idempotent');
select is((select j->>'error' from qb_out where label='old_three'),'result_invalid','three players without bot_seats still invalid');
select is((select j->>'error' from qb_out where label='bad_human_on_bot'),null,'empty bot_seats behaves like the old payload');

select is((select j->>'recorded' from qb_out where label='solo'),'true','1 human + 3 bots is recorded');
select is((select j->>'rated' from qb_out where label='solo'),'false','1 human + 3 bots is not rated');
select is((select j->>'rewarded' from qb_out where label='solo'),'false','1 human + 3 bots pays nothing');
select is((select count(*) from public.match_reward_events where match_id=pg_temp.mid('solo')),0::bigint,'no reward event with one human');
select is((select j->>'recorded' from qb_out where label='solo_ids'),'true','bot seat entries with synthetic ids are ignored');
select is((select bot_seats from dominonline_private.online_match_results where match_id=pg_temp.mid('solo')),array[1,2,3],'bot seats stored');

select is((select j->>'rewarded' from qb_out where label='pair'),'true','2 humans are rewarded');
select is((select j->>'rated' from qb_out where label='pair'),'false','2 humans against 2 bots are not rated');
select is((select count(*) from public.match_reward_events where match_id=pg_temp.mid('pair')),2::bigint,'reward events for the two humans only');
select is((select count(*) from public.player_ratings where user_id in(select id from qb_users where label in('B1','B2'))),0::bigint,'unrated players get no rating row');

select is((select j->>'rated' from qb_out where label='trio'),'true','3 humans + 1 bot is rated');
select is((select jsonb_array_length(j->'rating_changes') from qb_out where label='trio'),3,'only humans move rating');
select is((select count(*) from public.match_reward_events where match_id=pg_temp.mid('trio')),3::bigint,'three reward events');
select is((select xp_rule_source from public.match_reward_events where match_id=pg_temp.mid('trio') and user_id=(select id from qb_users where label='X2')),
 'online_match_win','winner gets the win rule');
-- Team 1 is X2 alone (1000) vs team 0 X1+N1 (1000): even match, winner team 1 gains 24 with K=48.
select is((select rating from public.player_ratings where user_id=(select id from qb_users where label='X2')),1024,'team rating averages humans only');

select is((select j->>'error' from qb_out where label='bad_seat'),'result_invalid','bot seat outside 0..3 refused');
select is((select j->>'error' from qb_out where label='bad_dup'),'result_invalid','repeated bot seat refused');
select is((select j->>'error' from qb_out where label='bad_all'),'result_invalid','four bots refused');
select is((select j->>'error' from qb_out where label='bad_type'),'result_invalid','non-array bot_seats refused');
select is((select j->>'error' from qb_out where label='bad_missing'),'result_invalid','missing human seat refused');
select is((select j->>'error' from qb_out where label='bad_bot_uuid'),'result_invalid','human seat needs a real user id');

-- Gift gate counts online matches without bots only.
select is((select matches from dominonline_private.online_play_record((select id from qb_users where label='B1'))),0::bigint,'bot matches do not count for the gift gate');
select is((select matches from dominonline_private.online_play_record((select id from qb_users where label='H1'))),2::bigint,'human-only matches still count (old payload + empty bot_seats)');
select is((select matches from dominonline_private.completed_play_record((select id from qb_users where label='B1'))),1::bigint,'bot matches with 2 humans still count for achievements');

-- O10: Quick Play profile
select ok(not has_function_privilege('authenticated','public.get_quickplay_profile(uuid)','EXECUTE'),'players cannot read quick play profiles');
select ok(not has_function_privilege('anon','public.get_quickplay_profile(uuid)','EXECUTE'),'anon cannot read quick play profiles');
select ok(has_function_privilege('service_role','public.get_quickplay_profile(uuid)','EXECUTE'),'service role reads quick play profiles');
insert into dominonline_private.player_bans(user_id,reason,banned_until) values
 ((select id from qb_users where label='H3'),'test ban',now()+interval '1 day'),
 ((select id from qb_users where label='H4'),'old ban',now()-interval '1 day');
update auth.users set banned_until=now()+interval '1 day' where id=(select id from qb_users where label='N1');
set local role service_role;
insert into qb_out values('p_new',public.get_quickplay_profile((select id from qb_users where label='B1')));
insert into qb_out values('p_rated',public.get_quickplay_profile((select id from qb_users where label='X2')));
insert into qb_out values('p_ban',public.get_quickplay_profile((select id from qb_users where label='H3')));
insert into qb_out values('p_old_ban',public.get_quickplay_profile((select id from qb_users where label='H4')));
insert into qb_out values('p_auth_ban',public.get_quickplay_profile((select id from qb_users where label='N1')));
insert into qb_out values('p_unknown',public.get_quickplay_profile(gen_random_uuid()));
reset role;
select is((select j from qb_out where label='p_new'),'{"banned": false, "rating": 1000, "matches": 0}'::jsonb,'new player defaults');
select is((select j from qb_out where label='p_rated'),'{"banned": false, "rating": 1024, "matches": 1}'::jsonb,'rated player profile');
select is((select j->>'banned' from qb_out where label='p_ban'),'true','admin ban blocks quick play');
select is((select j->>'banned' from qb_out where label='p_old_ban'),'false','expired ban does not');
select is((select j->>'banned' from qb_out where label='p_auth_ban'),'true','Auth ban blocks quick play');
select is((select j->>'error' from qb_out where label='p_unknown'),'quickplay_unknown_player','unknown player');

select * from finish();
rollback;
