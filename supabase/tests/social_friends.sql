-- Rollback-only pgTAP contract suite. WRITTEN, NOT EXECUTED by this sprint.
-- Run manually against an isolated database after applying the migration.
begin;
create extension if not exists pgtap with schema extensions;
set local search_path = public, extensions;
select no_plan();

create temporary table social_users(label text primary key, id uuid not null, name text not null);
insert into social_users
select label, gen_random_uuid(), 'Social QA ' || label || ' ' || substr(gen_random_uuid()::text,1,8)
from unnest(array['A','B','C','D','Guest','Cap','Pending']) label;
insert into social_users
select 'Bulk' || n, gen_random_uuid(), 'Social bulk ' || n || ' ' || substr(gen_random_uuid()::text,1,8)
from generate_series(1,221) n;
insert into auth.users(id,email,raw_user_meta_data,is_anonymous)
select id, id || '@example.invalid',
       jsonb_build_object('username','sq_' || substr(replace(id::text,'-',''),1,17),'display_name',name),
       label='Guest' from social_users;
grant select on social_users to authenticated, anon;
create temporary table social_outputs(label text primary key, result jsonb not null);
grant select, insert, update on social_outputs to authenticated;
create function pg_temp.social_login(who text) returns void language plpgsql as $$
begin
 perform set_config('request.jwt.claim.sub',(select id::text from pg_temp.social_users where label=who),true);
 perform set_config('request.jwt.claims',(select jsonb_build_object('sub',id,'role','authenticated','is_anonymous',label='Guest')::text
   from pg_temp.social_users where label=who),true);
end $$;
grant execute on function pg_temp.social_login(text) to authenticated;

select has_table('public','friendships','friendships table exists');
select has_table('public','room_invites','room_invites table exists');
select has_table('public','social_presence','presence table exists');
select ok((select bool_and(relrowsecurity) from pg_class where oid in
 ('public.friendships'::regclass,'public.room_invites'::regclass,'public.social_presence'::regclass,
  'dominonline_private.social_invite_sends'::regclass)),'all social tables enable RLS');
select ok(not has_table_privilege('authenticated','public.friendships','INSERT,UPDATE,DELETE'), 'friendship direct writes denied');
select ok(not has_table_privilege('authenticated','public.room_invites','INSERT,UPDATE,DELETE'), 'invite direct writes denied');
select ok(not has_table_privilege('authenticated','public.social_presence','INSERT,UPDATE,DELETE'), 'presence direct writes denied');
select ok(not has_table_privilege('service_role','public.friendships','SELECT,INSERT,UPDATE,DELETE'), 'no service role table grants');
select ok(not has_table_privilege('authenticated','dominonline_private.social_invite_sends','SELECT,INSERT,UPDATE,DELETE'), 'invite budgets stay private');
select ok(not has_function_privilege('anon',p.oid,'EXECUTE') and not has_function_privilege('service_role',p.oid,'EXECUTE')
 and has_function_privilege('authenticated',p.oid,'EXECUTE'), 'authenticated-only social RPC: ' || p.proname)
from pg_proc p join pg_namespace n on n.oid=p.pronamespace where n.nspname='public'
 and p.proname in ('send_friend_request','respond_friend_request','remove_friend','list_friends','touch_presence',
 'send_room_invite','list_my_invites','accept_room_invite');
select ok(not p.prosecdef and p.proconfig @> array['search_path=""'], 'public wrapper is invoker with empty search_path: ' || p.proname)
from pg_proc p join pg_namespace n on n.oid=p.pronamespace where n.nspname='public'
 and p.proname in ('send_friend_request','respond_friend_request','remove_friend','list_friends','touch_presence',
 'send_room_invite','list_my_invites','accept_room_invite');

