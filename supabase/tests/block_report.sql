-- Rollback-only contract suite for player blocking, reporting, and server-relative invite expiry (2026-11-29).
begin;
create extension if not exists pgtap with schema extensions;
set local search_path = public, extensions;
select no_plan();

create temporary table br_users(label text primary key, id uuid not null, name text not null);
insert into br_users
select label, gen_random_uuid(), 'BR QA ' || label || ' ' || substr(gen_random_uuid()::text, 1, 8)
from unnest(array['A', 'B', 'C', 'Guest', 'Banned']) label;
insert into br_users
select 'R' || n, gen_random_uuid(), 'BR Report Target ' || n || ' ' || substr(gen_random_uuid()::text, 1, 8)
from generate_series(1, 11) n;

insert into auth.users(id, email, raw_user_meta_data, is_anonymous, banned_until)
select id, id || '@example.invalid',
       jsonb_build_object('username', 'br_' || substr(replace(id::text, '-', ''), 1, 17), 'display_name', name),
       label = 'Guest',
       case when label = 'Banned' then clock_timestamp() + interval '1 hour' else null end
from br_users;

update public.profiles set coins = 500 where id in (select id from br_users where label in ('A', 'B'));
alter table br_users add column num bigint;
update br_users u set num = p.player_number from public.profiles p where p.id = u.id;
grant select on br_users to authenticated, anon;

create temporary table br_outputs(label text primary key, result jsonb not null);
grant select, insert, update on br_outputs to authenticated;

create function pg_temp.br_login(who text) returns void language plpgsql as $$
begin
    perform set_config('request.jwt.claim.sub', (select id::text from pg_temp.br_users where label = who), true);
    perform set_config('request.jwt.claims', (select jsonb_build_object('sub', id, 'role', 'authenticated', 'is_anonymous', label = 'Guest')::text
        from pg_temp.br_users where label = who), true);
end $$;
create function pg_temp.br_id(who text) returns uuid language sql as $$
    select u.id from pg_temp.br_users u where u.label = who $$;
create function pg_temp.br_name(who text) returns text language sql as $$
    select u.name from pg_temp.br_users u where u.label = who $$;
create function pg_temp.br_number(who text) returns bigint language sql as $$
    select u.num from pg_temp.br_users u where u.label = who $$;
grant execute on function pg_temp.br_login(text), pg_temp.br_id(text), pg_temp.br_name(text), pg_temp.br_number(text) to authenticated;

-- Schema, RLS, and privilege invariants.
select has_table('public', 'player_blocks', 'player_blocks table exists');
select has_table('public', 'player_reports', 'player_reports table exists');
select ok((select bool_and(relrowsecurity) from pg_class where oid in
    ('public.player_blocks'::regclass, 'public.player_reports'::regclass)), 'block and report tables enable RLS');
select ok(not has_table_privilege('authenticated', 'public.player_blocks', 'INSERT,UPDATE,DELETE'), 'direct writes to player_blocks denied');
select ok(not has_table_privilege('authenticated', 'public.player_reports', 'SELECT,INSERT,UPDATE,DELETE'), 'player_reports has no client access');
select ok(not has_table_privilege('anon', 'public.player_blocks', 'SELECT,INSERT,UPDATE,DELETE'), 'anon has no access to player_blocks');
select ok(not has_table_privilege('anon', 'public.player_reports', 'SELECT,INSERT,UPDATE,DELETE'), 'anon has no access to player_reports');
select ok(not has_function_privilege('anon', p.oid, 'EXECUTE')
    and not has_function_privilege('service_role', p.oid, 'EXECUTE')
    and has_function_privilege('authenticated', p.oid, 'EXECUTE'),
    'authenticated-only safety RPC: ' || p.proname)
from pg_proc p join pg_namespace n on n.oid = p.pronamespace
where n.nspname = 'public'
  and p.proname in ('block_player', 'unblock_player', 'list_blocked_players', 'report_player');
