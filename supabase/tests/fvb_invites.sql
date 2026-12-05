-- Rollback-only contract suite for friends-vs-bots invitations without codes (2026-11-29).
begin;
create extension if not exists pgtap with schema extensions;
set local search_path = public, extensions;
select no_plan();

create temporary table fvb_users(label text primary key, id uuid not null, name text not null);
insert into fvb_users
select label, gen_random_uuid(), 'FvB QA ' || label || ' ' || substr(gen_random_uuid()::text,1,8)
from unnest(array['A','B','C','Guest']) label;
insert into auth.users(id,email,raw_user_meta_data,is_anonymous)
select id, id || '@example.invalid',
       jsonb_build_object('username','fq_' || substr(replace(id::text,'-',''),1,17),'display_name',name),
       label='Guest' from fvb_users;
grant select on fvb_users to authenticated, anon;
create temporary table fvb_outputs(label text primary key, result jsonb not null);
grant select, insert, update on fvb_outputs to authenticated;
create function pg_temp.fvb_login(who text) returns void language plpgsql as $$
begin
 perform set_config('request.jwt.claim.sub',(select id::text from pg_temp.fvb_users where label=who),true);
 perform set_config('request.jwt.claims',(select jsonb_build_object('sub',id,'role','authenticated','is_anonymous',label='Guest')::text
   from pg_temp.fvb_users where label=who),true);
end $$;
grant execute on function pg_temp.fvb_login(text) to authenticated;

select ok(not has_function_privilege('anon','public.send_match_invite(uuid,text)','EXECUTE'), 'anon cannot send match invites');
select ok(has_function_privilege('authenticated','public.send_match_invite(uuid,text)','EXECUTE'), 'players can send match invites');

-- A and B become friends; C stays a stranger.
set local role authenticated;
select pg_temp.fvb_login('A');
insert into fvb_outputs values ('request', public.send_friend_request((select name from fvb_users where label='B')));
select pg_temp.fvb_login('B');
select is(public.respond_friend_request((select (result->>'id')::uuid from fvb_outputs where label='request'), true)->>'status',
  'accepted', 'fixture friendship accepted');

select is(public.register_push_device('fvb-qa-token-' || repeat('x',20),'android','az')->>'registered','true','fixture push device');

-- Sending.
select pg_temp.fvb_login('A');
select is(public.send_match_invite((select id from fvb_users where label='C'), repeat('a',32))->>'error',
  'social_friend_required', 'strangers cannot be invited');
select is(public.send_match_invite((select id from fvb_users where label='A'), repeat('a',32))->>'error',
  'social_self_denied', 'cannot invite yourself');
select is(public.send_match_invite((select id from fvb_users where label='B'), 'not-a-match')->>'error',
  'social_match_invalid', 'match id must be 32 hex characters');
select is(public.send_match_invite((select id from fvb_users where label='B'), repeat('A',32))->>'error',
  null, 'upper-case hex is normalised');
insert into fvb_outputs values ('invite', public.send_match_invite((select id from fvb_users where label='B'), repeat('b',32)));
select ok((select result ? 'id' from fvb_outputs where label='invite'), 'friend invite created');
reset role;
select is((select count(*)::integer from public.room_invites where match_id is not null
  and from_user=(select id from fvb_users where label='A')), 1, 'a newer room replaces the older pending invite');
-- Quiet hours (Baku night) suppress the outbox row but always record the notice.
select is((select count(*)::integer from dominonline_private.push_notices
  where dedupe_key='invite:' || (select result->>'id' from fvb_outputs where label='invite')), 1, 'push notice recorded for the friend');
select ok((select count(*) = 0 or bool_and(data->>'target' = 'match_invite:' || (select result->>'id' from fvb_outputs where label='invite')) from dominonline_private.push_outbox
  where data->>'invite_id' = (select result->>'id' from fvb_outputs where label='invite')), 'push target carries the invite id, never the match id');
set local role authenticated;
select pg_temp.fvb_login('A');
select is(public.send_match_invite((select id from fvb_users where label='B'), repeat('b',32))->>'id',
  (select result->>'id' from fvb_outputs where label='invite'), 're-inviting to the same match is idempotent');
