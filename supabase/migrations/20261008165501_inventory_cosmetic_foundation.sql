-- Universal cosmetics. Economy mutations reuse the existing locked coin primitive.
create table public.cosmetic_categories (
 category text primary key check(category ~ '^[a-z][a-z0-9_]{0,47}$'),
 display_name text not null check(length(display_name) between 1 and 80),
 is_active boolean not null default true, sort_order integer not null default 0
);
create table public.cosmetic_rarities (
 rarity text primary key check(rarity ~ '^[a-z][a-z0-9_]{0,47}$'), sort_order integer not null default 0
);
insert into public.cosmetic_categories(category,display_name,sort_order) values
 ('name_style','Ad üslubu',0),('table_prop','Masa',10),('drink','İçki',20),('snack','Çərəz',30),
 ('smoking_prop','Xüsusi əşya',40),('badge','Nişan',50),('title','Titul',60);
insert into public.cosmetic_rarities values ('common',0),('uncommon',10),('rare',20),('epic',30),('legendary',40),('exclusive',50);
create table public.cosmetic_items (
 id uuid primary key default gen_random_uuid(),
 item_key text not null unique check(item_key ~ '^[a-z][a-z0-9_]{0,63}$'),
 display_name text not null check(length(display_name) between 1 and 100),
 description text check(length(description)<=1000),
 category text not null references public.cosmetic_categories(category),
 rarity text not null default 'common' references public.cosmetic_rarities(rarity),
 required_level integer not null default 1 check(required_level>=1), coin_price bigint check(coin_price>=0),
 real_money_sku text check(length(real_money_sku) between 1 and 128),
 is_active boolean not null default true, is_giftable boolean not null default false,
 is_purchasable_with_coins boolean not null default false, is_real_money boolean not null default false,
 is_tournament_exclusive boolean not null default false, is_admin_grant_only boolean not null default false,
 allow_tournament_coin_purchase boolean not null default false,
 is_stackable boolean not null default false, max_owned integer default 1 check(max_owned>=1),
 sort_order integer not null default 0,
 metadata jsonb not null default '{}'::jsonb check(jsonb_typeof(metadata)='object' and octet_length(metadata::text)<=16384),
 created_at timestamptz not null default now(), updated_at timestamptz not null default now(),
 check(not is_purchasable_with_coins or coin_price is not null),
 check(not is_real_money or real_money_sku is not null), check(is_stackable or max_owned=1)
);
create index cosmetic_items_category_idx on public.cosmetic_items(category);
create index cosmetic_items_rarity_idx on public.cosmetic_items(rarity);
create table public.player_inventory (
 id uuid primary key default gen_random_uuid(), user_id uuid not null references auth.users(id) on delete cascade,
 item_id uuid not null references public.cosmetic_items(id), quantity integer not null default 1 check(quantity>0),
 acquisition_source text not null check(acquisition_source in ('default','coin_purchase','gift','tournament_reward','level_reward','admin_grant','real_money_purchase')),
 acquisition_reference text check(length(acquisition_reference) between 1 and 128),
 acquired_at timestamptz not null default now(), expires_at timestamptz,
 unique(user_id,item_id), check(expires_at is null or expires_at>acquired_at)
);
create index player_inventory_item_idx on public.player_inventory(item_id);
create table public.player_equipped_cosmetics (
 user_id uuid not null references auth.users(id) on delete cascade,
 category text not null references public.cosmetic_categories(category),
 item_id uuid not null references public.cosmetic_items(id), updated_at timestamptz not null default now(),
 primary key(user_id,category),
 foreign key(user_id,item_id) references public.player_inventory(user_id,item_id) on delete cascade
);
create index player_equipped_category_idx on public.player_equipped_cosmetics(category);
create index player_equipped_item_idx on public.player_equipped_cosmetics(item_id);
create index player_equipped_ownership_idx on public.player_equipped_cosmetics(user_id,item_id);
create table dominonline_private.cosmetic_acquisitions (
 id uuid primary key default gen_random_uuid(), user_id uuid not null references auth.users(id) on delete cascade,
 item_id uuid not null references public.cosmetic_items(id),
 inventory_id uuid not null references public.player_inventory(id) on delete cascade,
 source text not null, reference_id text, quantity_granted integer not null check(quantity_granted>=0),
 requested_quantity integer not null, expires_at timestamptz, created_at timestamptz not null default now(),
 unique(user_id,source,reference_id)
);
create index cosmetic_acquisitions_item_idx on dominonline_private.cosmetic_acquisitions(item_id);
create index cosmetic_acquisitions_inventory_idx on dominonline_private.cosmetic_acquisitions(inventory_id);
create table dominonline_private.cosmetic_purchase_receipts (
 user_id uuid not null references auth.users(id) on delete cascade, request_id uuid not null,
 item_id uuid not null references public.cosmetic_items(id), item_key text not null,
 inventory_id uuid not null references public.player_inventory(id) on delete cascade,
 coin_transaction_id uuid references public.coin_transactions(id), amount_paid bigint not null check(amount_paid>=0),
 coin_balance bigint not null check(coin_balance>=0), quantity integer not null check(quantity>0),
 created_at timestamptz not null default now(), primary key(user_id,request_id)
);
create index cosmetic_receipts_item_idx on dominonline_private.cosmetic_purchase_receipts(item_id);
create index cosmetic_receipts_inventory_idx on dominonline_private.cosmetic_purchase_receipts(inventory_id);
create index cosmetic_receipts_coin_idx on dominonline_private.cosmetic_purchase_receipts(coin_transaction_id);

