-- Rollback-only pgTAP for 20261122130100_admin_moderation_rewards.sql (audit 2.6.2).
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
-- (the local auth.users stand-in adds the banned_until column hosted Supabase Auth has).
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table am_users(label text primary key,id uuid not null);
insert into am_users select label,gen_random_uuid() from unnest(array['ADMIN','ADMIN2','P','Q']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','am_'||lower(label)||substr(replace(id::text,'-',''),1,10),'display_name','Mod QA '||label) from am_users;
insert into public.user_roles(user_id,role) select id,'admin' from am_users where label in('ADMIN','ADMIN2')
on conflict(user_id) do update set role='admin';
insert into auth.sessions(user_id) select id from am_users where label='P';
create temporary table am_out(label text primary key,j jsonb);
grant select on am_users to authenticated;
grant select,insert on am_out to authenticated;

-- A player gets admin_required everywhere.
select set_config('request.jwt.claim.sub',(select id::text from am_users where label='Q'),true);
set local role authenticated;
select throws_ok('select public.admin_find_players(''am_'')','42501','admin_required','player cannot search players');
select throws_ok(format('select public.admin_set_player_ban(%L::uuid,true,%L)',(select id from am_users where label='P'),'spam'),'42501','admin_required','player cannot ban');
select throws_ok('select public.admin_set_coin_reward_rule(''online_match_complete'',500,500,true,false)','42501','admin_required','player cannot edit coin rules');
select throws_ok('select public.admin_set_xp_reward_rule(''online_match_win'',500,true)','42501','admin_required','player cannot edit XP rules');
select throws_ok('select public.admin_get_audit_log()','42501','admin_required','player cannot read the audit log');
reset role;
select ok(not has_function_privilege('anon','public.admin_set_player_ban(uuid,boolean,text,integer)','EXECUTE'),'anon cannot call ban');
select ok(not has_function_privilege('authenticated','dominonline_private.require_admin()','EXECUTE'),'admin helper is private');
select ok(not has_table_privilege('authenticated','dominonline_private.player_bans','SELECT'),'ban table is private');

-- Admin search
select set_config('request.jwt.claim.sub',(select id::text from am_users where label='ADMIN'),true);
set local role authenticated;
insert into am_out values('search',public.admin_find_players('am_p'));
insert into am_out values('search_id',public.admin_find_players((select id::text from am_users where label='Q')));
insert into am_out values('search_short',public.admin_find_players('a'));
insert into am_out values('search_wild',public.admin_find_players('%%'));
reset role;
select is((select jsonb_array_length(j) from am_out where label='search'),1,'prefix search finds one player');
select is((select j->0->>'id' from am_out where label='search'),(select id::text from am_users where label='P'),'search returns the right player');
select is((select j->0->>'id' from am_out where label='search_id'),(select id::text from am_users where label='Q'),'exact id search');
select is((select j from am_out where label='search_short'),'[]'::jsonb,'one-letter query returns nothing');
select is((select j from am_out where label='search_wild'),'[]'::jsonb,'wildcards are literal');

-- Ban rules
set local role authenticated;
insert into am_out values('self',public.admin_set_player_ban((select id from am_users where label='ADMIN'),true,'testing self'));
insert into am_out values('other_admin',public.admin_set_player_ban((select id from am_users where label='ADMIN2'),true,'testing admin'));
insert into am_out values('no_reason',public.admin_set_player_ban((select id from am_users where label='P'),true,' '));
insert into am_out values('bad_days',public.admin_set_player_ban((select id from am_users where label='P'),true,'spam',0));
insert into am_out values('ban',public.admin_set_player_ban((select id from am_users where label='P'),true,'coin farming',7));
insert into am_out values('perm',public.admin_set_player_ban((select id from am_users where label='Q'),true,'cheating'));
insert into am_out values('bans',public.admin_list_bans());
reset role;
select is((select j->>'error' from am_out where label='self'),'admin_self_ban','admin cannot ban self');
select is((select j->>'error' from am_out where label='other_admin'),'admin_target_is_admin','admin cannot ban another admin');
select is((select j->>'error' from am_out where label='no_reason'),'admin_ban_reason_required','ban needs a reason');
select is((select j->>'error' from am_out where label='bad_days'),'admin_ban_days_invalid','ban length is bounded');
select is((select j->>'banned' from am_out where label='ban'),'true','temporary ban applied');
select ok((select banned_until between now()+interval '6 days' and now()+interval '8 days' from auth.users where id=(select id from am_users where label='P')),'Auth banned_until set to 7 days');
select ok((select banned_until>now()+interval '50 years' from auth.users where id=(select id from am_users where label='Q')),'no length means permanent');
select is((select count(*) from auth.sessions where user_id=(select id from am_users where label='P')),0::bigint,'ban signs the player out');
select is((select jsonb_array_length(j) from am_out where label='bans'),2,'ban list shows both bans');

-- Unban
set local role authenticated;
insert into am_out values('unban',public.admin_set_player_ban((select id from am_users where label='P'),false,'appeal accepted'));
insert into am_out values('bans_after',public.admin_list_bans());
reset role;
select is((select j->>'banned' from am_out where label='unban'),'false','unban applied');
select ok((select banned_until is null from auth.users where id=(select id from am_users where label='P')),'Auth ban cleared');
select is((select jsonb_array_length(j) from am_out where label='bans_after'),1,'ban list drops the lifted ban');

-- Reward rules
set local role authenticated;
insert into am_out values('rules',public.admin_get_reward_rules());
insert into am_out values('coin_bad',public.admin_set_coin_reward_rule('online_match_complete',5000,5000,true,false));
insert into am_out values('coin_zero',public.admin_set_coin_reward_rule('online_match_complete',0,0,true,false));
insert into am_out values('coin_unknown',public.admin_set_coin_reward_rule('nope',1,1,true,false));
insert into am_out values('coin_ok',public.admin_set_coin_reward_rule('online_match_complete',12,12,true,false));
insert into am_out values('xp_bad',public.admin_set_xp_reward_rule('online_match_win',-1,true));
insert into am_out values('xp_ok',public.admin_set_xp_reward_rule('online_match_win',20,true));
insert into am_out values('log',public.admin_get_audit_log(10));
reset role;
select is((select jsonb_array_length(j->'coin') from am_out where label='rules'),3,'admin reads coin rules');
select is((select jsonb_array_length(j->'xp') from am_out where label='rules'),6,'admin reads XP rules');
select is((select j->>'error' from am_out where label='coin_bad'),'admin_rule_invalid','coin amount is capped');
select is((select j->>'error' from am_out where label='coin_zero'),'admin_rule_invalid','enabled rule needs coins');
select is((select j->>'error' from am_out where label='coin_unknown'),'admin_rule_unknown','unknown rule rejected');
select is((select normal_amount from public.coin_reward_rules where source='online_match_complete'),12::bigint,'coin rule updated');
select is((select j->>'error' from am_out where label='xp_bad'),'admin_rule_invalid','negative XP rejected');
select is((select xp_amount from public.xp_reward_rules where source='online_match_win'),20::bigint,'XP rule updated');
select is((select jsonb_array_length(j) from am_out where label='log'),5,'audit log has two bans, one unban and two rule edits');
select is((select j->0->>'action' from am_out where label='log'),'xp_rule','audit log is newest first');
select is((select j->0->'payload'->'before'->>'xp_amount' from am_out where label='log'),'15','audit log keeps the old value');

select * from finish();
rollback;
