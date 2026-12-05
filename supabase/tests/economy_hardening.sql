-- Rollback-only pgTAP for 20261129170000_economy_hardening.sql (I8 + I10).
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path = public, extensions;
select no_plan();

create temporary table eh_users(label text primary key, id uuid not null, is_anon boolean not null default false);
insert into eh_users(label, id, is_anon) values
  ('OFF', gen_random_uuid(), false),
  ('OLD', gen_random_uuid(), false),
  ('STR', gen_random_uuid(), false),
  ('PEND', gen_random_uuid(), false),
  ('OTHER', gen_random_uuid(), false),
  ('BANNED', gen_random_uuid(), false),
  ('GUEST', gen_random_uuid(), true);

insert into auth.users(id, email, raw_user_meta_data, is_anonymous)
select id,
       case when is_anon then null else id || '@example.invalid' end,
       jsonb_build_object('username', 'eh_' || lower(label) || substr(replace(id::text, '-', ''), 1, 10), 'display_name', 'EcoHard ' || label),
       is_anon
from eh_users;

create temporary table eh_out(label text primary key, j jsonb);
grant select on eh_users to anon, authenticated, service_role;
grant select, insert on eh_out to anon, authenticated, service_role;

create function pg_temp.eh_uid(p_label text) returns uuid language sql as $$
  select id from pg_temp.eh_users where label = p_label;
$$;
create function pg_temp.eh_login(p_label text) returns void language plpgsql as $$
declare r record;
begin
  select id, is_anon into r from pg_temp.eh_users where label = p_label;
  perform set_config('request.jwt.claim.sub', r.id::text, true);
  perform set_config('request.jwt.claims', jsonb_build_object('sub', r.id, 'role', 'authenticated', 'is_anonymous', r.is_anon)::text, true);
end $$;
grant execute on function pg_temp.eh_uid(text), pg_temp.eh_login(text) to anon, authenticated, service_role;

-- 1. Metadata & privileges
select ok((select bool_and(online_only) from public.achievement_definitions where coins >= 100),
  'every achievement paying >= 100 coins is online_only');
select ok((select bool_and(not online_only) from public.achievement_definitions where coins < 100),
  'small achievements (< 100 coins) may still count offline play');
select is((select min_streak from public.achievement_definitions where achievement_key = 'streak_3'), 3, 'streak_3 requires 3 consecutive wins');
select is((select min_streak from public.achievement_definitions where achievement_key = 'streak_10'), 10, 'streak_10 requires 10 consecutive wins');
select ok((select bool_and(min_streak = 0) from public.achievement_definitions where achievement_key not in ('streak_3', 'streak_10')),
  'non-streak achievements have min_streak = 0');
select ok(not has_function_privilege('authenticated', 'dominonline_private.best_win_streak(uuid,timestamptz,boolean)', 'EXECUTE'),
  'best_win_streak helper is private');
select ok(not has_function_privilege('anon', 'public.list_my_pending_match_rewards()', 'EXECUTE'),
  'anon cannot list pending match rewards');
select ok(has_function_privilege('authenticated', 'public.list_my_pending_match_rewards()', 'EXECUTE'),
  'authenticated can list pending match rewards');

-- 2. I10: Offline farming cannot claim >= 100 coin achievements, but small (< 100) still work.
insert into dominonline_private.offline_matches(user_id, status, started_at, finished_at, won)
select pg_temp.eh_uid('OFF'), 'finished',
       now() - (g * interval '10 minute') - interval '4 minute',
       now() - (g * interval '10 minute'),
       true
from generate_series(1, 25) g;

select pg_temp.eh_login('OFF');
set local role authenticated;
insert into eh_out values
  ('off_first_win', public.claim_achievement('first_win')),
  ('off_blitz', public.claim_achievement('blitz_win')),
  ('off_legend', public.claim_achievement('legend')),
  ('off_streak3', public.claim_achievement('streak_3')),
  ('off_streak10', public.claim_achievement('streak_10')),
  ('off_big_hand', public.claim_achievement('big_hand')),
  ('off_dry_win', public.claim_achievement('dry_win')),
  ('off_regular25', public.claim_achievement('regular_25')),
  ('off_closer50', public.claim_achievement('closer_50'));
