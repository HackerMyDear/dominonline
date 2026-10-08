-- Read-only compatibility and provisioning inventory. No credentials selected.
select current_database() as database, current_user as operator,
       current_setting('server_version') as server_version;
select name, to_regclass('public.' || name) as existing_object
from (values ('profiles'), ('user_roles'), ('level_definitions'), ('xp_transactions')) as objects(name);
select count(*) as profile_count, count(*) filter (where xp <> 0 or level <> 1) as progressed_profiles
from public.profiles;
select count(*) as admin_auth_user_count,
       count(*) filter (where email_confirmed_at is not null) as confirmed_count,
       count(*) filter (where p.id is not null) as profile_count
from auth.users u left join public.profiles p on p.id = u.id
where lower(u.email) = 'poslandika@gmail.com';
select proname from pg_proc p join pg_namespace n on n.oid = p.pronamespace
where n.nspname in ('public','dominonline_private')
and proname in ('get_my_role','get_my_progression','resolve_level','apply_xp','derive_profile_level');
do $$ begin
    if to_regclass('public.profiles') is null or to_regnamespace('dominonline_private') is null then
        raise exception 'Profile foundation missing';
    end if;
    if to_regclass('public.user_roles') is not null or to_regclass('public.level_definitions') is not null
       or to_regclass('public.xp_transactions') is not null then
        raise exception 'Existing foundation objects need review';
    end if;
    if exists (select 1 from public.profiles where xp <> 0 or level <> 1) then
        raise exception 'Existing progression needs compatibility review';
    end if;
end $$;
select jsonb_build_object(
    'server_version',current_setting('server_version'),
    'profile_count',(select count(*) from public.profiles),
    'admin_auth_user_count',(select count(*) from auth.users where lower(email) = 'poslandika@gmail.com'),
    'admin_confirmed_count',(select count(*) from auth.users where lower(email) = 'poslandika@gmail.com' and email_confirmed_at is not null),
    'admin_profile_count',(select count(*) from auth.users u join public.profiles p on p.id=u.id where lower(u.email) = 'poslandika@gmail.com'),
    'profile_rls',(select relrowsecurity from pg_class where oid='public.profiles'::regclass),
    'client_xp_update',has_column_privilege('authenticated','public.profiles','xp','UPDATE'),
    'client_level_update',has_column_privilege('authenticated','public.profiles','level','UPDATE'),
    'compatible',true) as preflight;