alter table public.cosmetic_categories enable row level security;
alter table public.cosmetic_rarities enable row level security;
alter table public.cosmetic_items enable row level security;
alter table public.player_inventory enable row level security;
alter table public.player_equipped_cosmetics enable row level security;
alter table dominonline_private.cosmetic_acquisitions enable row level security;
alter table dominonline_private.cosmetic_purchase_receipts enable row level security;
revoke all on public.cosmetic_categories,public.cosmetic_rarities,public.cosmetic_items,
 public.player_inventory,public.player_equipped_cosmetics from public,anon,authenticated;
revoke all on dominonline_private.cosmetic_acquisitions,dominonline_private.cosmetic_purchase_receipts from public,anon,authenticated;
grant select on public.cosmetic_categories,public.cosmetic_rarities,public.cosmetic_items,
 public.player_inventory,public.player_equipped_cosmetics to authenticated;
grant all on public.cosmetic_categories,public.cosmetic_rarities,public.cosmetic_items to service_role;
grant select,insert,update,delete on public.player_inventory,public.player_equipped_cosmetics to service_role;
grant select,insert on dominonline_private.cosmetic_acquisitions,dominonline_private.cosmetic_purchase_receipts to service_role;
create policy cosmetic_categories_read on public.cosmetic_categories for select to authenticated using(is_active);
create policy cosmetic_rarities_read on public.cosmetic_rarities for select to authenticated using(true);
create policy cosmetic_catalog_read on public.cosmetic_items for select to authenticated
 using(is_active and exists(select 1 from public.cosmetic_categories c where c.category=cosmetic_items.category and c.is_active));
create policy inventory_own_read on public.player_inventory for select to authenticated using(user_id=(select auth.uid()));
create policy equipped_own_read on public.player_equipped_cosmetics for select to authenticated using(user_id=(select auth.uid()));

