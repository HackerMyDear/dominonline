-- Rollback-only pgTAP for Wave 6 security migrations (2026-11-23):
--   20261123100000_account_deletion_tournaments.sql (S-K2)
--   20261123110000_ban_and_guest_access.sql         (S-K4 / M1+M3, S-GUEST / M4)
--   20261123120000_online_result_m2.sql             (S-M2 / M2)
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path = public, extensions;
select no_plan();

create temporary table w6_users(label text primary key, id uuid not null, is_anon boolean not null default false);
insert into w6_users(label, id, is_anon) values
  ('P1', gen_random_uuid(), false),
  ('P2', gen_random_uuid(), false),
  ('P3', gen_random_uuid(), false),
  ('P4', gen_random_uuid(), false),
  ('BANNED', gen_random_uuid(), false),
  ('GUEST', gen_random_uuid(), true),
  ('GUEST2', gen_random_uuid(), true),
  ('ADMIN', gen_random_uuid(), false);

insert into auth.users(id, email, raw_user_meta_data, is_anonymous)
select id,
       case when is_anon then null else id || '@example.invalid' end,
       jsonb_build_object('username', 'w6_' || lower(label) || substr(replace(id::text, '-', ''), 1, 10), 'display_name', 'Wave6 ' || label),
       is_anon
from w6_users;

insert into public.user_roles(user_id, role)
select id, 'admin' from w6_users where label = 'ADMIN'
on conflict (user_id) do update set role = 'admin';

create temporary table w6_out(label text primary key, j jsonb);
create temporary table w6_names as
select u.label, p.username from w6_users u join public.profiles p on p.id = u.id;
grant select on w6_users, w6_names to anon, authenticated, service_role;
grant select, insert on w6_out to anon, authenticated, service_role;

create function pg_temp.w6_uid(p_label text) returns uuid language sql as $$
  select id from pg_temp.w6_users where label = p_label;
$$;
create function pg_temp.w6_login(p_label text) returns void language plpgsql as $$
declare r record;
begin
  select id, is_anon into r from pg_temp.w6_users where label = p_label;
  perform set_config('request.jwt.claim.sub', r.id::text, true);
  perform set_config('request.jwt.claims', jsonb_build_object('sub', r.id, 'role', 'authenticated', 'is_anonymous', r.is_anon)::text, true);
end $$;
create function pg_temp.w6_result(p_key text, p_players jsonb, p_bots jsonb default null, p_mode jsonb default null, p_winner integer default 0)
returns jsonb language sql as $$
  select jsonb_build_object(
    'matchId', md5(p_key),
    'finalizationId', md5(p_key) || ':final:v1',
    'winner', p_winner,
    'completedAt', 1795100000000,
    'players', (
      select jsonb_agg(jsonb_build_object(
        'seat', (e->>0)::integer,
        'team', (e->>0)::integer % 2,
        'userId', coalesce((select id::text from pg_temp.w6_users where label = e->>1), e->>1)
      ))
      from jsonb_array_elements(p_players) e
    )
  )
  || case when p_bots is null then '{}'::jsonb else jsonb_build_object('bot_seats', p_bots) end
  || case when p_mode is null then '{}'::jsonb else jsonb_build_object('mode', p_mode) end;
$$;
create function pg_temp.w6_mid(p_key text) returns uuid language sql as $$
  select (substr(md5(p_key),1,8)||'-'||substr(md5(p_key),9,4)||'-'||substr(md5(p_key),13,4)||'-'||substr(md5(p_key),17,4)||'-'||substr(md5(p_key),21,12))::uuid;
$$;
grant execute on function pg_temp.w6_uid(text), pg_temp.w6_login(text), pg_temp.w6_result(text, jsonb, jsonb, jsonb, integer), pg_temp.w6_mid(text)
  to anon, authenticated, service_role;

