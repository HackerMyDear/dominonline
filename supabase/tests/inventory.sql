-- Disposable transactional security fixtures. All changes roll back.
begin;
create temporary table inventory_checks(label text primary key);
grant insert,select on inventory_checks to authenticated,anon,service_role;
create function pg_temp.inv_check(passed boolean,label text) returns void language plpgsql security invoker set search_path='' as $$
begin if passed is distinct from true then raise exception 'FAIL: %',label; end if; insert into pg_temp.inventory_checks values(label); end $$;
create function pg_temp.inv_deny(statement text,expected text,label text) returns void language plpgsql security invoker set search_path='' as $$
declare denied boolean:=false; begin begin execute statement; exception when others then
 if sqlstate<>expected then raise exception 'FAIL: % (expected %, got %: %)',label,expected,sqlstate,sqlerrm; end if; denied=true;
 end; perform pg_temp.inv_check(denied,label); end $$;
grant execute on function pg_temp.inv_check(boolean,text),pg_temp.inv_deny(text,text,text) to authenticated,anon,service_role;
create temporary table inventory_users(label text primary key,id uuid not null);
insert into inventory_users values('A',gen_random_uuid()),('B',gen_random_uuid());
grant select on inventory_users to authenticated,anon,service_role;
insert into auth.users(id,email,raw_user_meta_data) select id,'inventory-'||id||'@example.invalid',
 jsonb_build_object('username','iq_'||substr(md5(id::text),1,16),'display_name','Rollback inventory fixture') from inventory_users;
create temporary table inventory_outputs(label text primary key,result jsonb);
grant insert,select on inventory_outputs to authenticated;
select pg_temp.inv_check((select bool_and(relrowsecurity) from pg_class where oid in
 ('public.cosmetic_categories'::regclass,'public.cosmetic_rarities'::regclass,'public.cosmetic_items'::regclass,
 'public.player_inventory'::regclass,'public.player_equipped_cosmetics'::regclass,
 'dominonline_private.cosmetic_acquisitions'::regclass,'dominonline_private.cosmetic_purchase_receipts'::regclass)),'All cosmetic tables have RLS');
select pg_temp.inv_check((select count(*)=2 from public.player_inventory v join public.cosmetic_items i on i.id=v.item_id
 where v.user_id in(select id from inventory_users) and i.item_key='name_standard' and v.expires_at is null),'New profiles get permanent Standard ownership');
