-- Read-only remote verification. No emails, passwords, tokens, or profile values.
begin transaction read only;

select c.relname, c.relrowsecurity as rls_enabled, r.rolname as owner
from pg_class c join pg_roles r on r.oid = c.relowner
where c.oid = to_regclass('public.profiles');

select column_name, data_type, is_nullable, column_default
from information_schema.columns
where table_schema = 'public' and table_name = 'profiles'
order by ordinal_position;

select conname as constraint_name, pg_get_constraintdef(oid) as definition
from pg_constraint where conrelid = to_regclass('public.profiles') order by conname;

select indexname, indexdef from pg_indexes
where schemaname = 'public' and tablename = 'profiles' order by indexname;

select policyname, permissive, roles, cmd, qual, with_check
from pg_policies where schemaname = 'public' and tablename = 'profiles' order by policyname;

select n.nspname as table_schema, c.relname as table_name, t.tgname,
    pg_get_triggerdef(t.oid) as definition, t.tgenabled
from pg_trigger t join pg_class c on c.oid = t.tgrelid
join pg_namespace n on n.oid = c.relnamespace
where not t.tgisinternal and t.tgname in (
    'dominonline_auth_user_profile_created', 'dominonline_profiles_updated_at') order by t.tgname;

select n.nspname as schema_name, p.proname, r.rolname as owner,
    p.prosecdef as security_definer, p.proconfig as protected_settings,
    has_function_privilege('anon', p.oid, 'EXECUTE') as anon_execute,
    has_function_privilege('authenticated', p.oid, 'EXECUTE') as authenticated_execute
from pg_proc p join pg_namespace n on n.oid = p.pronamespace
join pg_roles r on r.oid = p.proowner
where n.nspname = 'dominonline_private' order by p.proname;

select role_name, column_name,
    has_column_privilege(role_name, 'public.profiles', column_name, 'SELECT') as can_select,
    has_column_privilege(role_name, 'public.profiles', column_name, 'INSERT') as can_insert,
    has_column_privilege(role_name, 'public.profiles', column_name, 'UPDATE') as can_update
from (values ('anon'), ('authenticated'), ('service_role')) as roles(role_name)
cross join (values ('id'), ('username'), ('display_name'), ('level'), ('xp'), ('coins'),
    ('created_at'), ('updated_at')) as columns(column_name)
order by role_name, column_name;

-- Fail explicitly if the critical grants/RLS/trigger/function protections differ.
do $$
begin
    if (select relrowsecurity from pg_class where oid = to_regclass('public.profiles')) is distinct from true
       or not has_table_privilege('authenticated', 'public.profiles', 'SELECT')
       or not has_column_privilege('authenticated', 'public.profiles', 'display_name', 'UPDATE')
       or has_table_privilege('authenticated', 'public.profiles', 'UPDATE')
       or has_table_privilege('authenticated', 'public.profiles', 'INSERT,DELETE,TRUNCATE,REFERENCES,TRIGGER')
       or has_table_privilege('anon', 'public.profiles', 'SELECT,INSERT,UPDATE,DELETE,TRUNCATE,REFERENCES,TRIGGER') then
        raise exception 'Profile RLS or table permissions differ from the required foundation';
    end if;

    if exists (
        select 1 from (values ('id'), ('username'), ('level'), ('xp'), ('coins'),
            ('created_at'), ('updated_at')) as protected(column_name)
        where has_column_privilege('authenticated', 'public.profiles', column_name, 'UPDATE')
    ) or has_any_column_privilege('authenticated', 'public.profiles', 'INSERT')
      or has_any_column_privilege('anon', 'public.profiles', 'SELECT,INSERT,UPDATE') then
        raise exception 'Unexpected client column privileges';
    end if;

    if (select count(*) from pg_policies where schemaname = 'public' and tablename = 'profiles') <> 2
       or not exists (select 1 from pg_policies where schemaname = 'public' and tablename = 'profiles'
           and policyname = 'profiles_select_own' and cmd = 'SELECT' and roles = array['authenticated']::name[])
       or not exists (select 1 from pg_policies where schemaname = 'public' and tablename = 'profiles'
           and policyname = 'profiles_update_own_display_name' and cmd = 'UPDATE'
           and roles = array['authenticated']::name[] and qual is not null and with_check is not null) then
        raise exception 'Expected owner-only SELECT/UPDATE policies are missing or extra policies exist';
    end if;

    if (select count(*) from pg_trigger where not tgisinternal and tgenabled = 'O'
        and tgname in ('dominonline_auth_user_profile_created', 'dominonline_profiles_updated_at')) <> 2 then
        raise exception 'Expected enabled profile triggers are missing';
    end if;

    if (select count(*) from pg_proc p join pg_namespace n on n.oid = p.pronamespace
        where n.nspname = 'dominonline_private'
        and p.proname in ('create_profile_for_auth_user', 'set_profile_updated_at')) <> 2
       or exists (select 1 from pg_proc p join pg_namespace n on n.oid = p.pronamespace
           where n.nspname = 'dominonline_private' and (
               p.proconfig is null or not ('search_path=""' = any(p.proconfig))
               or has_function_privilege('anon', p.oid, 'EXECUTE')
               or has_function_privilege('authenticated', p.oid, 'EXECUTE'))) then
        raise exception 'Internal function search paths or execution privileges differ from the foundation';
    end if;
end;
$$;

select count(*) as auth_accounts_without_profiles
from auth.users u where not exists (select 1 from public.profiles p where p.id = u.id);
-- A nonzero count needs an explicit backfill; only NEW signups invoke the trigger.
select 'PASS: Foundation catalog and privilege checks passed' as result;
commit;
