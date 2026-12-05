-- Rollback-only pgTAP for 20261203100000_admin_gm_powers.sql.
-- Local run: node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
begin;
create extension if not exists pgtap with schema extensions;
set local search_path=public,extensions;
select no_plan();

create temporary table gm_users(label text primary key,id uuid not null);
insert into gm_users select label,gen_random_uuid() from unnest(array['ADMIN','P','Q']) label;
insert into auth.users(id,email,raw_user_meta_data)
select id,id||'@example.invalid',jsonb_build_object('username','gm_'||lower(label)||substr(replace(id::text,'-',''),1,10),'display_name','GM QA '||label) from gm_users;
insert into public.user_roles(user_id,role) select id,'admin' from gm_users where label='ADMIN'
on conflict(user_id) do update set role='admin';
create temporary table gm_out(label text primary key,j jsonb,n bigint);
grant select on gm_users to authenticated, anon;
grant select,insert on gm_out to authenticated, anon;
create temporary table gm_item as select item_key from public.cosmetic_items i
    join public.cosmetic_categories c on c.category=i.category and c.is_active
    where i.is_active and not i.is_stackable and i.item_key<>'name_standard' order by i.item_key limit 1;
grant select on gm_item to authenticated;
insert into public.player_reports(reporter,target,reason,details)
select (select id from gm_users where label='Q'),(select id from gm_users where label='P'),'name','bad name';