insert into public.cosmetic_items(item_key,display_name,description,category,rarity,required_level,coin_price,is_purchasable_with_coins,is_giftable,sort_order,metadata) values
 ('name_standard','Standart ad','Hər oyunçu üçün təhlükəsiz ad üslubu.','name_style','common',1,0,false,false,0,
  '{"text_color":"#F0E6CA","outline_color":"#241A12","outline_strength":0,"glow_strength":0,"animated":false}'),
 ('name_gold','Qızılı ad','İsti qızılı mətn və incə tünd kontur.','name_style','rare',5,1000,true,true,10,
  '{"text_color":"#E8BE62","outline_color":"#241A12","outline_strength":1,"glow_strength":0,"animated":false}'),
 ('drink_classic_tea','Klassik çay','Masa görünüşü üçün gələcək kosmetik əşya.','drink','common',1,250,true,true,20,'{}'),
 ('drink_cola','Kola','Masa görünüşü üçün gələcək kosmetik əşya.','drink','uncommon',5,500,true,true,30,'{}'),
 ('snack_semichka','Tum qabı','Çərəz görünüşü üçün gələcək kosmetik əşya.','snack','rare',10,750,true,true,40,'{}'),
 ('prop_hookah_classic','Klassik qəlyan','Yalnız kataloq əsası; 3D modeli hələ yoxdur.','smoking_prop','epic',20,2500,true,true,50,'{}');

-- The permanent anchor makes profile bootstrap entirely transactional, without external work.
create function dominonline_private.protect_cosmetic_default() returns trigger
 language plpgsql security invoker set search_path='' as $$
begin
 if tg_table_name='cosmetic_categories' then
  if old.category='name_style' and (tg_op='DELETE' or new.category<>'name_style' or not new.is_active) then
   raise exception 'cosmetic_default_protected'; end if;
 else
  if old.item_key='name_standard' and (tg_op='DELETE' or new.item_key<>'name_standard' or new.category<>'name_style'
   or not new.is_active or new.required_level<>1 or new.is_stackable or new.max_owned is distinct from 1) then
   raise exception 'cosmetic_default_protected'; end if;
 end if;
 if tg_op='DELETE' then return old; end if;
 if tg_table_name='cosmetic_items' then new.updated_at=now(); end if;
 return new;
end $$;
revoke all on function dominonline_private.protect_cosmetic_default() from public,anon,authenticated;
create trigger protect_cosmetic_default before update or delete on public.cosmetic_items
 for each row execute function dominonline_private.protect_cosmetic_default();
create trigger protect_cosmetic_name_category before update or delete on public.cosmetic_categories
 for each row execute function dominonline_private.protect_cosmetic_default();

create function dominonline_private.grant_cosmetic(target_user uuid,cosmetic_key text,grant_source text,
 event_reference text default null,grant_quantity integer default 1,expiry timestamptz default null)
 returns jsonb language plpgsql security invoker set search_path='' as $$
declare item public.cosmetic_items; owned public.player_inventory; previous dominonline_private.cosmetic_acquisitions;
 granted integer:=0;