set local role anon;
select throws_ok('select public.list_friends()','42501',null,'anon cannot list friends');
reset role;
select pg_temp.social_login('Guest');
set local role authenticated;
select is(public.list_friends()->>'error','social_auth_required','guest account denied even with authenticated role');
select is(public.touch_presence()->>'error','social_auth_required','guest cannot announce presence');
reset role;
select pg_temp.social_login('A');
set local role authenticated;
select is(public.send_friend_request((select name from social_users where label='A'))->>'error','social_self_denied','self request denied');
select is(public.send_friend_request('%')->>'error','social_user_not_found','display name is exact, no wildcard search');
insert into social_outputs values ('request',public.send_friend_request((select name from social_users where label='B')));
select is((select result->>'status' from social_outputs where label='request'),'pending','request creates pending friendship');
select is(public.send_friend_request((select name from social_users where label='B'))->>'id',
 (select result->>'id' from social_outputs where label='request'),'duplicate request reuses row');
select is(public.respond_friend_request((select (result->>'id')::uuid from social_outputs where label='request'),true)->>'error',
 'social_request_denied','requester cannot accept own outgoing request');
select is(public.list_friends()->'friends'->0->>'direction','outgoing','sender sees outgoing direction');
reset role;
select pg_temp.social_login('C');
set local role authenticated;
select is((select count(*)::integer from public.friendships),0,'third party cannot read friendship via RLS');
select is(public.respond_friend_request((select (result->>'id')::uuid from social_outputs where label='request'),true)->>'error',
 'social_request_denied','third party cannot accept request');
select is(public.remove_friend((select (result->>'id')::uuid from social_outputs where label='request'))->>'error',
 'social_friendship_denied','third party cannot remove request');
reset role;
select pg_temp.social_login('B');
set local role authenticated;
select is(public.list_friends()->'friends'->0->>'direction','incoming','recipient sees incoming direction');
select is(public.respond_friend_request((select (result->>'id')::uuid from social_outputs where label='request'),true)->>'status',
 'accepted','recipient accepts');
select is(public.touch_presence()->>'online','true','presence touch succeeds');
select is((select count(*)::integer from public.social_presence),1,'only own presence row visible');
reset role;
select pg_temp.social_login('A');
set local role authenticated;
select is(public.list_friends()->'friends'->0->>'friend_id',(select id::text from social_users where label='B'),'friend_id is user UUID');
select is(public.list_friends()->'friends'->0->>'online','true','friend touched within two minutes is online');
select is(public.list_friends()->'friends'->0->>'direction','accepted','accepted row direction is stable');
select is((select count(*)::integer from public.social_presence),0,'other user raw presence stays private');
reset role;
update public.social_presence set last_seen_at=clock_timestamp()-interval '121 seconds' where user_id=(select id from social_users where label='B');
set local role authenticated;
select is(public.list_friends()->'friends'->0->>'online','false','presence older than two minutes is offline');
reset role;

-- Duplicate display names must never select an arbitrary identity.
update public.profiles set display_name='Social ambiguous fixture' where id in (select id from social_users where label in ('C','D'));
set local role authenticated;
select is(public.send_friend_request('Social ambiguous fixture')->>'error','social_name_ambiguous','ambiguous exact name rejected');
reset role;
update public.profiles p set display_name=u.name from social_users u where p.id=u.id and u.label in ('C','D');
set local role authenticated;
insert into social_outputs values('decline',public.send_friend_request((select name from social_users where label='C')));
reset role;
select pg_temp.social_login('C');
set local role authenticated;
select is(public.respond_friend_request((select (result->>'id')::uuid from social_outputs where label='decline'),false)->>'status',
 'declined','recipient may decline request');
select is((select count(*)::integer from public.friendships),0,'declined request row removed');
reset role;
set local role authenticated;
insert into social_outputs values('remove',public.send_friend_request((select name from social_users where label='D')));
reset role;
select pg_temp.social_login('D');
set local role authenticated;
select is(public.respond_friend_request((select (result->>'id')::uuid from social_outputs where label='remove'),true)->>'status','accepted','second accepted relationship fixture');
reset role;
select pg_temp.social_login('C');
set local role authenticated;
select is(public.remove_friend((select (result->>'id')::uuid from social_outputs where label='remove'))->>'removed','true','either participant may remove an accepted friend');
select is((select count(*)::integer from public.friendships),0,'removed friendship no longer visible');
reset role;

