-- Read-only; exact linked project is checked by the validation runner.
select to_regclass('public.cosmetic_items')::text as existing_catalog,
 to_regprocedure('dominonline_private.apply_coins(uuid,bigint,text,text)')::text as coin_primitive,
 (select jsonb_build_object('id',p.id,'level',p.level,'xp',p.xp,'coins',p.coins,'role',r.role,
 'confirmed',u.email_confirmed_at is not null) from public.profiles p join auth.users u on u.id=p.id
 join public.user_roles r on r.user_id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5') as admin,
 (select jsonb_agg(to_jsonb(r) order by source) from public.coin_reward_rules r) as coin_rules,
 (select jsonb_agg(to_jsonb(r) order by source) from public.xp_reward_rules r) as xp_rules;
