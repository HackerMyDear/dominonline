-- Read-only post-deployment verification; behavior tests are in tests/rewards.sql.
do $$
declare object_name text;
begin
 foreach object_name in array array['xp_reward_rules','coin_reward_rules','coin_transactions','match_reward_events'] loop
  if not exists(select 1 from pg_class c join pg_namespace n on n.oid=c.relnamespace where n.nspname='public' and c.relname=object_name and c.relrowsecurity) then
   raise exception 'Missing table or RLS: %',object_name; end if;
  if has_table_privilege('authenticated','public.'||object_name,'INSERT,UPDATE,DELETE')
   or has_table_privilege('anon','public.'||object_name,'SELECT,INSERT,UPDATE,DELETE') then
   raise exception 'Unsafe client table grants: %',object_name; end if;
 end loop;
 if has_column_privilege('authenticated','public.profiles','coins','UPDATE')
  or has_column_privilege('authenticated','public.profiles','xp','UPDATE')
  or has_column_privilege('authenticated','public.profiles','level','UPDATE') then raise exception 'Unsafe profile economy grants'; end if;
 if has_function_privilege('authenticated','dominonline_private.apply_coins(uuid,bigint,text,text)','EXECUTE')
  or has_function_privilege('authenticated','dominonline_private.apply_xp(uuid,bigint,text,text)','EXECUTE')
  or has_function_privilege('authenticated','dominonline_private.register_match_reward(uuid,uuid,text,text)','EXECUTE') then raise exception 'Unsafe arbitrary client economy execution'; end if;
 if not has_function_privilege('authenticated','public.claim_my_match_reward(uuid,text)','EXECUTE')
  or not has_function_privilege('authenticated','public.get_my_match_reward(uuid)','EXECUTE')
  or has_function_privilege('anon','public.claim_my_match_reward(uuid,text)','EXECUTE') then raise exception 'Reward RPC grants differ'; end if;
 if not exists(select 1 from public.coin_reward_rules where source='vs_computer_complete' and enabled and normal_amount=1 and rewarded_total_amount=10 and not rewarded_enabled) then raise exception 'Unexpected VS COMPUTER rules'; end if;
 if not exists(select 1 from public.xp_reward_rules where source='vs_computer_complete' and enabled and xp_amount=5) then raise exception 'Unexpected starter XP'; end if;
 if exists(select 1 from dominonline_private.rewarded_ad_verifications where provider='rollback_test_simulation') then raise exception 'Rollback ad proof remained'; end if;
 if not exists(select 1 from supabase_migrations.schema_migrations where version='20261008122058') then raise exception 'Migration history missing'; end if;
end $$;
select jsonb_build_object(
 'migration','20261008122058','rls','enabled on all reward tables','client_economy_writes','denied',
 'xp_rules',(select jsonb_agg(to_jsonb(r) order by source) from public.xp_reward_rules r),
 'coin_rules',(select jsonb_agg(to_jsonb(r) order by source) from public.coin_reward_rules r),
 'tables',(select jsonb_agg(jsonb_build_object('schema',table_schema,'table',table_name,'column',column_name,'type',data_type) order by table_schema,table_name,ordinal_position)
  from information_schema.columns where (table_schema='public' and table_name in ('xp_reward_rules','coin_reward_rules','coin_transactions','match_reward_events'))
   or (table_schema='dominonline_private' and table_name='rewarded_ad_verifications')),
 'counts',jsonb_build_object('profiles',(select count(*) from public.profiles),'events',(select count(*) from public.match_reward_events),
  'coin_transactions',(select count(*) from public.coin_transactions),'xp_transactions',(select count(*) from public.xp_transactions),
  'ad_proofs',(select count(*) from dominonline_private.rewarded_ad_verifications)),
 'preview',(select jsonb_build_object('level',level,'xp',xp,'coins',coins) from public.profiles where username='preview_f2624529be1a')
) as verification;
