-- Gift gate, decided 2026-11-22 by the main session for the user: sending a cosmetic gift needs
-- 5 completed online matches. The "account at least 3 days old" alternative from
-- 20261122120100 is removed: a scripted alt account can collect offline coins and simply wait
-- 3 days, while an online match needs four real signed-in players.
-- Same body as 20261122120100 except the gate. Replays of completed gifts still return their receipt.
begin;

create or replace function dominonline_private.gift_cosmetic(recipient_username text,cosmetic_key text,gift_reference uuid,gift_message text default null)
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
 -- Sender gate (audit 1.4): 5 completed online matches. Account age no longer counts.
 if (select r.matches from dominonline_private.online_play_record(who) r)<5 then
  raise exception 'gift_sender_too_new';
 end if;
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
 grant_result:=dominonline_private.grant_cosmetic(recipient,cosmetic_key,'gift',gift_id::text,1,null);
 insert into public.gift_transactions(id,sender_user_id,recipient_user_id,item_id,item_key,recipient_username,
 coin_cost,coin_balance,coin_transaction_id,inventory_id,status,request_id,message,completed_at)
 values(gift_id,who,recipient,item.id,item.item_key,clean_name,item.coin_price,balance,debit_id,
 (grant_result->>'inventory_id')::uuid,'completed',gift_reference,clean_message,now()) returning * into old;
 return dominonline_private.gift_receipt(old,false);
end $$;

notify pgrst, 'reload schema';
commit;