begin
 perform 1 from public.profiles where id=target_user for update;
 if not found then raise exception 'cosmetic_user_missing'; end if;
 if grant_source is null or grant_source not in ('default','coin_purchase','gift','tournament_reward','level_reward','admin_grant','real_money_purchase')
  or grant_quantity is null or grant_quantity<1 or (event_reference is not null and length(event_reference) not between 1 and 128)
  or (expiry is not null and expiry<=now()) then raise exception 'cosmetic_invalid_grant'; end if;
 select * into item from public.cosmetic_items where item_key=cosmetic_key for share;
 if not found then raise exception 'cosmetic_unavailable'; end if;
 if event_reference is not null then
  select * into previous from dominonline_private.cosmetic_acquisitions
   where user_id=target_user and source=grant_source and reference_id=event_reference;
  if found then
   if previous.item_id<>item.id or previous.requested_quantity<>grant_quantity or previous.expires_at is distinct from expiry
    then raise exception 'cosmetic_reference_conflict'; end if;
   return jsonb_build_object('inventory_id',previous.inventory_id,'item_id',item.id,'duplicate',true);
  end if;
 end if;
 if not item.is_active or not exists(select 1 from public.cosmetic_categories where category=item.category and is_active)
  then raise exception 'cosmetic_unavailable'; end if;
 if item.item_key='name_standard' and (grant_source<>'default' or grant_quantity<>1 or expiry is not null)
  then raise exception 'cosmetic_default_protected'; end if;
 select * into owned from public.player_inventory where user_id=target_user and item_id=item.id for update;
 if found and not item.is_stackable then
  -- Regranting an expired single item renews it; an existing permanent grant cannot be shortened.
  if owned.expires_at is not null and owned.expires_at<=now() then
   update public.player_inventory set acquisition_source=grant_source,acquisition_reference=event_reference,
    acquired_at=now(),expires_at=expiry where id=owned.id returning * into owned; granted=1;
  end if;
 elsif found then
  if owned.expires_at is distinct from expiry then raise exception 'cosmetic_expiry_conflict'; end if;
  if owned.quantity::bigint+grant_quantity>2147483647 or (item.max_owned is not null and owned.quantity::bigint+grant_quantity>item.max_owned)
   then raise exception 'cosmetic_quantity_limit'; end if;
  update public.player_inventory set quantity=quantity+grant_quantity where id=owned.id returning * into owned;
  granted=grant_quantity;
 else
  if (not item.is_stackable and grant_quantity<>1) or (item.max_owned is not null and grant_quantity>item.max_owned)
   then raise exception 'cosmetic_quantity_limit'; end if;
  insert into public.player_inventory(user_id,item_id,quantity,acquisition_source,acquisition_reference,expires_at)
   values(target_user,item.id,grant_quantity,grant_source,event_reference,expiry) returning * into owned;
  granted=grant_quantity;
 end if;
 insert into dominonline_private.cosmetic_acquisitions(user_id,item_id,inventory_id,source,reference_id,quantity_granted,requested_quantity,expires_at)
  values(target_user,item.id,owned.id,grant_source,event_reference,granted,grant_quantity,expiry);
 return jsonb_build_object('inventory_id',owned.id,'item_id',item.id,'quantity',owned.quantity,'duplicate',granted=0);
end $$;
revoke all on function dominonline_private.grant_cosmetic(uuid,text,text,text,integer,timestamptz) from public,anon,authenticated;
grant execute on function dominonline_private.grant_cosmetic(uuid,text,text,text,integer,timestamptz) to service_role;

create function dominonline_private.bootstrap_cosmetics() returns trigger language plpgsql security definer set search_path='' as $$
declare item_uuid uuid;
begin
 perform dominonline_private.grant_cosmetic(new.id,'name_standard','default','default:name_standard');
 select id into strict item_uuid from public.cosmetic_items where item_key='name_standard';
 insert into public.player_equipped_cosmetics(user_id,category,item_id) values(new.id,'name_style',item_uuid);
 return new;
end $$;
revoke all on function dominonline_private.bootstrap_cosmetics() from public,anon,authenticated;
create trigger on_profile_cosmetic_default after insert on public.profiles
 for each row execute function dominonline_private.bootstrap_cosmetics();
do $$ declare player record; standard uuid; begin
 select id into strict standard from public.cosmetic_items where item_key='name_standard';
 for player in select id from public.profiles order by id loop
  perform dominonline_private.grant_cosmetic(player.id,'name_standard','default','default:name_standard');
  insert into public.player_equipped_cosmetics(user_id,category,item_id) values(player.id,'name_style',standard) on conflict do nothing;
 end loop;
end $$;