select pg_temp.inv_check((select count(*)=2 from public.player_equipped_cosmetics where user_id in(select id from inventory_users) and category='name_style'),'New profiles equip Standard');
select pg_temp.inv_check((select count(*)=17 from public.cosmetic_items),'Seventeen production catalog items (2 names + 15 table props)');
select pg_temp.inv_check((select required_level=5 and coin_price=1000 and is_giftable and is_purchasable_with_coins from public.cosmetic_items where item_key='name_gold'),'Gold exact Level5 price1000');
select pg_temp.inv_deny('delete from public.cosmetic_items where item_key=''name_standard''','P0001','Default catalog anchor cannot be deleted');
select pg_temp.inv_deny('update public.cosmetic_categories set is_active=false where category=''name_style''','P0001','Default category cannot be disabled');
set local role anon;
select pg_temp.inv_deny('select public.get_my_cosmetics()','42501','Anon snapshot denied');
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''name_gold'',gen_random_uuid())','42501','Anon purchase denied');
reset role;
select set_config('request.jwt.claims',jsonb_build_object('sub',id,'role','authenticated')::text,true) from inventory_users where label='A';
set local role authenticated;
select pg_temp.inv_check((select count(*)=17 from public.cosmetic_items),'Client reads active catalog');
select pg_temp.inv_check((select count(*)=1 from public.player_inventory),'Client reads own default inventory only');
select pg_temp.inv_check(not exists(select 1 from public.player_equipped_cosmetics where user_id=(select id from inventory_users where label='B')),'Other equipment invisible');
select pg_temp.inv_deny('insert into public.player_inventory(user_id,item_id,acquisition_source) select auth.uid(),id,''admin_grant'' from public.cosmetic_items where item_key=''name_gold''','42501','Direct ownership INSERT denied');
select pg_temp.inv_deny('update public.player_inventory set quantity=100','42501','Direct quantity UPDATE denied');
select pg_temp.inv_deny('update public.player_inventory set acquisition_source=''gift''','42501','Direct source UPDATE denied');
select pg_temp.inv_deny('delete from public.player_inventory','42501','Direct ownership DELETE denied');
select pg_temp.inv_deny('update public.player_equipped_cosmetics set item_id=gen_random_uuid()','42501','Direct equipment UPDATE denied');
select pg_temp.inv_deny('delete from public.player_equipped_cosmetics where user_id=(select id from pg_temp.inventory_users where label=''B'')','42501','A cannot alter B equipment');
select pg_temp.inv_deny('select dominonline_private.grant_cosmetic(auth.uid(),''name_gold'',''admin_grant'')','42501','Client arbitrary grant denied');
select pg_temp.inv_deny('update public.cosmetic_items set coin_price=0','42501','Client catalog writes denied');
select pg_temp.inv_deny('select public.equip_cosmetic(''name_gold'')','P0001','Unowned equip denied');
select pg_temp.inv_deny('select public.equip_cosmetic(''name_standard'',''drink'')','P0001','Wrong category equip denied');
select pg_temp.inv_deny('select public.unequip_cosmetic(''invalid_category'')','P0001','Unknown category denied');
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''drink_classic_tea'',gen_random_uuid())','P0001','Insufficient coins purchase denied');
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''name_gold'',gen_random_uuid())','P0001','Level-locked purchase denied');
select pg_temp.inv_deny('update public.profiles set coins=5000','42501','Direct coins UPDATE still denied');
select pg_temp.inv_deny('update public.profiles set xp=1000','42501','Direct XP UPDATE still denied');
select pg_temp.inv_deny('update public.profiles set level=20','42501','Direct Level UPDATE still denied');
reset role;
select dominonline_private.grant_cosmetic((select id from inventory_users where label='A'),'name_gold','admin_grant','rollback-high-level');
set local role authenticated;
select pg_temp.inv_deny('select public.equip_cosmetic(''name_gold'')','P0001','Owned high-level equip denied');
reset role;
delete from public.player_inventory where user_id=(select id from inventory_users where label='A') and item_id=(select id from public.cosmetic_items where item_key='name_gold');
select dominonline_private.apply_xp((select id from inventory_users where label='A'),400,'admin_grant','inventory-test-level');
select dominonline_private.apply_coins((select id from inventory_users where label='A'),2000,'admin_grant','inventory-test-coins');
set local role authenticated;
insert into inventory_outputs values('purchase',public.purchase_cosmetic_with_coins('name_gold','81111111-1111-4111-8111-111111111111'));
insert into inventory_outputs values('duplicate',public.purchase_cosmetic_with_coins('name_gold','81111111-1111-4111-8111-111111111111'));
select pg_temp.inv_check((select result->>'amount_paid'='1000' and result->>'coin_balance'='1000' and result->>'duplicate'='false' from inventory_outputs where label='purchase'),'Gold exact debit and first receipt');
select pg_temp.inv_check((select result->>'duplicate'='true' and result->>'coin_balance'='1000' from inventory_outputs where label='duplicate'),'Identical purchase replay idempotent');
select pg_temp.inv_check((select count(*)=1 and max(quantity)=1 from public.player_inventory where item_id=(select id from public.cosmetic_items where item_key='name_gold')),'Purchase grants exactly one Gold');
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''drink_classic_tea'',''81111111-1111-4111-8111-111111111111'')','P0001','Reference reused for different item denied');
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''name_gold'',gen_random_uuid())','P0001','Non-stackable accidental rebuy denied');
insert into inventory_outputs values('equip',public.equip_cosmetic('name_gold','name_style'));
select pg_temp.inv_check((select result->'equipped' @> jsonb_build_array(jsonb_build_object('category','name_style','item_id',(select id from public.cosmetic_items where item_key='name_gold'))) from inventory_outputs where label='equip'),'Owned unlocked Gold equip works');
select public.unequip_cosmetic('name_style');
select pg_temp.inv_check((select i.item_key='name_standard' from public.player_equipped_cosmetics e join public.cosmetic_items i on i.id=e.item_id where e.category='name_style'),'Name unequip restores Standard');
select public.purchase_cosmetic_with_coins('drink_classic_tea','82222222-2222-4222-8222-222222222222');
select public.equip_cosmetic('drink_classic_tea','drink');
select public.unequip_cosmetic('drink');
select pg_temp.inv_check(not exists(select 1 from public.player_equipped_cosmetics where category='drink'),'Other slot unequip works');
reset role;
select pg_temp.inv_check((select count(*)=1 and sum(amount)=-1000 from public.coin_transactions where user_id=(select id from inventory_users where label='A') and reference_id='cosmetic:81111111-1111-4111-8111-111111111111'),'Exactly one Gold Coin debit ledger row');
select pg_temp.inv_check((select coins=750 and xp=400 and level=5 from public.profiles where id=(select id from inventory_users where label='A')),'Purchases preserve XP and derived Level');
select pg_temp.inv_check((select coins=0 and xp=0 and level=1 from public.profiles where id=(select id from inventory_users where label='B')),'Other player economy unchanged');
-- Force the grant to fail after debit; a failed RPC must roll the debit back too.
create function pg_temp.reject_inventory_grant() returns trigger language plpgsql as $$ begin raise exception 'rollback-test-grant-failure'; end $$;
create trigger rollback_test_grant_failure before insert on public.player_inventory for each row execute function pg_temp.reject_inventory_grant();
set local role authenticated;
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''drink_cola'',''83333333-3333-4333-8333-333333333333'')','P0001','Grant failure rolls purchase transaction back');
reset role;
drop trigger rollback_test_grant_failure on public.player_inventory;
select pg_temp.inv_check((select coins=750 from public.profiles where id=(select id from inventory_users where label='A')) and not exists(select 1 from public.coin_transactions where reference_id='cosmetic:83333333-3333-4333-8333-333333333333'),'Failed grant leaves no debit or receipt');
select public.equip_cosmetic('name_gold');
update public.cosmetic_items set is_active=false where item_key='name_gold';
set local role authenticated;
select pg_temp.inv_check(public.get_my_cosmetics()->'equipped' @> jsonb_build_array(jsonb_build_object('category','name_style','item_id',(select id from public.cosmetic_items where item_key='name_standard'))),'Invalidated equipped style resolves Standard fallback');
reset role;
update public.cosmetic_items set is_active=true where item_key='name_gold';
insert into public.cosmetic_items(item_key,display_name,category,coin_price,is_purchasable_with_coins,is_tournament_exclusive,is_admin_grant_only)
 values('qa_tournament','Rollback tournament','badge',1,true,true,false),('qa_admin','Rollback admin','title',1,true,false,true),('qa_expired','Rollback expiry','table_prop',1,true,false,false),('qa_inactive','Rollback inactive','table_prop',1,true,false,false);
