-- Read-only deployment / preservation checks. Never extracts Auth secrets.
select
 (select jsonb_agg(jsonb_build_object('table',relname,'rls',relrowsecurity) order by relname)
  from pg_class where oid in ('public.cosmetic_categories'::regclass,'public.cosmetic_rarities'::regclass,
  'public.cosmetic_items'::regclass,'public.player_inventory'::regclass,'public.player_equipped_cosmetics'::regclass,
  'dominonline_private.cosmetic_acquisitions'::regclass,'dominonline_private.cosmetic_purchase_receipts'::regclass)) as rls,
 (select jsonb_agg(jsonb_build_object('key',item_key,'level',required_level,'price',coin_price,'giftable',is_giftable) order by sort_order) from public.cosmetic_items) as catalog,
 (select count(*) from public.profiles) as profiles,
 (select count(*) from auth.users where email like 'qa-inventory-%@example.com' and raw_user_meta_data->>'username' like 'iqa_%') as fixture_accounts_remaining,
 (select count(*) from public.profiles p where exists(select 1 from public.player_inventory v join public.cosmetic_items i on i.id=v.item_id where v.user_id=p.id and i.item_key='name_standard' and v.quantity=1 and v.expires_at is null)) as profiles_with_default,
 (select jsonb_build_object('id',p.id,'level',p.level,'xp',p.xp,'coins',p.coins,'role',r.role,
  'confirmed',u.email_confirmed_at is not null) from public.profiles p join public.user_roles r on r.user_id=p.id
  join auth.users u on u.id=p.id where p.id='b169a368-5062-4484-99f6-968eecd8e5a5') as admin,
 (select jsonb_agg(to_jsonb(r) order by source) from public.coin_reward_rules r) as coin_rules,
 (select jsonb_agg(to_jsonb(r) order by source) from public.xp_reward_rules r) as xp_rules;