-- ================================================================================================
-- 1. S-K4 / M1: get_player_access privileges & contract
-- ================================================================================================
select ok(not has_function_privilege('anon', 'public.get_player_access(uuid)', 'EXECUTE'), 'M1: anon cannot call get_player_access');
select ok(not has_function_privilege('authenticated', 'public.get_player_access(uuid)', 'EXECUTE'), 'M1: authenticated cannot call get_player_access');
select ok(has_function_privilege('service_role', 'public.get_player_access(uuid)', 'EXECUTE'), 'M1: service_role calls get_player_access');

set local role service_role;
insert into w6_out values
  ('acc_p1', public.get_player_access(pg_temp.w6_uid('P1'))),
  ('acc_guest', public.get_player_access(pg_temp.w6_uid('GUEST'))),
  ('acc_missing', public.get_player_access(gen_random_uuid()));
reset role;

select is((select j from w6_out where label = 'acc_p1'), '{"banned": false, "exists": true, "anonymous": false, "banned_until": null}'::jsonb, 'M1: normal player access');
select is((select j from w6_out where label = 'acc_guest'), '{"banned": false, "exists": true, "anonymous": true, "banned_until": null}'::jsonb, 'M1: anonymous guest access');
select is((select j from w6_out where label = 'acc_missing'), '{"banned": false, "exists": false, "anonymous": false, "banned_until": null}'::jsonb, 'M1: unknown user access');

-- ================================================================================================
-- 2. S-K4 / M3: Ban enforcement across player RPCs + recovery after ban expires
-- ================================================================================================
-- Seed BANNED with coins, a pending match reward, and an active admin ban.
update public.profiles set coins = 5000 where id = pg_temp.w6_uid('BANNED');
insert into public.match_reward_events(id, user_id, match_id, mode, xp_rule_source, coin_rule_source)
values ('aaaaaaaa-1111-4111-8111-111111111111', pg_temp.w6_uid('BANNED'), 'bbbbbbbb-1111-4111-8111-111111111111', 'vs_computer', 'vs_computer_complete', 'vs_computer_complete');

select pg_temp.w6_login('ADMIN');
set local role authenticated;
insert into w6_out values ('ban_apply', public.admin_set_player_ban(pg_temp.w6_uid('BANNED'), true, 'wave6 test ban', 3));
reset role;
select is((select j->>'banned' from w6_out where label = 'ban_apply'), 'true', 'M3: admin applied 3-day ban');

set local role service_role;
insert into w6_out values ('acc_banned', public.get_player_access(pg_temp.w6_uid('BANNED')));
reset role;
select is((select j->>'banned' from w6_out where label = 'acc_banned'), 'true', 'M1: get_player_access reports banned=true');
select ok((select (j->>'banned_until')::timestamptz > now() from w6_out where label = 'acc_banned'), 'M1: get_player_access reports future banned_until');

-- While banned, all player RPCs reject BANNED.
select pg_temp.w6_login('BANNED');
set local role authenticated;
insert into w6_out values
  ('ban_daily_status', public.get_my_daily_status()),
  ('ban_daily_claim', public.claim_daily_reward()),
  ('ban_offline_begin', public.begin_offline_match()),
  ('ban_ad_begin', public.begin_ad_reward('free_coins')),
  ('ban_social_friends', public.list_friends()),
  ('ban_friend_room', public.create_friend_room('Banned Room', '1234', '192.168.1.5', 7777, repeat('a', 32), repeat('b', 64))),
  ('ban_rating', public.get_my_rating());
select throws_ok('select public.claim_my_match_reward(''aaaaaaaa-1111-4111-8111-111111111111''::uuid, ''normal'')', '42501', 'player_banned', 'M3: banned player cannot claim match reward');
select throws_ok('select public.get_my_match_reward(''bbbbbbbb-1111-4111-8111-111111111111''::uuid)', '42501', 'player_banned', 'M3: banned player cannot lookup match reward');
select throws_ok(format('select public.gift_cosmetic(%L, ''drink_classic_tea'', gen_random_uuid())', (select username from w6_names where label = 'P1')), 'P0001', 'gift_auth_required', 'M3: banned player cannot gift cosmetic');
select throws_ok('select public.purchase_cosmetic_with_coins(''drink_classic_tea'', gen_random_uuid())', '42501', 'cosmetic_auth_required', 'M3: banned player cannot purchase cosmetic');
reset role;

