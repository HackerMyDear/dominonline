begin;
set local statement_timeout='30s';
do $gate$
begin
 if not exists(select 1 from dominonline_staging_meta.migrations
  where project_ref='hlqwjmijgnodkrzsabpm' and version='20261019074000_master92_readonly_accounts') then
  raise exception 'Staging migration stamp missing';
 end if;
 if (select count(*) from public.profiles)<>4 or exists(
  select 1 from public.profiles where xp<>0 or coins<>0 or level<>1
 ) then raise exception 'Unexpected staging profile or economy state'; end if;
 if not (select relrowsecurity and relforcerowsecurity from pg_catalog.pg_class where oid='public.profiles'::regclass) then
  raise exception 'Staging profile RLS must be enabled and forced';
 end if;
 if has_table_privilege('authenticated','public.profiles','UPDATE')
  or has_table_privilege('authenticated','public.profiles','INSERT')
  or has_table_privilege('authenticated','public.profiles','DELETE')
  or has_table_privilege('anon','public.profiles','SELECT')
  or has_function_privilege('anon','public.get_my_role()','EXECUTE')
  or has_function_privilege('anon','public.get_my_progression()','EXECUTE') then
  raise exception 'Unexpected client write or anonymous access';
 end if;
end;
$gate$;

select set_config('request.jwt.claim.sub','be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3',true);
set local role authenticated;
do $own$
begin
 if (select count(*) from public.profiles)<>1 or not exists(select 1 from public.profiles where id=auth.uid())
  or public.get_my_role()<>'player' or (select count(*) from public.get_my_progression())<>1 then
  raise exception 'Own profile/role/progression failed';
 end if;
 begin
  update public.profiles set xp=99 where id=auth.uid();
  raise exception 'Client economy write unexpectedly allowed';
 exception when insufficient_privilege then null;
 end;
end;
$own$;
reset role;
select set_config('request.jwt.claim.sub','2308e948-989f-4ff3-b23e-ddec67334fdb',true);
set local role authenticated;
do $own$ begin
 if (select count(*) from public.profiles)<>1 or not exists(select 1 from public.profiles where id=auth.uid())
  or public.get_my_role()<>'player' or (select count(*) from public.get_my_progression())<>1 then
  raise exception 'Own profile/role/progression failed'; end if;
end; $own$;
reset role;
select set_config('request.jwt.claim.sub','1c640cfc-da3e-40dc-825b-196dddb51056',true);
set local role authenticated;
do $own$ begin
 if (select count(*) from public.profiles)<>1 or not exists(select 1 from public.profiles where id=auth.uid())
  or public.get_my_role()<>'player' or (select count(*) from public.get_my_progression())<>1 then
  raise exception 'Own profile/role/progression failed'; end if;
end; $own$;
reset role;
select set_config('request.jwt.claim.sub','338026bb-c9a2-499b-bc06-31bf3a6adf5d',true);
set local role authenticated;
do $own$ begin
 if (select count(*) from public.profiles)<>1 or not exists(select 1 from public.profiles where id=auth.uid())
  or public.get_my_role()<>'player' or (select count(*) from public.get_my_progression())<>1 then
  raise exception 'Own profile/role/progression failed'; end if;
end; $own$;
reset role;
-- Database-role simulation only; not a real provider token or network login.
select set_config('request.jwt.claim.sub','00000000-0000-4000-8000-000000000099',true);
set local role authenticated;
do $foreign$ begin
 if (select count(*) from public.profiles)<>0 or (select count(*) from public.get_my_progression())<>0 then
  raise exception 'Cross-account RLS isolation failed'; end if;
 begin
  perform public.get_my_role(); raise exception 'Missing staging profile allowed';
 exception when insufficient_privilege then null;
 end;
end; $foreign$;
reset role;
select pg_catalog.jsonb_build_object(
 'status','PASS','profile_count',(select count(*) from public.profiles),
 'own_rows_and_rpc',true,'cross_account_denied',true,'client_economy_update_denied',true,
 'rls_enabled_and_forced',true,'anonymous_grants_denied',true,
 'scope','Database policy/role simulation; live JWT sign-in remains separate'
) as staging_contracts;
rollback;