reset role;

select is((select j->>'claimed' from eh_out where label = 'off_first_win'), 'true', 'offline wins still unlock first_win (50 coins)');
select is((select j->>'claimed' from eh_out where label = 'off_blitz'), 'true', 'offline wins still unlock blitz_win (75 coins)');
select is((select j->>'error' from eh_out where label = 'off_legend'), 'achievement_not_earned', 'offline wins cannot unlock legend (500 coins)');
select is((select j->>'online_only' from eh_out where label = 'off_legend'), 'true', 'legend error reports online_only=true');
select is((select j->>'matches' from eh_out where label = 'off_legend'), '0', 'legend ignores offline matches');
select is((select j->>'error' from eh_out where label = 'off_streak3'), 'achievement_not_earned', 'offline wins cannot unlock streak_3 (100 coins)');
select is((select j->>'error' from eh_out where label = 'off_streak10'), 'achievement_not_earned', 'offline wins cannot unlock streak_10 (400 coins)');
select is((select j->>'error' from eh_out where label = 'off_big_hand'), 'achievement_not_earned', 'offline wins cannot unlock big_hand (100 coins)');
select is((select j->>'error' from eh_out where label = 'off_dry_win'), 'achievement_not_earned', 'offline wins cannot unlock dry_win (150 coins)');
select is((select j->>'error' from eh_out where label = 'off_regular25'), 'achievement_not_earned', 'offline wins cannot unlock regular_25 (150 coins)');
select is((select j->>'error' from eh_out where label = 'off_closer50'), 'achievement_not_earned', 'offline wins cannot unlock closer_50 (300 coins)');
select is((select coins from public.profiles where id = pg_temp.eh_uid('OFF')), 125::bigint, 'OFF received only 50 + 75 = 125 coins');

-- 3. Already-claimed achievements are never revoked.
insert into dominonline_private.achievement_claims(user_id, achievement_key)
values (pg_temp.eh_uid('OLD'), 'legend');
select pg_temp.eh_login('OLD');
set local role authenticated;
insert into eh_out values
  ('old_legend', public.claim_achievement('legend')),
  ('old_status', public.get_my_daily_status());
reset role;
select is((select j->>'already_claimed' from eh_out where label = 'old_legend'), 'true', 'already-claimed legend stays claimed');
select ok((select (j->'achievements_claimed') @> '["legend"]'::jsonb from eh_out where label = 'old_status'),
  'already-claimed legend remains in daily status');

-- 4. Streak achievements require CONSECUTIVE online wins in chronological order.
-- Pattern: W, W, L, W, W, L, W, W, L, W, W, L, W, W -> 14 online matches, 10 wins, best streak = 2.
insert into public.match_reward_events(user_id, match_id, mode, xp_rule_source, coin_rule_source, created_at)
select pg_temp.eh_uid('STR'), gen_random_uuid(), 'online',
       case when g in (3, 6, 9, 12) then 'online_match_complete' else 'online_match_win' end,
       'online_match_complete',
       now() - ((40 - g) * interval '10 minute')
from generate_series(1, 14) g;

select pg_temp.eh_login('STR');
set local role authenticated;
insert into eh_out values
  ('str_s3_fail', public.claim_achievement('streak_3')),
  ('str_s10_fail', public.claim_achievement('streak_10')),
  ('str_legend_ok', public.claim_achievement('legend'));
reset role;