select is((select j->>'error' from w6_out where label = 'ban_daily_status'), 'daily_auth_required', 'M3: banned rejected from daily status');
select is((select j->>'error' from w6_out where label = 'ban_daily_claim'), 'daily_auth_required', 'M3: banned rejected from daily claim');
select is((select j->>'error' from w6_out where label = 'ban_offline_begin'), 'offline_auth_required', 'M3: banned rejected from offline match begin');
select is((select j->>'error' from w6_out where label = 'ban_ad_begin'), 'ad_auth_required', 'M3: banned rejected from ad grant');
select is((select j->>'error' from w6_out where label = 'ban_social_friends'), 'social_auth_required', 'M3: banned rejected from social');
select is((select j->>'error' from w6_out where label = 'ban_friend_room'), 'friend_room_auth_required', 'M3: banned rejected from friend room');
select is((select j->>'error' from w6_out where label = 'ban_rating'), 'rating_auth_required', 'M3: banned rejected from rating');

-- Expire the ban in both tables -> player works again immediately.
update dominonline_private.player_bans set banned_until = now() - interval '1 minute' where user_id = pg_temp.w6_uid('BANNED');
update auth.users set banned_until = now() - interval '1 minute' where id = pg_temp.w6_uid('BANNED');

set local role service_role;
insert into w6_out values ('acc_expired_ban', public.get_player_access(pg_temp.w6_uid('BANNED')));
reset role;
select is((select j->>'banned' from w6_out where label = 'acc_expired_ban'), 'false', 'M1: expired ban reports banned=false');

select pg_temp.w6_login('BANNED');
set local role authenticated;
insert into w6_out values
  ('unban_daily', public.claim_daily_reward()),
  ('unban_social', public.list_friends()),
  ('unban_room', public.create_friend_room('Back Online', '1234', '192.168.1.5', 7777, repeat('a', 32), repeat('b', 64))),
  ('unban_claim', public.claim_my_match_reward('aaaaaaaa-1111-4111-8111-111111111111'::uuid, 'normal'));
reset role;
select is((select j->>'claimed' from w6_out where label = 'unban_daily'), 'true', 'M3: daily works after ban expires');
select ok((select (j ? 'friends') from w6_out where label = 'unban_social'), 'M3: social works after ban expires');
select ok((select (j->>'id') is not null from w6_out where label = 'unban_room'), 'M3: friend room works after ban expires');
select is((select j->>'coins_gained' from w6_out where label = 'unban_claim'), '10', 'M3: match reward claim works after ban expires');

-- ================================================================================================
-- 3. S-GUEST / M4: Anonymous guests allowed in friend rooms, blocked in all economy/reward RPCs
-- ================================================================================================
update public.profiles set coins = 5000 where id = pg_temp.w6_uid('GUEST');

select pg_temp.w6_login('GUEST');
set local role authenticated;
insert into w6_out values
  ('guest_room_create', public.create_friend_room('Qonaq Masasi', '1234', '192.168.1.10', 7777, repeat('c', 32), repeat('d', 64))),
  ('guest_offline_begin', public.begin_offline_match()),
  ('guest_offline_finish', public.finish_offline_match(gen_random_uuid(), true)),
  ('guest_daily_status', public.get_my_daily_status()),
  ('guest_daily_claim', public.claim_daily_reward()),
  ('guest_task_claim', public.claim_daily_task('play_matches')),
  ('guest_ach_claim', public.claim_achievement('first_win')),
  ('guest_ad_status', public.get_my_ad_status()),
  ('guest_ad_begin', public.begin_ad_reward('free_coins')),
  ('guest_social', public.list_friends());