create function public.get_my_cosmetics() returns jsonb language sql stable security invoker set search_path='' as $$
 with valid_equipment as (
  select e.user_id,e.category,e.item_id from public.player_equipped_cosmetics e
  join public.cosmetic_items i on i.id=e.item_id and i.category=e.category
  join public.cosmetic_categories c on c.category=i.category and c.is_active
  join public.player_inventory v on v.user_id=e.user_id and v.item_id=e.item_id
  join public.profiles profile on profile.id=e.user_id
  where e.user_id=(select auth.uid()) and i.is_active and i.required_level<=profile.level
   and v.quantity>0 and (v.expires_at is null or v.expires_at>now())
 ), effective_equipment as (
  select * from valid_equipment
  union all
  select v.user_id,'name_style',i.id from public.player_inventory v join public.cosmetic_items i on i.id=v.item_id
   where v.user_id=(select auth.uid()) and i.item_key='name_standard'
   and not exists(select 1 from valid_equipment where category='name_style')
 )
 select jsonb_build_object('user_id',p.id,'server_time',now(),'profile_level',p.level,
  'categories',coalesce((select jsonb_agg(to_jsonb(c) order by c.sort_order,c.category) from public.cosmetic_categories c where c.is_active),'[]'::jsonb),
  'catalog',coalesce((select jsonb_agg(to_jsonb(i) order by i.sort_order,i.item_key) from public.cosmetic_items i
   join public.cosmetic_categories c using(category) where i.is_active and c.is_active),'[]'::jsonb),
  'owned',coalesce((select jsonb_agg(to_jsonb(v) order by v.item_id) from public.player_inventory v where v.user_id=p.id),'[]'::jsonb),
  'equipped',coalesce((select jsonb_agg(jsonb_build_object('category',e.category,'item_id',e.item_id) order by e.category)
   from effective_equipment e where e.user_id=p.id),'[]'::jsonb))
 from public.profiles p where p.id=(select auth.uid());
$$;
-- The renderer also falls back to Standard if a trusted catalog change invalidates an equipped style.
create function dominonline_private.equip_own_cosmetic(cosmetic_key text,slot_category text default null) returns jsonb
 language plpgsql security definer set search_path='' as $$
declare own uuid:=auth.uid(); player_level integer; item public.cosmetic_items; owned public.player_inventory;
begin
 if own is null then raise insufficient_privilege using message='cosmetic_auth_required'; end if;
 select level into player_level from public.profiles where id=own for update;
 if not found then raise exception 'cosmetic_user_missing'; end if;
 select * into item from public.cosmetic_items where item_key=cosmetic_key for share;
 if not found or not item.is_active then raise exception 'cosmetic_unavailable'; end if;
 if (slot_category is not null and slot_category<>item.category) or not exists(select 1 from public.cosmetic_categories where category=item.category and is_active)
  then raise exception 'cosmetic_category_invalid'; end if;
 select * into owned from public.player_inventory where user_id=own and item_id=item.id for share;
 if not found then raise exception 'cosmetic_not_owned'; end if;
 if owned.expires_at is not null and owned.expires_at<=now() then raise exception 'cosmetic_expired'; end if;
 if player_level<item.required_level then raise exception 'cosmetic_level_locked'; end if;
 insert into public.player_equipped_cosmetics(user_id,category,item_id) values(own,item.category,item.id)
  on conflict(user_id,category) do update set item_id=excluded.item_id,updated_at=now();
 return public.get_my_cosmetics();
end $$;
create function dominonline_private.unequip_own_cosmetic(slot_category text) returns jsonb
 language plpgsql security definer set search_path='' as $$
declare own uuid:=auth.uid();
begin
 if own is null then raise insufficient_privilege using message='cosmetic_auth_required'; end if;
 perform 1 from public.profiles where id=own for update;
 if not found then raise exception 'cosmetic_user_missing'; end if;
 if not exists(select 1 from public.cosmetic_categories where category=slot_category and is_active)
  then raise exception 'cosmetic_category_invalid'; end if;
 if slot_category='name_style' then return dominonline_private.equip_own_cosmetic('name_standard','name_style'); end if;
 delete from public.player_equipped_cosmetics where user_id=own and category=slot_category;
 return public.get_my_cosmetics();
end $$;
create function dominonline_private.purchase_own_cosmetic(cosmetic_key text,purchase_reference uuid) returns jsonb
 language plpgsql security definer set search_path='' as $$
declare own uuid:=auth.uid(); player_level integer; balance bigint; item public.cosmetic_items;
 previous dominonline_private.cosmetic_purchase_receipts; ledger uuid; grant_result jsonb; inventory_uuid uuid;