select is((select j->>'error' from eh_out where label = 'str_s3_fail'), 'achievement_not_earned', '10 non-consecutive wins fail streak_3');
select is((select j->>'streak' from eh_out where label = 'str_s3_fail'), '2', 'best streak is 2');
select is((select j->>'streak_needed' from eh_out where label = 'str_s3_fail'), '3', 'streak_3 reports streak_needed=3');
select is((select j->>'error' from eh_out where label = 'str_s10_fail'), 'achievement_not_earned', '10 non-consecutive wins fail streak_10');
select is((select j->>'streak_needed' from eh_out where label = 'str_s10_fail'), '10', 'streak_10 reports streak_needed=10');
select is((select j->>'claimed' from eh_out where label = 'str_legend_ok'), 'true', 'verified online matches unlock legend (500 coins)');

-- Add 1 win (extends trailing W, W to W, W, W = streak 3), then 1 loss -> best streak stays 3.
insert into public.match_reward_events(user_id, match_id, mode, xp_rule_source, coin_rule_source, created_at)
values
  (pg_temp.eh_uid('STR'), gen_random_uuid(), 'online', 'online_match_win', 'online_match_complete', now() - interval '250 minute'),
  (pg_temp.eh_uid('STR'), gen_random_uuid(), 'online', 'online_match_complete', 'online_match_complete', now() - interval '240 minute');

select pg_temp.eh_login('STR');
set local role authenticated;
insert into eh_out values
  ('str_s3_ok', public.claim_achievement('streak_3')),
  ('str_s10_still_fail', public.claim_achievement('streak_10'));
reset role;
select is((select j->>'claimed' from eh_out where label = 'str_s3_ok'), 'true', '3 consecutive online wins unlock streak_3 even after a later loss');
select is((select j->>'error' from eh_out where label = 'str_s10_still_fail'), 'achievement_not_earned', 'streak of 3 still fails streak_10');
select is((select j->>'streak' from eh_out where label = 'str_s10_still_fail'), '3', 'best streak reported as 3');

-- Add 10 consecutive online wins -> unlocks streak_10.
insert into public.match_reward_events(user_id, match_id, mode, xp_rule_source, coin_rule_source, created_at)
select pg_temp.eh_uid('STR'), gen_random_uuid(), 'online', 'online_match_win', 'online_match_complete',
       now() - ((200 - g * 10) * interval '1 minute')
from generate_series(1, 10) g;

select pg_temp.eh_login('STR');
set local role authenticated;
insert into eh_out values ('str_s10_ok', public.claim_achievement('streak_10'));
reset role;
select is((select j->>'claimed' from eh_out where label = 'str_s10_ok'), 'true', '10 consecutive online wins unlock streak_10');

-- 5. I8: list_my_pending_match_rewards()
-- Seed PEND with:
--   * 22 recent pending online rewards (cap must return 20 newest)
--   * 1 old pending online reward (31 days ago -> excluded)
--   * 1 already-claimed online reward -> excluded
--   * 1 pending vs_computer reward -> excluded
-- And OTHER with 1 pending online reward -> excluded for PEND.
insert into public.match_reward_events(user_id, match_id, mode, xp_rule_source, coin_rule_source, created_at)
select pg_temp.eh_uid('PEND'), gen_random_uuid(), 'online',
       case when g % 2 = 0 then 'online_match_win' else 'online_match_complete' end,
       'online_match_complete',
       now() - ((25 - g) * interval '1 hour')
from generate_series(1, 22) g;

insert into public.match_reward_events(user_id, match_id, mode, xp_rule_source, coin_rule_source, created_at)
values
  (pg_temp.eh_uid('PEND'), gen_random_uuid(), 'online', 'online_match_win', 'online_match_complete', now() - interval '31 days'),
  (pg_temp.eh_uid('PEND'), gen_random_uuid(), 'vs_computer', 'vs_computer_complete', 'vs_computer_complete', now() - interval '10 minute'),
  (pg_temp.eh_uid('OTHER'), gen_random_uuid(), 'online', 'online_match_win', 'online_match_complete', now() - interval '5 minute');

insert into public.match_reward_events(id, user_id, match_id, mode, xp_rule_source, coin_rule_source, created_at)
values
  ('eeeeeeee-1111-4111-8111-111111111111', pg_temp.eh_uid('PEND'), gen_random_uuid(), 'online', 'online_match_win', 'online_match_complete', now() - interval '2 minute');

