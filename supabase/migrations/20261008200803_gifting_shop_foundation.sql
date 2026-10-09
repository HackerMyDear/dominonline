-- A gift buys a new copy. Existing ownership is never transferred.
create table public.gift_transactions (
 id uuid primary key default gen_random_uuid(),
 sender_user_id uuid not null references auth.users(id) on delete cascade,
 recipient_user_id uuid not null references auth.users(id) on delete cascade,
 item_id uuid not null references public.cosmetic_items(id), item_key text not null,
 recipient_username text not null,
 coin_cost bigint not null check(coin_cost>=0), coin_balance bigint not null check(coin_balance>=0),
 coin_transaction_id uuid references public.coin_transactions(id),
 inventory_id uuid not null references public.player_inventory(id) on delete cascade,
 status text not null check(status in ('pending','completed','rejected','refunded')),
 request_id uuid not null check(request_id<>'00000000-0000-0000-0000-000000000000'),
 message text check(length(message)<=80 and message !~ '[[:cntrl:]<>]'),
 created_at timestamptz not null default now(), completed_at timestamptz,
 unique(sender_user_id,request_id), check(sender_user_id<>recipient_user_id),
 check(status<>'completed' or completed_at is not null)
);
create index gifts_sender_time_idx on public.gift_transactions(sender_user_id,created_at desc,id);
create index gifts_recipient_time_idx on public.gift_transactions(recipient_user_id,created_at desc,id);
create index gifts_item_idx on public.gift_transactions(item_id);
create index gifts_inventory_idx on public.gift_transactions(inventory_id);
create index gifts_coins_idx on public.gift_transactions(coin_transaction_id);
create table dominonline_private.gift_read_markers (
 gift_id uuid primary key references public.gift_transactions(id) on delete cascade,
 read_at timestamptz not null default now()
);
create table dominonline_private.gift_rate_windows (
 user_id uuid not null references auth.users(id) on delete cascade,
 action text not null check(action in ('lookup','send')),
 started_at timestamptz not null, attempts integer not null check(attempts>0), primary key(user_id,action)
);
alter table public.gift_transactions enable row level security;
alter table dominonline_private.gift_read_markers enable row level security;
alter table dominonline_private.gift_rate_windows enable row level security;
revoke all on public.gift_transactions,dominonline_private.gift_read_markers,dominonline_private.gift_rate_windows from public,anon,authenticated;
grant select(id,sender_user_id,recipient_user_id,item_id,item_key,recipient_username,coin_cost,status,request_id,message,created_at,completed_at) on public.gift_transactions to authenticated;
grant select,insert on public.gift_transactions to service_role;
grant select on dominonline_private.gift_read_markers,dominonline_private.gift_rate_windows to service_role;
create policy gifts_own_read on public.gift_transactions for select to authenticated
 using(sender_user_id=(select auth.uid()) or recipient_user_id=(select auth.uid()));

create function dominonline_private.gift_throttle(who uuid,operation text,maximum integer)
returns void language plpgsql security invoker set search_path='' as $$
declare n integer;
begin
 insert into dominonline_private.gift_rate_windows(user_id,action,started_at,attempts)
 values(who,operation,clock_timestamp(),1)
 on conflict(user_id,action) do update set
 attempts=case when gift_rate_windows.started_at<clock_timestamp()-interval '1 minute' then 1 else gift_rate_windows.attempts+1 end,
 started_at=case when gift_rate_windows.started_at<clock_timestamp()-interval '1 minute' then clock_timestamp() else gift_rate_windows.started_at end
 returning attempts into n;
 if n>maximum then raise exception using message='gift_rate_limited',errcode='P0001'; end if;
end $$;
create function dominonline_private.lookup_gift_recipient(exact_username text)
returns jsonb language plpgsql security definer set search_path='' as $$
declare who uuid:=auth.uid(); result jsonb;
begin
 if who is null or not exists(select 1 from public.profiles where id=who) then raise exception 'gift_auth_required'; end if;
 if exact_username is null or btrim(exact_username)!~'^[A-Za-z0-9_]{3,20}$' then raise exception 'gift_invalid_username'; end if;
 perform dominonline_private.gift_throttle(who,'lookup',10);
 select jsonb_build_object('user_id',p.id,'username',p.username,'display_name',p.display_name,'level',p.level)
 into result from public.profiles p where lower(p.username)=lower(btrim(exact_username));
 return case when result is null then '[]'::jsonb else jsonb_build_array(result) end;
