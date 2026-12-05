-- Rollback-only contract suite for player ID numbers (2026-11-29).
begin;
create extension if not exists pgtap with schema extensions;
set local search_path = public, extensions;
select no_plan();

create temporary table pn_users(label text primary key, id uuid not null, name text not null);
insert into pn_users
select label, gen_random_uuid(), 'PN QA ' || label || ' ' || substr(gen_random_uuid()::text,1,8)
from unnest(array['A','B','Guest']) label;
insert into auth.users(id,email,raw_user_meta_data,is_anonymous)
select id, id || '@example.invalid',
       jsonb_build_object('username','pn_' || substr(replace(id::text,'-',''),1,17),'display_name',name),
       label='Guest' from pn_users;
grant select on pn_users to authenticated, anon;
create temporary table pn_outputs(label text primary key, result jsonb not null);
grant select, insert, update on pn_outputs to authenticated;
create function pg_temp.pn_login(who text) returns void language plpgsql as $$
begin
 perform set_config('request.jwt.claim.sub',(select id::text from pg_temp.pn_users where label=who),true);
 perform set_config('request.jwt.claims',(select jsonb_build_object('sub',id,'role','authenticated','is_anonymous',label='Guest')::text
   from pg_temp.pn_users where label=who),true);
end $$;
grant execute on function pg_temp.pn_login(text) to authenticated;
alter table pn_users add column num bigint;
update pn_users u set num=p.player_number from public.profiles p where p.id=u.id;
create function pg_temp.pn_number(who text) returns bigint language sql as $$
 select u.num from pg_temp.pn_users u where u.label=who $$;
grant execute on function pg_temp.pn_number(text) to authenticated;

-- Assignment.
select ok((select bool_and(player_number between 10000000 and 99999999) from public.profiles), 'every profile has an 8-digit number');
select is((select count(distinct player_number) from public.profiles), (select count(*) from public.profiles), 'numbers are unique');
select is((select is_nullable from information_schema.columns where table_schema='public' and table_name='profiles' and column_name='player_number')::text, 'NO', 'player_number is required');
select ok(not has_function_privilege('anon','public.send_friend_request_by_number(bigint)','EXECUTE'), 'anon cannot add by number');
select ok(has_function_privilege('authenticated','public.send_friend_request_by_number(bigint)','EXECUTE'), 'players can add by number');
select ok(not has_column_privilege('authenticated','public.profiles','player_number','UPDATE'), 'players cannot change their number');

-- Own number is readable through the profile row.
set local role authenticated;
select pg_temp.pn_login('A');
select is((select p.player_number from public.profiles p where p.id=(select id from pn_users where label='A')),
  pg_temp.pn_number('A'), 'player reads own number');

-- Sending by number.
select is(public.send_friend_request_by_number(123)->>'error', 'social_number_invalid', 'short number rejected');
select is(public.send_friend_request_by_number(null)->>'error', 'social_number_invalid', 'null number rejected');
select is(public.send_friend_request_by_number(pg_temp.pn_number('A'))->>'error', 'social_self_denied', 'cannot add yourself');
select is(public.send_friend_request_by_number(pg_temp.pn_number('Guest'))->>'error', 'social_user_not_found', 'guests cannot be added');
insert into pn_outputs values ('request', public.send_friend_request_by_number(pg_temp.pn_number('B')));
select is((select result->>'direction' from pn_outputs where label='request'), 'outgoing', 'request sent by number');
select is((select result->>'friend_id' from pn_outputs where label='request'), (select id::text from pn_users where label='B'), 'request targets the numbered player');
select is(public.send_friend_request_by_number(pg_temp.pn_number('B'))->>'id',
  (select result->>'id' from pn_outputs where label='request'), 'repeat request is idempotent');

-- B sees it and accepts; both lists carry the number.
select pg_temp.pn_login('B');
select is((public.list_friends()->'friends'->0->>'player_number')::bigint, pg_temp.pn_number('A'), 'incoming row shows the sender number');
select is(public.respond_friend_request((select (result->>'id')::uuid from pn_outputs where label='request'), true)->>'status',
  'accepted', 'accepted');
select pg_temp.pn_login('A');
select is((public.list_friends()->'friends'->0->>'player_number')::bigint, pg_temp.pn_number('B'), 'friend row shows the number');

-- Guests cannot use it.
select pg_temp.pn_login('Guest');
select is(public.send_friend_request_by_number(pg_temp.pn_number('A'))->>'error', 'social_auth_required', 'guest cannot add friends');
reset role;

-- Attempt budget: 30 lookups an hour, misses included.
select pg_temp.pn_login('A');
select is((select count(*)::integer from generate_series(1,40) g
  where public.send_friend_request_by_number(10000000 + g)->>'error' = 'social_lookup_limit'), 40 - (30 - 4),
  'lookups beyond 30 per hour are refused (4 counted lookups above)');
reset role;
-- New signups get a number automatically.
insert into auth.users(id,email,raw_user_meta_data)
values ('99999999-9999-4999-8999-999999999999','pn-new@example.invalid','{"username":"pn_newcomer","display_name":"Yeni"}');
select ok((select player_number between 10000000 and 99999999 from public.profiles where id='99999999-9999-4999-8999-999999999999'),
  'new signup gets a number');

select * from finish();
rollback;