select dominonline_private.grant_cosmetic((select id from inventory_users where label='A'),'qa_expired','admin_grant','expiry-test',1,now()+interval '1 day');
update public.player_inventory set acquired_at=now()-interval '2 hours',expires_at=now()-interval '1 hour' where item_id=(select id from public.cosmetic_items where item_key='qa_expired');
update public.cosmetic_items set is_active=false where item_key='qa_inactive';
set local role authenticated;
select pg_temp.inv_check(not exists(select 1 from public.cosmetic_items where item_key='qa_inactive'),'Inactive catalog item invisible');
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''qa_tournament'',gen_random_uuid())','P0001','Tournament normal purchase denied');
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''qa_admin'',gen_random_uuid())','P0001','Admin-only normal purchase denied');
select pg_temp.inv_deny('select public.equip_cosmetic(''qa_expired'')','P0001','Expired equip denied');
select pg_temp.inv_deny('select public.purchase_cosmetic_with_coins(''qa_inactive'',gen_random_uuid())','P0001','Inactive purchase denied');
reset role;
update public.cosmetic_items set allow_tournament_coin_purchase=true where item_key='qa_tournament';
set local role authenticated;
select pg_temp.inv_check(public.purchase_cosmetic_with_coins('qa_tournament',gen_random_uuid())->>'amount_paid'='1','Explicit tournament coin override works');
reset role;
set local role service_role;
select pg_temp.inv_check(dominonline_private.grant_cosmetic((select id from inventory_users where label='B'),'drink_cola','gift','future-gift-fixture')->>'duplicate'='false','Trusted grant path supports future gift source');
select pg_temp.inv_check(dominonline_private.grant_cosmetic((select id from inventory_users where label='B'),'drink_cola','gift','future-gift-fixture')->>'duplicate'='true','Trusted repeated grant idempotent');
select pg_temp.inv_deny('select dominonline_private.grant_cosmetic((select id from pg_temp.inventory_users where label=''B''),''drink_classic_tea'',''gift'',''future-gift-fixture'')','P0001','Trusted grant reference conflict denied');
reset role;
select count(*) as passed,jsonb_agg(label order by label) as checks from inventory_checks;
rollback;