-- Pending and accepted caps are exercised independently, using synthetic users.
insert into public.friendships(requester,addressee,status)
select (select id from social_users where label='Pending'),id,'pending' from social_users where label like 'Bulk%' order by label limit 20;
select pg_temp.social_login('Pending');
set local role authenticated;
select is(public.send_friend_request((select name from social_users where label='A'))->>'error','social_pending_limit','twenty outgoing requests cap');
reset role;
insert into public.friendships(requester,addressee,status)
select (select id from social_users where label='Cap'),id,'accepted' from social_users where label like 'Bulk%' order by label limit 200;
select pg_temp.social_login('Cap');
set local role authenticated;
select is(public.send_friend_request((select name from social_users where label='A'))->>'error','social_friend_limit','200 accepted friends cap on sender');
reset role;
select pg_temp.social_login('A');
set local role authenticated;
select is(public.send_friend_request((select name from social_users where label='Cap'))->>'error','social_friend_limit','200 accepted friends cap on target');
reset role;
insert into public.friendships(requester,addressee,status) values
 ((select id from social_users where label='A'),(select id from social_users where label='Cap'),'pending');
select pg_temp.social_login('Cap');
set local role authenticated;
select is(public.respond_friend_request((select id from public.friendships where requester=(select id from social_users where label='A') and addressee=auth.uid()),true)->>'error',
 'social_friend_limit','accept rechecks cap and cannot overfill');
reset role;

-- Prepare a password-protected room without revealing its password to invites.
select pg_temp.social_login('A');
insert into social_outputs values ('room',public.create_friend_room('Social invite QA','secret-password','192.168.1.5',7777,repeat('a',32),repeat('b',64)));
select public.update_friend_room((select (result->>'id')::uuid from social_outputs where label='room'),1,'open');
set local role authenticated;
select is(public.send_room_invite((select id from social_users where label='C'),(select result->>'code' from social_outputs where label='room'))->>'error',
 'social_friend_required','only accepted friend may be invited');
insert into social_outputs values('invite',public.send_room_invite((select id from social_users where label='B'),(select result->>'code' from social_outputs where label='room')));
select ok(not ((select result from social_outputs where label='invite') ?| array['password_hash','encryption_key','host']), 'invite receipt contains no transport secrets');
reset role;
select pg_temp.social_login('C');
set local role authenticated;
select is((select count(*)::integer from public.room_invites),0,'unrelated invite hidden by RLS');
select is(public.accept_room_invite((select (result->>'id')::uuid from social_outputs where label='invite'))->>'error',
 'social_invite_denied','unrelated user cannot redeem invite');
reset role;
select pg_temp.social_login('B');
set local role authenticated;
select is(public.send_room_invite((select id from social_users where label='A'),(select result->>'code' from social_outputs where label='room'))->>'error',
 'social_room_owner_required','only host may send room invitation');