select throws_ok('select public.purchase_cosmetic_with_coins(''drink_classic_tea'', gen_random_uuid())', '42501', 'cosmetic_auth_required', 'M4: guest cannot buy from shop');
select throws_ok(format('select public.gift_cosmetic(%L, ''drink_classic_tea'', gen_random_uuid())', (select username from w6_names where label = 'P1')), 'P0001', 'gift_auth_required', 'M4: guest cannot send gift');
select throws_ok('select public.claim_my_match_reward(gen_random_uuid(), ''normal'')', '42501', 'Authentication required', 'M4: guest cannot claim match reward');
reset role;

select ok((select (j->>'id') is not null from w6_out where label = 'guest_room_create'), 'M4: guest can create a friend room');
select pg_temp.w6_login('GUEST');
set local role authenticated;
insert into w6_out values ('guest_room_open', public.update_friend_room((select (j->>'id')::uuid from w6_out where label = 'guest_room_create'), 1, 'open'));
reset role;
select is((select j->>'status' from w6_out where label = 'guest_room_open'), 'open', 'M4: guest can publish own friend room');

select pg_temp.w6_login('GUEST2');
set local role authenticated;
insert into w6_out values
  ('guest2_list', public.list_friend_rooms((select j->>'code' from w6_out where label = 'guest_room_create'))),
  ('guest2_join', public.join_friend_room((select j->>'code' from w6_out where label = 'guest_room_create'), '1234'));
reset role;
select is((select jsonb_array_length(j->'rooms') from w6_out where label = 'guest2_list'), 1, 'M4: guest can list friend rooms');
select is((select j->>'encryption_key' from w6_out where label = 'guest2_join'), repeat('d', 64), 'M4: guest can join friend room');

select is((select j->>'error' from w6_out where label = 'guest_offline_begin'), 'offline_auth_required', 'M4: guest rejected from begin_offline_match');
select is((select j->>'error' from w6_out where label = 'guest_offline_finish'), 'offline_auth_required', 'M4: guest rejected from finish_offline_match');
select is((select j->>'error' from w6_out where label = 'guest_daily_status'), 'daily_auth_required', 'M4: guest rejected from daily status');
select is((select j->>'error' from w6_out where label = 'guest_daily_claim'), 'daily_auth_required', 'M4: guest rejected from daily claim');
select is((select j->>'error' from w6_out where label = 'guest_task_claim'), 'daily_auth_required', 'M4: guest rejected from daily task claim');
select is((select j->>'error' from w6_out where label = 'guest_ach_claim'), 'daily_auth_required', 'M4: guest rejected from achievement claim');
select is((select j->>'error' from w6_out where label = 'guest_ad_status'), 'ad_auth_required', 'M4: guest rejected from ad status');
select is((select j->>'error' from w6_out where label = 'guest_ad_begin'), 'ad_auth_required', 'M4: guest rejected from ad grant');
select is((select j->>'error' from w6_out where label = 'guest_social'), 'social_auth_required', 'M4: guest rejected from social');

-- register_match_reward never creates a reward event for an anonymous user.
set local role service_role;
select ok(dominonline_private.register_match_reward(pg_temp.w6_uid('GUEST'), gen_random_uuid(), 'online', 'online_match_win') is null, 'M2/M4: register_match_reward returns null for anonymous user');
reset role;
select is((select count(*) from public.match_reward_events where user_id = pg_temp.w6_uid('GUEST')), 0::bigint, 'M2/M4: zero match_reward_events for anonymous user');

-- ================================================================================================
-- 4. S-M2 / M2: record_online_match_result (duplicate first, deleted player, anonymous player)
-- ================================================================================================
set local role service_role;
-- 4a. Match with 3 registered + 1 anonymous guest -> unrated for ALL, guest in unpaid_users, 3 registered paid.
insert into w6_out values ('m2_guest_match', public.record_online_match_result(
  pg_temp.w6_result('w6_guest_match', '[[0,"P1"],[1,"P2"],[2,"GUEST"],[3,"P3"]]')
));
-- 4b. friends_vs_bots with 1 registered + 1 anonymous guest vs 2 bots -> guest unpaid, registered paid.
insert into w6_out values ('m2_fvb_guest', public.record_online_match_result(
  pg_temp.w6_result('w6_fvb_guest', '[[0,"P1"],[2,"GUEST"]]', '[1,3]', '"friends_vs_bots"')
));
-- 4c. Match with 1 deleted (non-existent) player + 3 registered players -> succeeds, deleted skipped, 3 rated & paid.
insert into w6_out values ('m2_deleted_player', public.record_online_match_result(
  pg_temp.w6_result('w6_del_match', '[[0,"P1"],[1,"00000000-0000-4000-8000-00000000dead"],[2,"P2"],[3,"P3"]]')
));
-- 4d. Duplicate check runs BEFORE all other checks (even with otherwise invalid fields on same matchId).
insert into w6_out values ('m2_dup_first', public.record_online_match_result(
  jsonb_build_object('matchId', md5('w6_del_match'), 'finalizationId', 'bogus', 'winner', 99)
));
reset role;

