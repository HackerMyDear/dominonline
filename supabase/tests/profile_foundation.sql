-- Run as postgres AFTER applying the migration. Requires a single connection.
-- Exercises real database roles and triggers, not the GoTrue HTTP endpoint.
-- Random fixtures use reserved .invalid emails; every write is rolled back.
-- With psql use -v ON_ERROR_STOP=1. On failure ROLLBACK/disconnect before retrying.
begin;

create temporary table dominonline_test_users (
    label text primary key,
    id uuid not null,
    username text not null
);
insert into dominonline_test_users
select label, id, 'dno_' || substr(md5(id::text), 1, 12)
from (select label, gen_random_uuid() as id from (values ('A'), ('B')) as labels(label)) as fixtures;
grant select on dominonline_test_users to anon, authenticated, service_role, supabase_auth_admin;

create function pg_temp.assert_profile_check(passed boolean, label text)
returns text language plpgsql security invoker set search_path = '' as $$
begin
    if passed is distinct from true then
        raise exception 'FAIL: %', label;
    end if;
    return 'PASS: ' || label;
end;
$$;

create function pg_temp.expect_profile_error(statement text, expected_state text, label text)
returns text language plpgsql security invoker set search_path = '' as $$
begin
    begin
        execute statement;
    exception when others then
        if sqlstate = expected_state then
            return 'PASS: ' || label;
        end if;
        -- Report only SQLSTATE, never metadata, secrets, or backend error detail.
        raise exception 'FAIL: % (expected SQLSTATE %, received %)', label, expected_state, sqlstate;
    end;
    raise exception 'FAIL: % (statement unexpectedly succeeded)', label;
end;
$$;
grant execute on function pg_temp.assert_profile_check(boolean, text),
    pg_temp.expect_profile_error(text, text, text)
    to anon, authenticated, service_role, supabase_auth_admin;

-- Use Auth's role where SET ROLE is allowed. Hosted Supabase restricts that
-- managed role, so its administrator inserts/deletes only the Auth fixtures.
-- The same real Auth INSERT trigger runs in both cases. Client-role tests below
-- always use authenticated/anon; they never fall back to administrator privileges.
do $$ begin
    if pg_has_role(current_user, 'supabase_auth_admin', 'SET') then
        set local role supabase_auth_admin;
    end if;
end $$;
insert into auth.users (id, email, raw_user_meta_data)
select a.id, a.username || '@example.invalid',
    jsonb_build_object('username', a.username, 'display_name', '  Player A  ',
        'id', b.id, 'level', 100, 'xp', 999999, 'coins', 999999)
from dominonline_test_users a cross join dominonline_test_users b
where a.label = 'A' and b.label = 'B';
insert into auth.users (id, email, raw_user_meta_data)
select id, username || '@example.invalid', jsonb_build_object('username', username)
from dominonline_test_users where label = 'B';
reset role;

select pg_temp.assert_profile_check(
    (select count(*) = 2 from public.profiles p join dominonline_test_users f on p.id = f.id),
    '1: Auth INSERT automatically creates each profile using the Auth UUID');
select pg_temp.assert_profile_check(
    (select bool_and(p.level = 1) from public.profiles p join dominonline_test_users f on p.id = f.id),
    '2: level defaults to 1 and metadata cannot override it');
select pg_temp.assert_profile_check(
    (select bool_and(p.xp = 0) from public.profiles p join dominonline_test_users f on p.id = f.id),
    '3: XP defaults to 0 and metadata cannot override it');
select pg_temp.assert_profile_check(
    (select bool_and(p.coins = 0) from public.profiles p join dominonline_test_users f on p.id = f.id),
    '4: coins default to 0 and metadata cannot override them');
select pg_temp.assert_profile_check(
    (select p.username = f.username and p.display_name = 'Player A'
     from public.profiles p join dominonline_test_users f on p.id = f.id where f.label = 'A'),
    'Validated signup names are used and display name is trimmed');
select pg_temp.assert_profile_check(
    (select p.display_name = f.username from public.profiles p
     join dominonline_test_users f on p.id = f.id where f.label = 'B'),
    'Missing display name falls back to username');

do $$ begin
    if pg_has_role(current_user, 'supabase_auth_admin', 'SET') then
        set local role supabase_auth_admin;
    end if;
