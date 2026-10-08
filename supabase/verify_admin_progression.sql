-- Read-only post-deployment inventory. Select no credentials or unrelated user data.
do $$ begin
    if exists(select 1 from pg_class where oid in('public.user_roles'::regclass,'public.level_definitions'::regclass,
        'public.xp_transactions'::regclass,'public.profiles'::regclass) and not relrowsecurity) then raise exception 'RLS missing'; end if;
    if has_column_privilege('authenticated','public.profiles','xp','UPDATE')
       or has_column_privilege('authenticated','public.profiles','level','UPDATE')
       or has_column_privilege('authenticated','public.profiles','coins','UPDATE')
       or has_table_privilege('authenticated','public.user_roles','INSERT,UPDATE,DELETE')
       or has_table_privilege('authenticated','public.xp_transactions','INSERT,UPDATE,DELETE')
       or has_function_privilege('authenticated','dominonline_private.apply_xp(uuid,bigint,text,text)','EXECUTE')
       or has_function_privilege('anon','dominonline_private.apply_xp(uuid,bigint,text,text)','EXECUTE') then
        raise exception 'Unexpected client mutation permission';
    end if;
end $$;
select jsonb_build_object(
    'project_foundation_migration',(select count(*)=1 from supabase_migrations.schema_migrations where version='20261008040009'),
    'curve',(select jsonb_agg(jsonb_build_object('level',level,'xp_required',xp_required) order by level) from public.level_definitions),
    'auth_user_count',(select count(*) from auth.users),
    'profile_count',(select count(*) from public.profiles),
    'role_count',(select count(*) from public.user_roles),
    'xp_transaction_count',(select count(*) from public.xp_transactions),
    'admin_auth_user_count',(select count(*) from auth.users where lower(email)='poslandika@gmail.com'),
    'initial_admin_assigned',(select exists(select 1 from auth.users u join public.user_roles r on r.user_id=u.id where lower(u.email)='poslandika@gmail.com' and r.role='admin')),
    'client_mutations_denied',true,
    'functions',(select jsonb_agg(jsonb_build_object('schema',n.nspname,'name',p.proname,'security_definer',p.prosecdef,'config',p.proconfig))
                 from pg_proc p join pg_namespace n on n.oid=p.pronamespace
                 where n.nspname in('public','dominonline_private') and p.proname in('get_my_role','get_my_progression','apply_xp','resolve_level'))
) as deployment;