begin
 if own is null then raise insufficient_privilege using message='cosmetic_auth_required'; end if;
 if purchase_reference is null or purchase_reference='00000000-0000-0000-0000-000000000000' then raise exception 'cosmetic_reference_invalid'; end if;
 select level,coins into player_level,balance from public.profiles where id=own for update;
 if not found then raise exception 'cosmetic_user_missing'; end if;
 select * into previous from dominonline_private.cosmetic_purchase_receipts where user_id=own and request_id=purchase_reference;
 if found then
  if previous.item_key<>cosmetic_key then raise exception 'cosmetic_reference_conflict'; end if;
  return to_jsonb(previous)-'coin_transaction_id'||jsonb_build_object('duplicate',true);
 end if;
 select * into item from public.cosmetic_items where item_key=cosmetic_key for share;
 if not found or not item.is_active or not exists(select 1 from public.cosmetic_categories where category=item.category and is_active)
  then raise exception 'cosmetic_unavailable'; end if;
 if not item.is_purchasable_with_coins or item.coin_price is null or item.is_admin_grant_only
  or (item.is_tournament_exclusive and not item.allow_tournament_coin_purchase) then raise exception 'cosmetic_purchase_restricted'; end if;
 if player_level<item.required_level then raise exception 'cosmetic_level_locked'; end if;
 if exists(select 1 from public.player_inventory v where v.user_id=own and v.item_id=item.id
  and (v.expires_at is null or v.expires_at>now()) and (not item.is_stackable or (item.max_owned is not null and v.quantity>=item.max_owned)))
  then raise exception 'cosmetic_already_owned'; end if;
 if balance<item.coin_price then raise exception 'cosmetic_insufficient_coins'; end if;
 if item.coin_price>0 then
  select transaction_id,coin_balance into ledger,balance from dominonline_private.apply_coins(own,-item.coin_price,'purchase','cosmetic:'||purchase_reference::text);
 end if;
 grant_result=dominonline_private.grant_cosmetic(own,item.item_key,'coin_purchase',purchase_reference::text);
 inventory_uuid=(grant_result->>'inventory_id')::uuid;
 insert into dominonline_private.cosmetic_purchase_receipts(user_id,request_id,item_id,item_key,inventory_id,coin_transaction_id,amount_paid,coin_balance,quantity)
  select own,purchase_reference,item.id,item.item_key,inventory_uuid,ledger,item.coin_price,balance,v.quantity
  from public.player_inventory v where v.id=inventory_uuid returning * into previous;
 return to_jsonb(previous)-'coin_transaction_id'||jsonb_build_object('duplicate',false);
end $$;
create function public.equip_cosmetic(cosmetic_key text,slot_category text default null) returns jsonb
 language sql security invoker set search_path='' as $$ select dominonline_private.equip_own_cosmetic(cosmetic_key,slot_category); $$;
create function public.unequip_cosmetic(slot_category text) returns jsonb
 language sql security invoker set search_path='' as $$ select dominonline_private.unequip_own_cosmetic(slot_category); $$;
create function public.purchase_cosmetic_with_coins(cosmetic_key text,purchase_reference uuid) returns jsonb
 language sql security invoker set search_path='' as $$ select dominonline_private.purchase_own_cosmetic(cosmetic_key,purchase_reference); $$;
revoke all on function public.get_my_cosmetics(),public.equip_cosmetic(text,text),public.unequip_cosmetic(text),
 public.purchase_cosmetic_with_coins(text,uuid),dominonline_private.equip_own_cosmetic(text,text),
 dominonline_private.unequip_own_cosmetic(text),dominonline_private.purchase_own_cosmetic(text,uuid) from public,anon,authenticated;
grant execute on function public.get_my_cosmetics(),public.equip_cosmetic(text,text),public.unequip_cosmetic(text),
 public.purchase_cosmetic_with_coins(text,uuid),dominonline_private.equip_own_cosmetic(text,text),
 dominonline_private.unequip_own_cosmetic(text),dominonline_private.purchase_own_cosmetic(text,uuid) to authenticated;
-- These three private capabilities always derive the caller; the unrestricted grant is service-only.
grant usage on schema dominonline_private to authenticated,service_role;