select is((select j->>'recorded' from w6_out where label = 'm2_guest_match'), 'true', 'M2: match with guest is recorded');
select is((select j->>'rated' from w6_out where label = 'm2_guest_match'), 'false', 'M2: match with >=1 guest is unrated for everyone');
select is((select j->>'rewarded' from w6_out where label = 'm2_guest_match'), 'true', 'M2: registered players in guest match still rewarded');
select is((select j->'unpaid_users' from w6_out where label = 'm2_guest_match'), jsonb_build_array(pg_temp.w6_uid('GUEST')), 'M2: guest listed in unpaid_users');
select is((select count(*) from public.match_reward_events where match_id = pg_temp.w6_mid('w6_guest_match')), 3::bigint, 'M2: 3 reward events for 3 registered players, 0 for guest');

select is((select j->>'recorded' from w6_out where label = 'm2_fvb_guest'), 'true', 'M2: friends_vs_bots with guest recorded');
select is((select j->'paid_users' from w6_out where label = 'm2_fvb_guest'), jsonb_build_array(pg_temp.w6_uid('P1')), 'M2: registered host paid in friends_vs_bots');
select is((select j->'unpaid_users' from w6_out where label = 'm2_fvb_guest'), jsonb_build_array(pg_temp.w6_uid('GUEST')), 'M2: guest unpaid in friends_vs_bots');

select is((select j->>'recorded' from w6_out where label = 'm2_deleted_player'), 'true', 'M2: deleted player does not fail match recording');
select is((select j->>'rated' from w6_out where label = 'm2_deleted_player'), 'true', 'M2: remaining players on both teams are rated');
select is((select jsonb_array_length(j->'rating_changes') from w6_out where label = 'm2_deleted_player'), 3, 'M2: 3 rating changes (deleted skipped)');
select is((select j->'unpaid_users' from w6_out where label = 'm2_deleted_player'), '["00000000-0000-4000-8000-00000000dead"]'::jsonb, 'M2: deleted player listed in unpaid_users');
select is((select count(*) from public.match_reward_events where match_id = pg_temp.w6_mid('w6_del_match')), 3::bigint, 'M2: 3 reward events for remaining players');
select is((select j->>'duplicate' from w6_out where label = 'm2_dup_first'), 'true', 'M2: duplicate check runs before all other checks');

-- ================================================================================================
-- 5. S-K2: Account deletion after completed tournament with bracket + champion + online match + purchase
-- ================================================================================================
-- Give P1 a cosmetic purchase, push device, and a completed tournament where P1 is champion (participant FK).
update public.profiles set coins = 5000 where id = pg_temp.w6_uid('P1');
select pg_temp.w6_login('P1');
set local role authenticated;
insert into w6_out values ('p1_buy', public.purchase_cosmetic_with_coins('drink_classic_tea', gen_random_uuid()));
insert into w6_out values ('p1_push', public.register_push_device('fcm-token-w6-p1-0123456789abcdef', 'android', 'az'));
reset role;