select pg_temp.eh_login('PEND');
set local role authenticated;
insert into eh_out values ('pend_preclaim', public.claim_my_match_reward('eeeeeeee-1111-4111-8111-111111111111'::uuid, 'normal'));
insert into eh_out values ('pend_list', public.list_my_pending_match_rewards());
reset role;

select is((select j->>'coins_gained' from eh_out where label = 'pend_preclaim'), '5', 'pre-claimed online reward pays 5 coins');
select ok((select not exists(
    select 1 from eh_out a, jsonb_array_elements(a.j->'rewards') x
    where a.label = 'pend_list' and x->>'id' = 'eeeeeeee-1111-4111-8111-111111111111'
)), 'already-claimed reward is excluded from list_my_pending_match_rewards');

select is((select jsonb_array_length(j->'rewards') from eh_out where label = 'pend_list'), 20, 'pending list capped at 20 recent online rewards');
select ok((select bool_and(x ? 'id' and x ? 'match_id' and x ? 'coins' and x ? 'xp' and x ? 'created_at')
           from eh_out, jsonb_array_elements(j->'rewards') x where label = 'pend_list'),
  'every pending reward has id, match_id, coins, xp, created_at');
select is((select j->'rewards'->0->>'coins' from eh_out where label = 'pend_list'), '5', 'newest pending reward shows 5 coins');
select is((select j->'rewards'->0->>'xp' from eh_out where label = 'pend_list'), '15', 'newest pending reward (win) shows 15 xp');
select ok((select bool_and((x->>'created_at')::timestamptz >= now() - interval '30 days')
           from eh_out, jsonb_array_elements(j->'rewards') x where label = 'pend_list'),
  'rewards older than 30 days are excluded');

-- Claiming the newest pending reward removes it from the list (exposing #21, still 20 items).
select pg_temp.eh_login('PEND');
set local role authenticated;
insert into eh_out values
  ('pend_claim', public.claim_my_match_reward((select (j->'rewards'->0->>'id')::uuid from eh_out where label = 'pend_list'), 'normal'));
-- Separate statement: the list must see the claim (one INSERT shares one snapshot).
insert into eh_out values
  ('pend_list_after', public.list_my_pending_match_rewards());
reset role;
select is((select j->>'coins_gained' from eh_out where label = 'pend_claim'), '5', 'pending reward claims cleanly through claim_my_match_reward');
select ok((select not exists(
    select 1 from eh_out a, jsonb_array_elements(a.j->'rewards') x
    where a.label = 'pend_list_after'
      and x->>'id' = (select b.j->'rewards'->0->>'id' from eh_out b where b.label = 'pend_list')
)), 'claimed reward no longer appears in list_my_pending_match_rewards');

-- OTHER sees only their 1 pending reward.
select pg_temp.eh_login('OTHER');
set local role authenticated;
insert into eh_out values ('other_list', public.list_my_pending_match_rewards());
reset role;
select is((select jsonb_array_length(j->'rewards') from eh_out where label = 'other_list'), 1, 'caller sees only their own pending rewards');

-- Guests and banned players are rejected.
insert into dominonline_private.player_bans(user_id, reason, banned_until)
values (pg_temp.eh_uid('BANNED'), 'economy test ban', now() + interval '1 day');

select pg_temp.eh_login('GUEST');
set local role authenticated;
insert into eh_out values ('guest_list', public.list_my_pending_match_rewards());
reset role;
select is((select j->>'error' from eh_out where label = 'guest_list'), 'reward_auth_required', 'anonymous guest rejected from list_my_pending_match_rewards');

select pg_temp.eh_login('BANNED');
set local role authenticated;
insert into eh_out values ('banned_list', public.list_my_pending_match_rewards());
reset role;
select is((select j->>'error' from eh_out where label = 'banned_list'), 'reward_auth_required', 'banned player rejected from list_my_pending_match_rewards');

select * from finish();
rollback;