end $$;
select pg_temp.expect_profile_error(format(
    'insert into auth.users (id, email, raw_user_meta_data) values (%L, %L, %L::jsonb)',
    gen_random_uuid(), 'duplicate@example.invalid',
    jsonb_build_object('username', upper(username))), '23505',
    '5: Case-insensitive duplicate username is rejected at signup')
from dominonline_test_users where label = 'A';

-- Including boundary cases, Unicode, JSON types, and a trailing newline.
select pg_temp.expect_profile_error(format(
    'insert into auth.users (id, email, raw_user_meta_data) values (%L, %L, %L::jsonb)',
    gen_random_uuid(), 'invalid@example.invalid', metadata), '23514', label)
from (values
    ('{}'::jsonb, '6: Missing username is rejected'),
    ('{"username":null}'::jsonb, 'Null username is rejected'),
    ('{"username":123}'::jsonb, 'Numeric username is rejected'),
    ('{"username":true}'::jsonb, 'Boolean username is rejected'),
    ('{"username":[]}'::jsonb, 'Array username is rejected'),
    ('{"username":"ab"}'::jsonb, 'Username shorter than 3 is rejected'),
    (jsonb_build_object('username', repeat('a', 21)), 'Username longer than 20 is rejected'),
    ('{"username":"bad-name"}'::jsonb, 'Hyphenated username is rejected'),
    ('{"username":"bad name"}'::jsonb, 'Username containing a space is rejected'),
    (jsonb_build_object('username', U&'pl\0061yer\00E9'), 'Non-ASCII username is rejected'),
    (jsonb_build_object('username', E'abc\n'), 'Username containing a newline is rejected'),
    ('{"username":"valid_name","display_name":123}'::jsonb, 'Numeric display name is rejected'),
    ('{"username":"valid_name","display_name":"   "}'::jsonb, 'Blank display name is rejected'),
    (jsonb_build_object('username', 'valid_name', 'display_name', repeat('a', 65)),
        'Display name longer than 64 is rejected')
) as invalid_signups(metadata, label);
reset role;

select pg_temp.assert_profile_check(
    not exists (select 1 from auth.users where email in ('invalid@example.invalid', 'duplicate@example.invalid')),
    'Failed signups do not leave Auth accounts behind');
select pg_temp.expect_profile_error(format(
    'update public.profiles set username = %L where id = %L', upper(a.username), b.id),
    '23505', 'Case-insensitive uniqueness also applies to trusted SQL writes')
from dominonline_test_users a cross join dominonline_test_users b where a.label = 'A' and b.label = 'B';
select pg_temp.expect_profile_error(format(
    'update public.profiles set username = %L where id = %L', 'bad-name', id),
    '23514', 'Username format is enforced on the table itself')
from dominonline_test_users where label = 'A';

select pg_temp.assert_profile_check(
    not has_table_privilege('authenticated', 'public.profiles', 'UPDATE')
    and has_column_privilege('authenticated', 'public.profiles', 'display_name', 'UPDATE')
    and not has_column_privilege('authenticated', 'public.profiles', 'coins', 'UPDATE')
    and not has_column_privilege('authenticated', 'public.profiles', 'xp', 'UPDATE')
    and not has_column_privilege('authenticated', 'public.profiles', 'level', 'UPDATE'),
    'Only display_name has a client UPDATE grant; no table-wide UPDATE grant exists');

-- Simulate authenticated request claims; no real access/refresh tokens needed.
-- Setting claims is a test/admin operation, not an Unreal capability.
select set_config('request.jwt.claim.sub', id::text, true) from dominonline_test_users where label = 'A';
select set_config('request.jwt.claims', jsonb_build_object('sub', id, 'role', 'authenticated')::text, true)
from dominonline_test_users where label = 'A';
set local role authenticated;
select pg_temp.assert_profile_check((select count(*) = 1 from public.profiles),
    'User A can read only their own profile');
select pg_temp.assert_profile_check(
    not exists (select 1 from public.profiles where id = (select id from dominonline_test_users where label = 'B')),
    'User A cannot read User B profile');
with changed as (
    update public.profiles set display_name = 'Intruder'
    where id = (select id from dominonline_test_users where label = 'B') returning id
)
select pg_temp.assert_profile_check((select count(*) = 0 from changed),
    '7: User A cannot update User B');
with changed as (
    update public.profiles set display_name = 'Player A Updated'
    where id = (select id from dominonline_test_users where label = 'A') returning id
)
select pg_temp.assert_profile_check((select count(*) = 1 from changed),
    'User A can update their own display name');
