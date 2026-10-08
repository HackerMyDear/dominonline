-- Read-only preflight before db push. Run on the verified linked project.
begin transaction read only;
do $$
begin
    if to_regclass('public.profiles') is not null then
        raise exception 'public.profiles already exists; reconcile it before applying the foundation migration';
    end if;
    if exists (select 1 from pg_namespace where nspname = 'dominonline_private') then
        raise exception 'dominonline_private already exists; inspect it before applying the foundation migration';
    end if;
end;
$$;
select current_database() as database_name,
    current_user as database_role,
    (select count(*) from auth.users) as existing_auth_accounts;
-- Existing accounts are not silently renamed/backfilled by this migration.
-- If the count is nonzero, plan a reviewed backfill using validated metadata.
commit;
