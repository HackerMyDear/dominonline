-- Rollback-only pgTAP for 20261202600000_admin_unlock_cosmetics.sql.
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table au_users(label text primary key,id uuid not null);
insert into au_users select label,gen_random_uuid() from unnest(array['ADMIN','P']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','au_'||lower(label)||substr(replace(id::text,'-',''),1,10),'display_name','Unlock QA '||label) from au_users;
insert into public.user_roles(user_id,role) select id,'admin' from au_users where label='ADMIN'
on conflict(user_id) do update set role='admin';
create temporary table au_out(label text primary key,j jsonb,coins bigint);
grant select on au_users to authenticated;
grant select,insert on au_out to authenticated;

select set_config('request.jwt.claim.sub',(select id::text from au_users where label='P'),true);
set local role authenticated;
select throws_ok('select public.admin_unlock_all_cosmetics()','42501','admin_required','a player cannot unlock everything');
reset role;
select ok(not has_function_privilege('anon','public.admin_unlock_all_cosmetics()','EXECUTE'),'anon cannot call unlock');

insert into au_out(label,coins) select 'coins_before',coins from public.profiles where id=(select id from au_users where label='ADMIN');
select set_config('request.jwt.claim.sub',(select id::text from au_users where label='ADMIN'),true);
set local role authenticated;
insert into au_out(label,j) values('first',public.admin_unlock_all_cosmetics());
insert into au_out(label,j) values('second',public.admin_unlock_all_cosmetics());
reset role;

select ok((select (j->>'granted')::int from au_out where label='first')>10,'admin gets the catalogue');
select is((select (j->>'granted')::int from au_out where label='second'),0,'second call grants nothing new');
select is((select (j->>'skipped')::int from au_out where label='first'),0,'no item fails to grant');
select ok(not exists(
    select 1 from public.cosmetic_items i join public.cosmetic_categories c on c.category=i.category and c.is_active
    where i.is_active and not i.is_stackable and i.item_key<>'name_standard'
      and not exists(select 1 from public.player_inventory v where v.item_id=i.id and v.user_id=(select id from au_users where label='ADMIN'))),
    'admin owns every active non-stackable item');
select ok(exists(select 1 from public.player_inventory v join public.cosmetic_items i on i.id=v.item_id
    where v.user_id=(select id from au_users where label='ADMIN') and i.item_key='snack_new_year_shekerbura'),'season items included');
select is((select coins from public.profiles where id=(select id from au_users where label='ADMIN')),
    (select coins from au_out where label='coins_before'),'coins never move');
select is((select count(*)::int from public.player_inventory where user_id=(select id from au_users where label='P')
    and acquisition_source='admin_grant'),0,'other players get nothing');
select is((select count(*)::int from dominonline_private.admin_audit_log where action='unlock_cosmetics'
    and actor_id=(select id from au_users where label='ADMIN')),2,'both calls are audited');

select * from finish();
rollback;
