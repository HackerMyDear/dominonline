-- Read-only catalog/account verification; absence is reported for interactive setup.
do $$
begin
 if not (select relrowsecurity from pg_class where oid='public.user_roles'::regclass) then raise exception 'Role RLS disabled'; end if;
 if has_table_privilege('authenticated','public.user_roles','INSERT,UPDATE,DELETE')
  or has_table_privilege('anon','public.user_roles','SELECT,INSERT,UPDATE,DELETE') then raise exception 'Unsafe client role grants'; end if;
 if has_column_privilege('authenticated','public.profiles','coins','UPDATE')
  or has_column_privilege('authenticated','public.profiles','xp','UPDATE')
  or has_column_privilege('authenticated','public.profiles','level','UPDATE') then raise exception 'Unsafe client economy grants'; end if;
end $$;
select jsonb_build_object(
 'intended_email','poslandika@gmail.com',
 'auth_matches',(select count(*) from auth.users where lower(email)='poslandika@gmail.com'),
 'account',(select jsonb_agg(jsonb_build_object('id',u.id,'confirmed',u.email_confirmed_at is not null,
  'banned_until',u.banned_until,'profile_id',p.id,'username',p.username,'level',p.level,'xp',p.xp,'coins',p.coins,
  'role_user_id',r.user_id,'role',r.role)) from auth.users u left join public.profiles p on p.id=u.id left join public.user_roles r on r.user_id=u.id where lower(u.email)='poslandika@gmail.com'),
 'profile_matches',(select count(*) from public.profiles p join auth.users u on u.id=p.id where lower(u.email)='poslandika@gmail.com'),
 'role_matches',(select count(*) from public.user_roles r join auth.users u on u.id=r.user_id where lower(u.email)='poslandika@gmail.com'),
 'client_role_writes','denied','client_economy_writes','denied',
 'xp_rules',(select jsonb_agg(to_jsonb(x) order by source) from public.xp_reward_rules x),
 'coin_rules',(select jsonb_agg(to_jsonb(c) order by source) from public.coin_reward_rules c)
) as verification;