end $$;
create function dominonline_private.gift_receipt(g public.gift_transactions,is_duplicate boolean)
returns jsonb language sql security invoker set search_path='' as $$
 select jsonb_build_object('gift_id',g.id,'request_id',g.request_id,'sender_user_id',g.sender_user_id,
 'recipient_user_id',g.recipient_user_id,'recipient_username',g.recipient_username,'item_id',g.item_id,
 'item_key',g.item_key,'inventory_id',g.inventory_id,'coin_cost',g.coin_cost,'coin_balance',g.coin_balance,
 'status',g.status,'duplicate',is_duplicate,'message',g.message,'created_at',g.created_at);
$$;
create function dominonline_private.gift_cosmetic(recipient_username text,cosmetic_key text,gift_reference uuid,gift_message text default null)
returns jsonb language plpgsql security definer set search_path='' as $$
declare
 who uuid:=auth.uid(); recipient uuid; sender public.profiles%rowtype; item public.cosmetic_items%rowtype;
 old public.gift_transactions%rowtype; owned public.player_inventory%rowtype;
 clean_name text:=lower(btrim(recipient_username)); clean_message text:=nullif(btrim(gift_message),'');
 grant_result jsonb; debit_id uuid; balance bigint; gift_id uuid:=gen_random_uuid();
begin
 if who is null then raise exception 'gift_auth_required'; end if;
 if gift_reference is null or gift_reference='00000000-0000-0000-0000-000000000000' then raise exception 'gift_invalid_reference'; end if;
 if clean_name is null or clean_name!~'^[a-z0-9_]{3,20}$' then raise exception 'gift_invalid_username'; end if;
 if length(clean_message)>80 or clean_message~'[[:cntrl:]<>]' then raise exception 'gift_invalid_message'; end if;
 -- Lock sender before replay lookup; simultaneous identical requests serialize here.
 -- For new sends lock both players in UUID order, including mutual A/B sends.
 select id into recipient from public.profiles where lower(username)=clean_name;
 select * into old from public.gift_transactions where sender_user_id=who and request_id=gift_reference;
 if old.id is not null then recipient:=old.recipient_user_id; end if;
 if recipient is null then raise exception 'gift_recipient_not_found'; end if;
 perform p.id from public.profiles p where p.id in(who,recipient) order by p.id for update;
 select * into sender from public.profiles where id=who;
 if sender.id is null then raise exception 'gift_auth_required'; end if;
 select * into old from public.gift_transactions where sender_user_id=who and request_id=gift_reference;
 if old.id is not null then
  if old.recipient_username<>clean_name or old.item_key is distinct from cosmetic_key or old.message is distinct from clean_message then raise exception 'gift_reference_conflict'; end if;
  if old.status<>'completed' then raise exception 'gift_not_completed'; end if;
  return dominonline_private.gift_receipt(old,true);
 end if;
 if who=recipient then raise exception 'gift_self_denied'; end if;
 select * into item from public.cosmetic_items where item_key=cosmetic_key for share;
 if item.id is null or not item.is_active or not exists(select 1 from public.cosmetic_categories c where c.category=item.category and c.is_active) then raise exception 'gift_item_unavailable'; end if;
 if not item.is_giftable or not item.is_purchasable_with_coins or item.coin_price is null or item.is_admin_grant_only
  or (item.is_tournament_exclusive and not item.allow_tournament_coin_purchase) then raise exception 'gift_not_giftable'; end if;
 if sender.level<item.required_level then raise exception 'gift_level_required'; end if;
 select * into owned from public.player_inventory where user_id=recipient and item_id=item.id for update;
 if owned.id is not null and (owned.expires_at is null or owned.expires_at>now()) and not item.is_stackable then raise exception 'gift_already_owned'; end if;
 if owned.id is not null and item.is_stackable and (owned.quantity=2147483647 or (item.max_owned is not null and owned.quantity>=item.max_owned)) then raise exception 'gift_quantity_limit'; end if;
 if sender.coins<item.coin_price then raise exception 'gift_insufficient_coins'; end if;
 perform dominonline_private.gift_throttle(who,'send',5);
 balance:=sender.coins;
 if item.coin_price>0 then
  select transaction_id,coin_balance into debit_id,balance from dominonline_private.apply_coins(who,-item.coin_price,'purchase','gift:'||gift_reference::text);
 end if;
 -- Recipient level intentionally does not gate receiving. Equip uses their own level.
 grant_result:=dominonline_private.grant_cosmetic(recipient,cosmetic_key,'gift',gift_id::text,1,null);
 insert into public.gift_transactions(id,sender_user_id,recipient_user_id,item_id,item_key,recipient_username,
 coin_cost,coin_balance,coin_transaction_id,inventory_id,status,request_id,message,completed_at)
 values(gift_id,who,recipient,item.id,item.item_key,clean_name,item.coin_price,balance,debit_id,
 (grant_result->>'inventory_id')::uuid,'completed',gift_reference,clean_message,now()) returning * into old;
 return dominonline_private.gift_receipt(old,false);