-- A plain player is refused everywhere.
select set_config('request.jwt.claim.sub',(select id::text from gm_users where label='P'),true);
set local role authenticated;
select throws_ok('select public.admin_dashboard()','42501','admin_required','player: no dashboard');
select throws_ok(format('select public.admin_adjust_coins(%L,100,%L)',(select id from gm_users where label='P'),'self gift'),'42501','admin_required','player: no coins for self');
select throws_ok(format('select public.admin_set_admin(%L,true)',(select id from gm_users where label='P')),'42501','admin_required','player: cannot make self admin');
select throws_ok('select public.admin_upsert_announcement(null,''x'','''',''info'',null,now()+interval ''1 day'')','42501','admin_required','player: no announcements');
select throws_ok('select public.admin_get_game_config()','42501','admin_required','player: no config');
reset role;
select ok(not has_function_privilege('anon','public.admin_get_player(uuid)','EXECUTE'),'anon cannot read players');
select ok(has_function_privilege('anon','public.get_announcements()','EXECUTE'),'anon can read announcements');
select ok(not has_function_privilege('authenticated','dominonline_private.admin_notify(uuid,uuid,text,text,text)','EXECUTE'),'helpers are private');

insert into gm_out(label,n) select 'p_coins',coins from public.profiles where id=(select id from gm_users where label='P');
insert into gm_out(label,n) select 'admin_coins',coins from public.profiles where id=(select id from gm_users where label='ADMIN');

-- Admin actions.
select set_config('request.jwt.claim.sub',(select id::text from gm_users where label='ADMIN'),true);
set local role authenticated;
insert into gm_out(label,j) values('dash',public.admin_dashboard());
insert into gm_out(label,j) select 'coins_up',public.admin_adjust_coins(id,500,'test gift') from gm_users where label='P';
insert into gm_out(label,j) select 'coins_bad_reason',public.admin_adjust_coins(id,500,'x') from gm_users where label='P';
insert into gm_out(label,j) select 'coins_too_big',public.admin_adjust_coins(id,2000000,'too much') from gm_users where label='P';
insert into gm_out(label,j) select 'coins_negative',public.admin_adjust_coins(id,-900000,'take all') from gm_users where label='P';
insert into gm_out(label,j) select 'coins_down',public.admin_adjust_coins(id,-200,'correction test') from gm_users where label='P';
insert into gm_out(label,j) select 'xp_up',public.admin_adjust_xp(id,150,'xp test') from gm_users where label='P';
insert into gm_out(label,j) select 'grant',public.admin_grant_item(u.id,(select item_key from gm_item),'item test') from gm_users u where label='P';
insert into gm_out(label,j) select 'grant_protected',public.admin_grant_item(u.id,'name_standard','item test') from gm_users u where label='P';
insert into gm_out(label,j) select 'revoke',public.admin_revoke_item(u.id,(select item_key from gm_item),'revoke test') from gm_users u where label='P';
insert into gm_out(label,j) select 'revoke_again',public.admin_revoke_item(u.id,(select item_key from gm_item),'revoke test') from gm_users u where label='P';
insert into gm_out(label,j) select 'unlock_for',public.admin_unlock_all_cosmetics_for(id) from gm_users where label='Q';
insert into gm_out(label,j) select 'rename',public.admin_rename_player(id,'  Yeni Ad  ','offensive name') from gm_users where label='P';
insert into gm_out(label,j) select 'self_demote',public.admin_set_admin(id,false) from gm_users where label='ADMIN';
insert into gm_out(label,j) select 'promote',public.admin_set_admin(id,true) from gm_users where label='Q';
insert into gm_out(label,j) select 'demote',public.admin_set_admin(id,false) from gm_users where label='Q';
insert into gm_out(label,j) select 'msg',public.admin_send_message(id,'Salam','Test mesajı') from gm_users where label='P';
insert into gm_out(label,j) values('ann',public.admin_upsert_announcement(null,'Yeni il','Bayram turniri','event',null,now()+interval '2 days'));
insert into gm_out(label,j) values('ann_future',public.admin_upsert_announcement(null,'Gələcək','','info',now()+interval '1 day',now()+interval '2 days'));
insert into gm_out(label,j) values('ann_bad',public.admin_upsert_announcement(null,'X','','info',null,now()+interval '90 days'));
insert into gm_out(label,j) values('ann_bad_style',public.admin_upsert_announcement(null,'X','','<b>',null,now()+interval '1 day'));
insert into gm_out(label,j) values('cosm_ok',public.admin_update_cosmetic((select item_key from gm_item),'{"coin_price":777,"sort_order":5}'));
insert into gm_out(label,j) values('cosm_bad_key',public.admin_update_cosmetic((select item_key from gm_item),'{"metadata":{}}'));
insert into gm_out(label,j) values('cosm_bad_price',public.admin_update_cosmetic((select item_key from gm_item),'{"coin_price":-5}'));
insert into gm_out(label,j) values('cup_on',public.admin_set_weekly_cup(true));
insert into gm_out(label,j) values('cup_off',public.admin_set_weekly_cup(false));
insert into gm_out(label,j) values('cfg',public.admin_get_game_config());
insert into gm_out(label,j) values('cosm_list',public.admin_list_cosmetics());
insert into gm_out(label,j) values('reports',public.admin_list_reports(10));
insert into gm_out(label,j) values('matches',public.admin_list_recent_matches(10));
insert into gm_out(label,j) select 'card',public.admin_get_player(id) from gm_users where label='P';
insert into gm_out(label,j) values('card_missing',public.admin_get_player(gen_random_uuid()));
reset role;

select ok((select j ? 'players_total' and j ? 'online_now' from gm_out where label='dash'),'dashboard has numbers');
select is((select (j->>'ok')::boolean from gm_out where label='coins_up'),true,'coins granted');
select is((select j->>'error' from gm_out where label='coins_bad_reason'),'admin_reason_required','reason required');
select is((select j->>'error' from gm_out where label='coins_too_big'),'admin_amount_invalid','amount capped');
select is((select j->>'error' from gm_out where label='coins_negative'),'admin_balance_negative','balance cannot go below 0');
select is((select coins from public.profiles where id=(select id from gm_users where label='P')),
    (select n from gm_out where label='p_coins')+300,'player balance +500 -200');
select is((select count(*)::int from public.coin_transactions where user_id=(select id from gm_users where label='P')
    and source in ('admin_grant','correction')),2,'both coin moves are in the ledger');
select is((select coins from public.profiles where id=(select id from gm_users where label='ADMIN')),
    (select n from gm_out where label='admin_coins'),'admin balance untouched');
select is((select (j->>'ok')::boolean from gm_out where label='xp_up'),true,'xp granted');
select is((select count(*)::int from public.xp_transactions where user_id=(select id from gm_users where label='P') and source='admin_grant'),1,'xp in ledger');
select is((select (j->>'ok')::boolean from gm_out where label='grant'),true,'item granted');
select is((select j->>'error' from gm_out where label='grant_protected'),'admin_item_not_found','default name not grantable');
select is((select (j->>'ok')::boolean from gm_out where label='revoke'),true,'item revoked');
select is((select j->>'error' from gm_out where label='revoke_again'),'admin_item_not_owned','revoke twice reports not owned');
select ok((select (j->>'granted')::int from gm_out where label='unlock_for')>10,'unlock all for another player');
select is((select display_name from public.profiles where id=(select id from gm_users where label='P')),'Yeni Ad','rename trimmed');
select is((select j->>'error' from gm_out where label='self_demote'),'admin_self_demote','admin cannot demote self');
select is((select role from public.user_roles where user_id=(select id from gm_users where label='Q')),'player','promote then demote');
select is((select (j->>'ok')::boolean from gm_out where label='ann'),true,'announcement created');
select is((select j->>'error' from gm_out where label='ann_bad'),'admin_dates_invalid','announcement max 60 days');
select is((select j->>'error' from gm_out where label='ann_bad_style'),'admin_style_invalid','unknown style refused');
select is((select (j->>'ok')::boolean from gm_out where label='cosm_ok'),true,'cosmetic edited');
select is((select coin_price from public.cosmetic_items where item_key=(select item_key from gm_item)),777::bigint,'price changed');
select is((select j->>'error' from gm_out where label='cosm_bad_key'),'admin_patch_invalid','unknown patch key refused');
select is((select j->>'error' from gm_out where label='cosm_bad_price'),'admin_patch_invalid','negative price refused');
select is((select enabled from dominonline_private.weekly_cup_config),false,'weekly cup toggled');
select ok((select jsonb_array_length(j->'seasons')>=1 from gm_out where label='cfg'),'config lists seasons');
select ok((select jsonb_array_length(j)>10 from gm_out where label='cosm_list'),'cosmetics listed');
select ok((select jsonb_array_length(j)>=1 from gm_out where label='reports'),'reports listed');
select ok((select jsonb_typeof(j)='array' from gm_out where label='matches'),'matches listed');
select ok((select j->'profile'->>'display_name'='Yeni Ad' and jsonb_array_length(j->'coin_tx')=2
    and jsonb_array_length(j->'reports_against')=1 from gm_out where label='card'),'player card shows wallet and reports');
select is((select j->>'error' from gm_out where label='card_missing'),'admin_player_not_found','missing player');
select ok((select count(*) from dominonline_private.admin_audit_log where actor_id=(select id from gm_users where label='ADMIN'))>=14,'writes are audited');

-- Player side: guests see the live announcement only; P sees own messages; Q does not see P's.
set local role anon;
insert into gm_out(label,j) values('anon_ann',public.get_announcements());
reset role;
select ok((select jsonb_array_length(j)=1 and j->0->>'title'='Yeni il' from gm_out where label='anon_ann'),'guest sees live banner, not the future one');

select set_config('request.jwt.claim.sub',(select id::text from gm_users where label='P'),true);
set local role authenticated;
insert into gm_out(label,j) values('p_msgs',public.get_my_messages(20));
insert into gm_out(label,j) values('p_mark',public.mark_my_messages_read());
insert into gm_out(label,j) values('p_msgs2',public.get_my_messages(20));
reset role;
select is((select (j->>'unread')::int from gm_out where label='p_msgs'),6,'P got coins x2, xp, item, rename, message notes');
select ok((select j->'messages' @> '[{"kind":"coins","title":"Hədiyyə"}]' from gm_out where label='p_msgs'),'coin gift note');
select is((select (j->>'marked')::int from gm_out where label='p_mark'),6,'mark read');
select is((select (j->>'unread')::int from gm_out where label='p_msgs2'),0,'nothing unread after mark');

select set_config('request.jwt.claim.sub',(select id::text from gm_users where label='Q'),true);
set local role authenticated;
insert into gm_out(label,j) values('q_msgs',public.get_my_messages(20));
select throws_ok(format('select public.admin_resolve_report(%L)',(select (j->'reports_against'->0->>'id') from gm_out where label='card')),'42501','admin_required','player cannot resolve reports');
reset role;
select ok((select not (j->'messages' @> '[{"kind":"coins"}]') from gm_out where label='q_msgs'),'Q does not see P messages');

-- End the announcement; resolve the report.
select set_config('request.jwt.claim.sub',(select id::text from gm_users where label='ADMIN'),true);
set local role authenticated;
insert into gm_out(label,j) select 'ann_end',public.admin_end_announcement((j->>'id')::uuid) from gm_out where label='ann';
insert into gm_out(label,j) select 'ann_end_future',public.admin_end_announcement((j->>'id')::uuid) from gm_out where label='ann_future';
insert into gm_out(label,j) select 'resolve',public.admin_resolve_report((j->'reports_against'->0->>'id')::uuid,'ok') from gm_out where label='card';
insert into gm_out(label,j) values('ann_after',public.get_announcements());
reset role;
select is((select (j->>'ok')::boolean from gm_out where label='ann_end'),true,'announcement ended');
select is((select (j->>'ok')::boolean from gm_out where label='ann_end_future'),true,'future announcement ended');
select is((select jsonb_array_length(j) from gm_out where label='ann_after'),0,'no live banner after end');
select is((select (j->>'ok')::boolean from gm_out where label='resolve'),true,'report resolved');
select ok(not exists(select 1 from public.player_reports where target=(select id from gm_users where label='P')),'report removed');

select * from finish();
rollback;