select ok(not p.prosecdef and p.proconfig @> array['search_path=""'], 'public wrapper is invoker with empty search_path: ' || p.proname)
from pg_proc p join pg_namespace n on n.oid = p.pronamespace
where n.nspname = 'public'
  and p.proname in ('block_player', 'unblock_player', 'list_blocked_players', 'report_player');

set local role anon;
select throws_ok('select public.list_blocked_players()', '42501', null, 'anon cannot list blocked players');
reset role;

-- Guests and banned players are rejected via social_caller().
set local role authenticated;
select pg_temp.br_login('Guest');
select is(public.block_player(pg_temp.br_id('A'))->>'error', 'social_auth_required', 'guest cannot block');
select is(public.unblock_player(pg_temp.br_id('A'))->>'error', 'social_auth_required', 'guest cannot unblock');
select is(public.list_blocked_players()->>'error', 'social_auth_required', 'guest cannot list blocked');
select is(public.report_player(pg_temp.br_id('A'), 'spam', null)->>'error', 'social_auth_required', 'guest cannot report');

select pg_temp.br_login('Banned');
select is(public.block_player(pg_temp.br_id('A'))->>'error', 'social_auth_required', 'banned player cannot block');
select is(public.list_blocked_players()->>'error', 'social_auth_required', 'banned player cannot list blocked');
select is(public.report_player(pg_temp.br_id('A'), 'spam', null)->>'error', 'social_auth_required', 'banned player cannot report');
reset role;

-- Prepare accepted friendship, a hosted friend room, a room invite, and an FvB match invite between A and B.
select pg_temp.br_login('A');
set local role authenticated;
insert into br_outputs values ('req_ab', public.send_friend_request(pg_temp.br_name('B')));
select pg_temp.br_login('B');
select is(public.respond_friend_request((select (result->>'id')::uuid from br_outputs where label = 'req_ab'), true)->>'status',
    'accepted', 'A and B become friends');
reset role;

select pg_temp.br_login('A');
insert into br_outputs values ('room_a', public.create_friend_room('BR Room A', 'secret123', '192.168.1.9', 7777, repeat('a', 32), repeat('b', 64)));
select public.update_friend_room((select (result->>'id')::uuid from br_outputs where label = 'room_a'), 1, 'open');
select pg_temp.br_login('B');
insert into br_outputs values ('room_b', public.create_friend_room('BR Room B', 'secret456', '192.168.1.10', 7777, repeat('c', 32), repeat('d', 64)));
select public.update_friend_room((select (result->>'id')::uuid from br_outputs where label = 'room_b'), 1, 'open');

set local role authenticated;
select pg_temp.br_login('A');
select ok((public.send_room_invite(pg_temp.br_id('B'), (select result->>'code' from br_outputs where label = 'room_a')) ? 'id'),
    'fixture room invite sent before block');
select ok((public.send_match_invite(pg_temp.br_id('B'), repeat('e', 32)) ? 'id'),
    'fixture match invite sent before block');

-- Check server_now + expires_in_seconds on list_my_invites (I6 clock skew).
select pg_temp.br_login('B');
select ok((public.list_my_invites(true) ? 'server_now'), 'list_my_invites returns server_now');
select ok(((public.list_my_invites(true)->'invites'->0->>'expires_in_seconds')::integer > 0), 'invite carries positive expires_in_seconds');

-- Self-block and unknown target checks.
select pg_temp.br_login('A');
select is(public.block_player(pg_temp.br_id('A'))->>'error', 'social_self_denied', 'cannot block yourself');
select is(public.block_player(gen_random_uuid())->>'error', 'social_user_not_found', 'cannot block nonexistent player');

-- A blocks B: removes friendship and pending invites in both directions; idempotent.
select is(public.block_player(pg_temp.br_id('B'))->>'blocked', 'true', 'A blocks B');
select is(public.block_player(pg_temp.br_id('B'))->>'blocked', 'true', 'blocking again is idempotent');
select is(jsonb_array_length(public.list_friends()->'friends'), 0, 'blocking deletes friendship for blocker');
select is((select count(*)::integer from public.player_blocks), 1, 'blocker reads own block row via RLS');
select is(jsonb_array_length(public.list_blocked_players()->'blocked'), 1, 'list_blocked_players returns blocked player');
select is(public.list_blocked_players()->'blocked'->0->>'user_id', pg_temp.br_id('B')::text, 'blocked row has user_id');
select is(public.list_blocked_players()->'blocked'->0->>'display_name', pg_temp.br_name('B'), 'blocked row has display_name');
select is((public.list_blocked_players()->'blocked'->0->>'player_number')::bigint, pg_temp.br_number('B'), 'blocked row has player_number');

