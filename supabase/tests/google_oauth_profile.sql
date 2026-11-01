begin;

create temporary table google_profile_fixtures (
    label text primary key,
    id uuid not null
);

insert into google_profile_fixtures values
    ('google_named','11111111-2222-4333-8444-555555555555'),
    ('google_fallback','aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee'),
    ('password','12345678-1234-4234-9234-123456789abc');

insert into auth.users (id,email,raw_user_meta_data,raw_app_meta_data)
select id,'google.named@example.invalid','{"full_name":"Google Player"}'::jsonb,
    '{"provider":"google","providers":["google"]}'::jsonb
from google_profile_fixtures where label='google_named';

insert into auth.users (id,email,raw_user_meta_data,raw_app_meta_data)
select id,'google.fallback@example.invalid','{}'::jsonb,
    '{"provider":"google","providers":["google"]}'::jsonb
from google_profile_fixtures where label='google_fallback';

insert into auth.users (id,email,raw_user_meta_data,raw_app_meta_data)
select id,'password@example.invalid','{"username":"password_user","display_name":"Password Player"}'::jsonb,
    '{"provider":"email","providers":["email"]}'::jsonb
from google_profile_fixtures where label='password';

do $checks$
declare
    named_profile public.profiles;
    fallback_profile public.profiles;
    password_profile public.profiles;
begin
    select p.* into strict named_profile from public.profiles p
    join google_profile_fixtures f on f.id=p.id where f.label='google_named';
    if named_profile.username <> 'g_111111112222433384'
       or named_profile.display_name <> 'Google Player'
       or named_profile.level <> 1 or named_profile.xp <> 0 or named_profile.coins <> 0 then
        raise exception 'Google named profile contract failed';
    end if;

    select p.* into strict fallback_profile from public.profiles p
    join google_profile_fixtures f on f.id=p.id where f.label='google_fallback';
    if fallback_profile.username <> 'g_aaaaaaaabbbb4ccc8d'
       or fallback_profile.display_name <> fallback_profile.username then
        raise exception 'Google fallback profile contract failed';
    end if;

    select p.* into strict password_profile from public.profiles p
    join google_profile_fixtures f on f.id=p.id where f.label='password';
    if password_profile.username <> 'password_user'
       or password_profile.display_name <> 'Password Player' then
        raise exception 'Password profile behavior changed';
    end if;

    begin
        insert into auth.users (id,email,raw_user_meta_data,raw_app_meta_data)
        values ('ffffffff-ffff-4fff-8fff-ffffffffffff','invalid@example.invalid','{}','{"provider":"email"}');
        raise exception 'Password signup without username unexpectedly succeeded';
    exception when check_violation then
        null;
    end;
end;
$checks$;

select 'PASS: first-time Google user receives exactly one UUID-derived profile' as result
where (select count(*) from public.profiles p join google_profile_fixtures f on f.id=p.id where f.label like 'google_%')=2;
select 'PASS: Google display name and safe fallback are deterministic' as result;
select 'PASS: password signup profile contract is preserved' as result;
select 'PASS: profile defaults remain level 1, XP 0, coins 0' as result;

rollback;