reset role;
select is((select count(*)::integer from dominonline_private.push_notices where user_id=(select id from fvb_users where label='B')),
  2, 'idempotent re-invite sends no extra push');
set local role authenticated;

-- Guests (anonymous) have no social access.
select pg_temp.fvb_login('Guest');
select is(public.send_match_invite((select id from fvb_users where label='B'), repeat('c',32))->>'error',
  'social_auth_required', 'guest cannot send match invites');

-- Listing and accepting.
select pg_temp.fvb_login('C');
select is(jsonb_array_length(public.list_my_invites(true)->'invites'), 0, 'stranger sees no invite');
select is(public.accept_room_invite((select (result->>'id')::uuid from fvb_outputs where label='invite'))->>'error',
  'social_invite_denied', 'stranger cannot redeem the invite');
select pg_temp.fvb_login('B');
select is(jsonb_array_length(public.list_my_invites()->'invites'), 0, 'old clients (no opt-in) never receive match invites');
select is(public.list_my_invites(true)->'invites'->0->>'kind', 'friends_vs_bots', 'recipient sees a friends-vs-bots invite');
select ok(not ((public.list_my_invites(true)->'invites'->0) ?| array['match_id','room_code']), 'listing hides the match id');
select is(public.list_my_invites(true)->'invites'->0->>'from_user', (select id::text from fvb_users where label='A'), 'invite names the sender');
select throws_ok($$select match_id from public.room_invites$$, '42501', null, 'match id is not readable from the table');
select is((select count(*)::integer from public.room_invites), 1, 'recipient still sees own invite rows');
insert into fvb_outputs values ('accept', public.accept_room_invite((select (result->>'id')::uuid from fvb_outputs where label='invite')));
select is((select result->>'kind' from fvb_outputs where label='accept'), 'friends_vs_bots', 'accept returns the kind');
select is((select result->>'match_id' from fvb_outputs where label='accept'), repeat('b',32), 'accept returns the match id');
select is(public.accept_room_invite((select (result->>'id')::uuid from fvb_outputs where label='invite'))->>'match_id',
  repeat('b',32), 'accept retry stays idempotent while valid');
select is(jsonb_array_length(public.list_my_invites(true)->'invites'), 0, 'accepted invite leaves the list');

-- Expiry and unfriending.
select pg_temp.fvb_login('A');
insert into fvb_outputs values ('late', public.send_match_invite((select id from fvb_users where label='B'), repeat('c',32)));
reset role;
update public.room_invites set expires_at=clock_timestamp()-interval '1 second'
 where id=(select (result->>'id')::uuid from fvb_outputs where label='late');
set local role authenticated;
select pg_temp.fvb_login('B');
select is(public.accept_room_invite((select (result->>'id')::uuid from fvb_outputs where label='late'))->>'error',
  'social_invite_expired', 'expired match invite cannot be redeemed');
select pg_temp.fvb_login('A');
insert into fvb_outputs values ('unfriend', public.send_match_invite((select id from fvb_users where label='B'), repeat('d',32)));
reset role;
delete from public.friendships where least(requester,addressee)=least((select id from fvb_users where label='A'),(select id from fvb_users where label='B'))
  and greatest(requester,addressee)=greatest((select id from fvb_users where label='A'),(select id from fvb_users where label='B'));
set local role authenticated;
select pg_temp.fvb_login('B');
select is(jsonb_array_length(public.list_my_invites(true)->'invites'), 0, 'removed friend invite disappears');
select is(public.accept_room_invite((select (result->>'id')::uuid from fvb_outputs where label='unfriend'))->>'error',
  'social_friend_required', 'removed friend invite cannot be redeemed');
reset role;

-- Table integrity.
select throws_ok($$insert into public.room_invites(from_user,to_user,match_id,room_code)
  select (select id from pg_temp.fvb_users where label='A'),(select id from pg_temp.fvb_users where label='B'),repeat('e',32),'ABCDEF'$$,
  '23514', null, 'an invite cannot target a match and a room at once');
select throws_ok($$insert into public.room_invites(from_user,to_user)
  select (select id from pg_temp.fvb_users where label='A'),(select id from pg_temp.fvb_users where label='B')$$,
  '23514', null, 'an invite must target something');
select * from finish();
rollback;
