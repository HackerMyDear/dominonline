-- Rollback-only pgTAP for 20261207100000_sales_price_role.sql.
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table sp_users(label text primary key,id uuid not null);
insert into sp_users select label,gen_random_uuid() from unnest(array['ADMIN','SALES','P']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','sp_'||lower(label)||substr(replace(id::text,'-',''),1,10),'display_name','SP QA '||label) from sp_users;
insert into public.user_roles(user_id,role) select id,'admin' from sp_users where label='ADMIN'
on conflict(user_id) do update set role='admin';
create temporary table sp_item as select item_key,coin_price from public.cosmetic_items
    where coin_price is not null order by item_key limit 1;
create temporary table sp_out(label text primary key,j jsonb);
grant select on sp_users,sp_item to authenticated;
grant select,insert on sp_out to authenticated;

-- A plain player cannot list or change prices, and cannot hand out the role.
select set_config('request.jwt.claim.sub',(select id::text from sp_users where label='P'),true);
set local role authenticated;
select throws_ok('select public.sales_list_prices()','42501','price_editor_required','player: no price list');
select throws_ok(format('select public.sales_set_price(%L,1)',(select item_key from sp_item)),'42501','price_editor_required','player: no price change');
select throws_ok(format('select public.admin_set_sales(%L,true)',(select id from sp_users where label='P')),'42501','admin_required','player: cannot make self sales');
reset role;

-- The admin makes SALES a sales specialist; an admin cannot be turned into one.
select set_config('request.jwt.claim.sub',(select id::text from sp_users where label='ADMIN'),true);
set local role authenticated;
select is((public.admin_set_sales((select id from sp_users where label='SALES'),true))->>'ok','true','admin grants the sales role');
select is(public.admin_get_role((select id from sp_users where label='SALES')),'sales','role reads back as sales');
select is((public.admin_set_sales((select id from sp_users where label='ADMIN'),true))->>'error','admin_target_is_admin','admin is never demoted to sales');
reset role;

-- The sales user lists prices and changes one; nothing else is allowed.
select set_config('request.jwt.claim.sub',(select id::text from sp_users where label='SALES'),true);
set local role authenticated;
select is(public.get_my_role(),'sales','get_my_role says sales');
select ok(jsonb_array_length(public.sales_list_prices())>0,'sales user sees the price list');
insert into sp_out select 'set',public.sales_set_price((select item_key from sp_item),(select coin_price+7 from sp_item));
select is((select j->>'ok' from sp_out where label='set'),'true','sales user changes a price');
select is((public.sales_set_price((select item_key from sp_item),-1))->>'error','price_invalid','negative price refused');
select is((public.sales_set_price((select item_key from sp_item),10000001))->>'error','price_invalid','too high price refused');
select is((public.sales_set_price('no_such_item',5))->>'error','admin_item_not_found','unknown item refused');
select throws_ok('select public.admin_list_cosmetics()','42501','admin_required','sales: no full item admin');
select throws_ok(format('select public.admin_update_cosmetic(%L,%L::jsonb)',(select item_key from sp_item),'{"is_active":false}'),'42501','admin_required','sales: cannot hide items');
select throws_ok(format('select public.admin_adjust_coins(%L,100,%L)',(select id from sp_users where label='SALES'),'self gift'),'42501','admin_required','sales: no coins');
select throws_ok(format('select public.admin_set_sales(%L,true)',(select id from sp_users where label='P')),'42501','admin_required','sales: cannot hand out the role');
reset role;

select is((select coin_price from public.cosmetic_items where item_key=(select item_key from sp_item)),
    (select coin_price+7 from sp_item),'new price stored');
select is((select (payload->>'old_price')::bigint from dominonline_private.admin_audit_log
    where action='price' and target=(select item_key from sp_item) order by created_at desc limit 1),
    (select coin_price from sp_item),'audit keeps the old price');

-- The admin removes the role again.
select set_config('request.jwt.claim.sub',(select id::text from sp_users where label='ADMIN'),true);
set local role authenticated;
select is((public.admin_set_sales((select id from sp_users where label='SALES'),false))->>'ok','true','admin removes the sales role');
select is(public.admin_get_role((select id from sp_users where label='SALES')),'player','back to player');
reset role;
select set_config('request.jwt.claim.sub',(select id::text from sp_users where label='SALES'),true);
set local role authenticated;
select throws_ok('select public.sales_list_prices()','42501','price_editor_required','former sales user is refused');
reset role;

select * from finish();
rollback;