end $$;
create function dominonline_private.get_my_gifts(history_limit integer default 50)
returns jsonb language plpgsql security definer set search_path='' as $$
declare who uuid:=auth.uid(); result jsonb;
begin
 if who is null or not exists(select 1 from public.profiles where id=who) then raise exception 'gift_auth_required'; end if;
 if history_limit is null or history_limit<1 or history_limit>50 then raise exception 'gift_invalid_limit'; end if;
 select coalesce(jsonb_agg(j order by created_at desc,id desc),'[]'::jsonb) into result from (
 select g.id,g.created_at,jsonb_build_object('gift_id',g.id,'request_id',g.request_id,
 'sender_user_id',g.sender_user_id,'recipient_user_id',g.recipient_user_id,
 'sender_username',s.username,'sender_display_name',s.display_name,
 'recipient_username',r.username,'recipient_display_name',r.display_name,
 'item_key',g.item_key,'item_name',i.display_name,'coin_cost',g.coin_cost,'status',g.status,
 'message',g.message,'created_at',g.created_at,'is_received',g.recipient_user_id=who,
 'is_read',m.gift_id is not null) j
 from public.gift_transactions g join public.profiles s on s.id=g.sender_user_id
 join public.profiles r on r.id=g.recipient_user_id join public.cosmetic_items i on i.id=g.item_id
 left join dominonline_private.gift_read_markers m on m.gift_id=g.id
 where g.sender_user_id=who or g.recipient_user_id=who order by g.created_at desc,g.id desc limit history_limit) rows;
 return jsonb_build_object('user_id',who,'gifts',result,'unread_count',
 (select count(*) from public.gift_transactions g where g.recipient_user_id=who and g.status='completed' and not exists(select 1 from dominonline_private.gift_read_markers m where m.gift_id=g.id)));
end $$;
create function dominonline_private.mark_gift_read(gift_id uuid)
returns jsonb language plpgsql security definer set search_path='' as $$
declare who uuid:=auth.uid();
begin
 if who is null or not exists(select 1 from public.gift_transactions g where g.id=gift_id and g.recipient_user_id=who) then raise exception 'gift_read_denied'; end if;
 insert into dominonline_private.gift_read_markers(gift_id) values(gift_id) on conflict do nothing;
 return jsonb_build_object('gift_id',gift_id,'is_read',true);
end $$;
create function public.lookup_gift_recipient(exact_username text) returns jsonb language sql security invoker set search_path='' as $$ select dominonline_private.lookup_gift_recipient(exact_username); $$;
create function public.gift_cosmetic(recipient_username text,cosmetic_key text,gift_reference uuid,gift_message text default null) returns jsonb language sql security invoker set search_path='' as $$ select dominonline_private.gift_cosmetic(recipient_username,cosmetic_key,gift_reference,gift_message); $$;
create function public.get_my_gifts(history_limit integer default 50) returns jsonb language sql security invoker set search_path='' as $$ select dominonline_private.get_my_gifts(history_limit); $$;
create function public.mark_gift_read(gift_id uuid) returns jsonb language sql security invoker set search_path='' as $$ select dominonline_private.mark_gift_read(gift_id); $$;
revoke all on function dominonline_private.gift_throttle(uuid,text,integer),dominonline_private.gift_receipt(public.gift_transactions,boolean) from public,anon,authenticated,service_role;
revoke all on function dominonline_private.lookup_gift_recipient(text),dominonline_private.gift_cosmetic(text,text,uuid,text),dominonline_private.get_my_gifts(integer),dominonline_private.mark_gift_read(uuid),
 public.lookup_gift_recipient(text),public.gift_cosmetic(text,text,uuid,text),public.get_my_gifts(integer),public.mark_gift_read(uuid) from public,anon,authenticated;
grant execute on function dominonline_private.lookup_gift_recipient(text),dominonline_private.gift_cosmetic(text,text,uuid,text),dominonline_private.get_my_gifts(integer),dominonline_private.mark_gift_read(uuid),
 public.lookup_gift_recipient(text),public.gift_cosmetic(text,text,uuid,text),public.get_my_gifts(integer),public.mark_gift_read(uuid) to authenticated;
comment on table public.gift_transactions is 'Immutable client audit; future moderation reads via trusted service. Auth deletion cascades related audit. Refund/revoke requires a separate future workflow.';