select is(public.list_my_invites()->'invites'->0->>'from_user',(select id::text from social_users where label='A'),'recipient sees sender identity');
select ok(not ((public.list_my_invites()->'invites'->0) ?| array['password_hash','encryption_key','host']), 'notification has no join secrets');
insert into social_outputs values('grant',public.accept_room_invite((select (result->>'id')::uuid from social_outputs where label='invite')));
select is((select result->>'encryption_key' from social_outputs where label='grant'),repeat('b',64),'valid invite bypasses password and returns join key');
select is((select result->>'code' from social_outputs where label='grant'),(select result->>'code' from social_outputs where label='room'),'grant binds original room');
select ok(not ((select result from social_outputs where label='grant') ? 'password_hash'),'password hash never returned');
select is(public.accept_room_invite((select (result->>'id')::uuid from social_outputs where label='invite'))->>'encryption_key',repeat('b',64),'grant retry remains idempotent while valid');
select is(jsonb_array_length(public.list_my_invites()->'invites'),0,'accepted invite is no longer a notification');
reset role;
select pg_temp.social_login('A');
select public.update_friend_room((select (result->>'id')::uuid from social_outputs where label='room'),4,'open');
select pg_temp.social_login('B');
set local role authenticated;
select is(public.accept_room_invite((select (result->>'id')::uuid from social_outputs where label='invite'))->>'error','friend_room_full','valid invitation cannot bypass full room');
reset role;
select pg_temp.social_login('A');
select public.update_friend_room((select (result->>'id')::uuid from social_outputs where label='room'),1,'playing');
select pg_temp.social_login('B');
set local role authenticated;
select is(public.accept_room_invite((select (result->>'id')::uuid from social_outputs where label='invite'))->>'error','friend_room_playing','valid invitation cannot join started match');
reset role;
select pg_temp.social_login('A');
select public.update_friend_room((select (result->>'id')::uuid from social_outputs where label='room'),1,'open');
select pg_temp.social_login('B');
update public.room_invites set expires_at=clock_timestamp()-interval '1 second' where id=(select (result->>'id')::uuid from social_outputs where label='invite');
set local role authenticated;
select is(public.accept_room_invite((select (result->>'id')::uuid from social_outputs where label='invite'))->>'error','social_invite_expired','expired invite cannot release grant');
reset role;
select pg_temp.social_login('A');
-- Hourly budget remains after directory closure cascades invitations away.
insert into dominonline_private.social_invite_sends(sender_id,sent_at)
select (select id from social_users where label='A'),clock_timestamp() from generate_series(1,29);
set local role authenticated;
select is(public.send_room_invite((select id from social_users where label='B'),(select result->>'code' from social_outputs where label='room'))->>'error',
 'social_invite_limit','31st invite within rolling hour denied');
reset role;
select public.close_friend_room((select (result->>'id')::uuid from social_outputs where label='room'));
select is((select count(*)::integer from dominonline_private.social_invite_sends where sender_id=(select id from social_users where label='A')),30,'room deletion does not reset hourly budget');
select pg_temp.social_login('B');
set local role authenticated;
select is(public.accept_room_invite((select (result->>'id')::uuid from social_outputs where label='invite'))->>'error','social_invite_denied','closed/deleted room cannot be redeemed');
reset role;

-- Direct Auth deletion used by delete_my_account must cascade every social row.
select pg_temp.social_login('A');
select public.touch_presence();
insert into social_outputs values ('cascade_room',public.create_friend_room('Social cascade QA','secret-password','192.168.1.5',7777,repeat('c',32),repeat('d',64)));
insert into public.room_invites(from_user,to_user,room_id,room_code)
select (select id from social_users where label='A'),(select id from social_users where label='B'),
 (result->>'id')::uuid,result->>'code' from social_outputs where label='cascade_room';
select is((select count(*)::integer from public.room_invites where from_user=(select id from social_users where label='A')),1,'cascade fixture contains a real invitation');
delete from auth.users where id=(select id from social_users where label='A');
select is((select count(*)::integer from public.friendships where requester=(select id from social_users where label='A') or addressee=(select id from social_users where label='A')),0,'Auth deletion removes relationships');
select is((select count(*)::integer from public.room_invites where from_user=(select id from social_users where label='A') or to_user=(select id from social_users where label='A')),0,'Auth deletion removes invitations');
select is((select count(*)::integer from public.social_presence where user_id=(select id from social_users where label='A')),0,'Auth deletion removes presence');
select is((select count(*)::integer from dominonline_private.social_invite_sends where sender_id=(select id from social_users where label='A')),0,'Auth deletion removes rate history');
select * from finish();
rollback;