select pg_temp.br_login('B');
select is(jsonb_array_length(public.list_friends()->'friends'), 0, 'blocking deletes friendship for blocked player');
select is(jsonb_array_length(public.list_my_invites(true)->'invites'), 0, 'blocking deletes pending invites');
select is((select count(*)::integer from public.player_blocks), 0, 'blocked player cannot see block row via RLS');
select is(jsonb_array_length(public.list_blocked_players()->'blocked'), 0, 'blocked list is empty for B');

-- Blocking stops friend requests (without revealing block to B), room invites, match invites, and table gifts in EITHER direction.
select is(public.send_friend_request(pg_temp.br_name('A'))->>'error', 'social_user_not_found', 'blocked player by-name lookup gets social_user_not_found');
select is(public.send_friend_request_by_number(pg_temp.br_number('A'))->>'error', 'social_user_not_found', 'blocked player by-number lookup gets social_user_not_found');
select is(public.send_room_invite(pg_temp.br_id('A'), (select result->>'code' from br_outputs where label = 'room_b'))->>'error',
    'social_blocked', 'blocked player cannot send room invite');
select is(public.send_match_invite(pg_temp.br_id('A'), repeat('f', 32))->>'error',
    'social_blocked', 'blocked player cannot send match invite');

select pg_temp.br_login('A');
select is(public.send_friend_request(pg_temp.br_name('B'))->>'error', 'social_blocked', 'blocker by-name request stops with social_blocked');
select is(public.send_friend_request_by_number(pg_temp.br_number('B'))->>'error', 'social_blocked', 'blocker by-number request stops with social_blocked');
select is(public.send_room_invite(pg_temp.br_id('B'), (select result->>'code' from br_outputs where label = 'room_a'))->>'error',
    'social_blocked', 'blocker cannot send room invite');
select is(public.send_match_invite(pg_temp.br_id('B'), repeat('f', 32))->>'error',
    'social_blocked', 'blocker cannot send match invite');
reset role;

-- Table gifts stopped in both directions with no coin debit.
insert into public.match_sessions(id, session_type, status, expected_player_count, server_instance_id, last_heartbeat_at, expires_at)
values ('86666666-6666-4666-8666-666666666666', 'normal_online', 'in_progress', 2, '87777777-7777-4777-8777-777777777777',
        clock_timestamp(), clock_timestamp() + interval '1 hour');
insert into dominonline_private.match_server_credentials(session_id, proof_hash, instance_id, startup_nonce, registered_at)
values ('86666666-6666-4666-8666-666666666666', extensions.digest('br-gift-fixture', 'sha256'),
        '87777777-7777-4777-8777-777777777777', gen_random_uuid(), clock_timestamp());
insert into public.match_session_players(match_session_id, user_id, seat_index, team_index, assignment_status)
select '86666666-6666-4666-8666-666666666666', id, case label when 'A' then 0 else 1 end, case label when 'A' then 0 else 1 end, 'connected'
from br_users where label in ('A', 'B');

set local role authenticated;
select pg_temp.br_login('A');
select is(public.send_table_gift('86666666-6666-4666-8666-666666666666', pg_temp.br_id('B'), 'drink_classic_tea', gen_random_uuid())->>'error',
    'social_blocked', 'blocker cannot send table gift to blocked player');
select pg_temp.br_login('B');
select is(public.send_table_gift('86666666-6666-4666-8666-666666666666', pg_temp.br_id('A'), 'drink_classic_tea', gen_random_uuid())->>'error',
    'social_blocked', 'blocked player cannot send table gift to blocker');