-- Create a legacy solo_1v1 completed bracket with champion_participant_id pointing to P1's participant row
-- (tests the exact NO ACTION FKs on tournament_matches and tournaments.champion_participant_id).
set local session_replication_role = replica;
insert into public.tournaments(id, tournament_key, name, status, format, team_mode, registration_start, registration_end, start_at, max_participants, bracket_version, bracket_size, bracket_entrants)
values ('cccccccc-1111-4111-8111-111111111111', 'w6_del_tour', 'Wave6 Deletion Cup', 'completed', 'single_elimination', 'solo_1v1',
        now() - interval '3 hour', now() - interval '2 hour', now() - interval '1 hour', 2, 2, 2, 2);
set local session_replication_role = origin;

insert into public.tournament_participants(id, tournament_id, user_id, registration_status, rank, placement_from, placement_to, wins)
values
  ('dddddddd-1111-4111-8111-111111111111', 'cccccccc-1111-4111-8111-111111111111', pg_temp.w6_uid('P1'), 'active', 1, 1, 1, 1),
  ('dddddddd-2222-4222-8222-222222222222', 'cccccccc-1111-4111-8111-111111111111', pg_temp.w6_uid('P2'), 'eliminated', 2, 2, 2, 0);

insert into public.tournament_matches(tournament_id, round_number, match_number, participant_a_id, participant_b_id, winner_participant_id, status, completion_reason)
values ('cccccccc-1111-4111-8111-111111111111', 1, 1,
        'dddddddd-1111-4111-8111-111111111111', 'dddddddd-2222-4222-8222-222222222222', 'dddddddd-1111-4111-8111-111111111111',
        'completed', 'normal');

update public.tournaments set champion_participant_id = 'dddddddd-1111-4111-8111-111111111111'
where id = 'cccccccc-1111-4111-8111-111111111111';

-- Now P1 deletes their own account!
select pg_temp.w6_login('P1');
set local role authenticated;
insert into w6_out values ('p1_delete', public.delete_my_account('DELETE_MY_ACCOUNT'));
reset role;

select is((select j->>'deleted' from w6_out where label = 'p1_delete'), 'true', 'S-K2: delete_my_account succeeds after completed tournament + purchase + online match');
select ok(not exists(select 1 from auth.users where id = pg_temp.w6_uid('P1')), 'S-K2: auth.users row removed');
select ok(not exists(select 1 from public.profiles where id = pg_temp.w6_uid('P1')), 'S-K2: profile removed');
select ok(not exists(select 1 from public.push_devices where user_id = pg_temp.w6_uid('P1')), 'S-K2: push devices removed');
select ok(not exists(select 1 from dominonline_private.fvb_match_players where user_id = pg_temp.w6_uid('P1')), 'S-K2: fvb_match_players removed');
select ok(exists(select 1 from public.tournament_participants where id = 'dddddddd-1111-4111-8111-111111111111' and user_id is null), 'S-K2: tournament participant anonymized (user_id IS NULL)');
select is((select champion_participant_id from public.tournaments where id = 'cccccccc-1111-4111-8111-111111111111'), 'dddddddd-1111-4111-8111-111111111111'::uuid, 'S-K2: tournament champion reference preserved');
select is((select winner_participant_id from public.tournament_matches where tournament_id = 'cccccccc-1111-4111-8111-111111111111' and round_number = 1 and match_number = 1), 'dddddddd-1111-4111-8111-111111111111'::uuid, 'S-K2: tournament bracket match intact');
select ok(not exists(
  select 1 from dominonline_private.online_match_results r
  where r.rating_changes @> jsonb_build_array(jsonb_build_object('user_id', pg_temp.w6_uid('P1')::text))
), 'S-K2: deleted user UUID scrubbed from online_match_results.rating_changes');

-- Tournament details still render cleanly with anonymized participant label.
select pg_temp.w6_login('P2');
set local role authenticated;
insert into w6_out values ('tour_details_after_del', public.get_tournament_details('cccccccc-1111-4111-8111-111111111111'));
reset role;
select is((select j->'participant_labels'->>'dddddddd-1111-4111-8111-111111111111' from w6_out where label = 'tour_details_after_del'), 'Silinmiş oyunçu', 'S-K2: bracket label renders as Silinmiş oyunçu');

select * from finish();
rollback;
