begin read only;
select pg_catalog.jsonb_build_object(
 'users', (select coalesce(pg_catalog.jsonb_agg(u order by u.id), '[]'::jsonb) from (
  select id, aud, role, email_confirmed_at is not null as email_confirmed,
         last_sign_in_at is not null as has_signed_in, is_anonymous
  from auth.users where id in (
   'be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3',
   '2308e948-989f-4ff3-b23e-ddec67334fdb',
   '1c640cfc-da3e-40dc-825b-196dddb51056',
   '338026bb-c9a2-499b-bc06-31bf3a6adf5d'
  )
 ) u),
 'public_tables', (select coalesce(pg_catalog.jsonb_agg(t), '[]'::jsonb) from (
  select tablename, rowsecurity from pg_catalog.pg_tables
  where schemaname='public' order by tablename
 ) t),
 'contracts', (select coalesce(pg_catalog.jsonb_agg(f), '[]'::jsonb) from (
  select p.proname, pg_catalog.pg_get_function_identity_arguments(p.oid) as arguments,
         p.prosecdef as security_definer
  from pg_catalog.pg_proc p join pg_catalog.pg_namespace n on n.oid=p.pronamespace
  where n.nspname='public' and p.proname in ('get_my_role','get_my_progression')
 ) f)
) as staging_preflight;
commit;