reset role;
select is((select coins::integer from public.profiles where id = pg_temp.br_id('A')), 500, 'blocked table gift debited no coins from A');
select is((select coins::integer from public.profiles where id = pg_temp.br_id('B')), 500, 'blocked table gift debited no coins from B');

-- Only the blocker can unblock; afterwards B can send a friend request again.
set local role authenticated;
select pg_temp.br_login('B');
select is(public.unblock_player(pg_temp.br_id('A'))->>'unblocked', 'true', 'unblock by non-blocker is a no-op');
select is(public.send_friend_request_by_number(pg_temp.br_number('A'))->>'error', 'social_user_not_found', 'B could not undo A block');
select pg_temp.br_login('A');
select is(public.unblock_player(pg_temp.br_id('B'))->>'unblocked', 'true', 'A unblocks B');
select is(jsonb_array_length(public.list_blocked_players()->'blocked'), 0, 'blocked list empty after unblock');
select pg_temp.br_login('B');
select is(public.send_friend_request_by_number(pg_temp.br_number('A'))->>'direction', 'outgoing', 'after unblock B can add A again');

-- Reports: validation, 1/target/day, 10/reporter/day, and no client read access.
select pg_temp.br_login('A');
select throws_ok('select * from public.player_reports', '42501', null, 'authenticated cannot read player_reports');
select is(public.report_player(pg_temp.br_id('A'), 'abuse', null)->>'error', 'social_self_denied', 'cannot report yourself');
select is(public.report_player(pg_temp.br_id('B'), 'rude', null)->>'error', 'social_report_reason_invalid', 'invalid report reason rejected');
select is(public.report_player(pg_temp.br_id('B'), 'abuse', repeat('x', 301))->>'error', 'social_report_details_invalid', 'details above 300 chars rejected');
select is(public.report_player(pg_temp.br_id('B'), 'abuse', E'bad\ntext')->>'error', 'social_report_details_invalid', 'control chars in details rejected');
select is(public.report_player(pg_temp.br_id('R1'), 'abuse', 'Harassment')->>'reported', 'true', 'valid abuse report accepted');
select is(public.report_player(pg_temp.br_id('R1'), 'spam', null)->>'error', 'social_report_duplicate', 'second report for same target today denied');
select is(public.report_player(pg_temp.br_id('R2'), 'cheating', null)->>'reported', 'true', 'cheating reason accepted');
select is(public.report_player(pg_temp.br_id('R3'), 'name', null)->>'reported', 'true', 'name reason accepted');
select is(public.report_player(pg_temp.br_id('R4'), 'spam', null)->>'reported', 'true', 'spam reason accepted');
select is(public.report_player(pg_temp.br_id('R5'), 'other', repeat('z', 300))->>'reported', 'true', 'other reason with 300-char details accepted');
select is(public.report_player(pg_temp.br_id('R6'), 'other', null)->>'reported', 'true', '6th daily report accepted');
select is(public.report_player(pg_temp.br_id('R7'), 'other', null)->>'reported', 'true', '7th daily report accepted');
select is(public.report_player(pg_temp.br_id('R8'), 'other', null)->>'reported', 'true', '8th daily report accepted');
select is(public.report_player(pg_temp.br_id('R9'), 'other', null)->>'reported', 'true', '9th daily report accepted');
select is(public.report_player(pg_temp.br_id('R10'), 'other', null)->>'reported', 'true', '10th daily report accepted');
select is(public.report_player(pg_temp.br_id('R11'), 'other', null)->>'error', 'social_report_limit', '11th daily report denied');

-- Account deletion cascades blocks and reports.
select is(public.block_player(pg_temp.br_id('C'))->>'blocked', 'true', 'fixture block for cascade');
reset role;
delete from auth.users where id = pg_temp.br_id('A');
select is((select count(*)::integer from public.player_blocks where blocker = pg_temp.br_id('A') or blocked = pg_temp.br_id('A')),
    0, 'Auth deletion cascades player_blocks');
select is((select count(*)::integer from public.player_reports where reporter = pg_temp.br_id('A') or target = pg_temp.br_id('A')),
    0, 'Auth deletion cascades player_reports');

select * from finish();
rollback;