select pg_temp.assert_profile_check(
    (select updated_at > created_at from public.profiles),
    'updated_at advances automatically on a cosmetic update');

select pg_temp.expect_profile_error(
    format('update public.profiles set %I = %s where id = %L', field, attempted_value, id),
    '42501', protected_fields.label)
from dominonline_test_users cross join (values
    ('coins', '999999', '8: Client cannot directly update coins'),
    ('xp', '999999', '9: Client cannot directly update XP'),
    ('level', '100', '10: Client cannot directly update level'),
    ('username', '''renamed_user''', 'Client cannot change username'),
    ('id', '''00000000-0000-0000-0000-000000000000''', 'Client cannot reassign profile identity'),
    ('created_at', '''2000-01-01''', 'Client cannot change created_at'),
    ('updated_at', '''2000-01-01''', 'Client cannot set updated_at')
) as protected_fields(field, attempted_value, label) where dominonline_test_users.label = 'A';

select pg_temp.expect_profile_error(
    'update public.profiles set display_name = ''Injected'', coins = 999999',
    '42501', 'Mixed cosmetic/economy update is rejected atomically');
select pg_temp.assert_profile_check(
    (select display_name = 'Player A Updated' and level = 1 and xp = 0 and coins = 0 from public.profiles),
    'Denied updates leave both cosmetics and economy unchanged');
select pg_temp.expect_profile_error(
    'insert into public.profiles (id, username, display_name) values (gen_random_uuid(), ''manual'', ''Manual'')',
    '42501', 'Client cannot manually insert a profile');
select pg_temp.expect_profile_error('delete from public.profiles', '42501', 'Client cannot delete profiles');
select pg_temp.expect_profile_error('select dominonline_private.create_profile_for_auth_user()',
    '42501', 'Client cannot call the privileged signup trigger function');
select pg_temp.expect_profile_error('select dominonline_private.set_profile_updated_at()',
    '42501', 'Client cannot call the internal timestamp trigger function');
select pg_temp.expect_profile_error('update public.profiles set display_name = ''   ''',
    '23514', 'Self-service display name must not be blank');
reset role;

-- User B sees only B, and the attempted update by A left B untouched.
select set_config('request.jwt.claim.sub', id::text, true) from dominonline_test_users where label = 'B';
select set_config('request.jwt.claims', jsonb_build_object('sub', id, 'role', 'authenticated')::text, true)
from dominonline_test_users where label = 'B';
set local role authenticated;
select pg_temp.assert_profile_check(
    (select count(*) = 1 and bool_and(display_name = username) from public.profiles),
    'User B sees only their unchanged profile');
reset role;

select set_config('request.jwt.claim.sub', '', true);
select set_config('request.jwt.claims', '{}', true);
set local role authenticated;
select pg_temp.assert_profile_check((select count(*) = 0 from public.profiles),
    'Authenticated role without a user UUID cannot read profiles');
with changed as (update public.profiles set display_name = 'No UUID' returning id)
select pg_temp.assert_profile_check((select count(*) = 0 from changed),
    'Authenticated role without a user UUID cannot update profiles');
reset role;

set local role anon;
select pg_temp.expect_profile_error('select * from public.profiles', '42501', 'Anon cannot read profiles');
select pg_temp.expect_profile_error('update public.profiles set display_name = ''Anon''',
    '42501', 'Anon cannot update profiles');
reset role;

-- Future trusted server code can write these fields; no reward logic is added.
set local role service_role;
update public.profiles set level = 2, xp = 10, coins = 5
where id = (select id from dominonline_test_users where label = 'A');
select pg_temp.assert_profile_check(
    (select level = 2 and xp = 10 and coins = 5 from public.profiles
     where id = (select id from dominonline_test_users where label = 'A')),
    'Trusted server role can perform future economy writes');
reset role;

do $$ begin
    if pg_has_role(current_user, 'supabase_auth_admin', 'SET') then
        set local role supabase_auth_admin;
    end if;
end $$;
delete from auth.users where id = (select id from dominonline_test_users where label = 'B');
reset role;
select pg_temp.assert_profile_check(
    not exists (select 1 from public.profiles where id = (select id from dominonline_test_users where label = 'B')),
    'Deleting the Auth account cascades to its profile');

rollback;
select 'PASS: All test writes and helper objects rolled back' as result;
