-- Free daily tea ("Çay məndən"): the first classic tea a player sends each Baku day costs 0 coins.
-- Paid gifts, limits, receipts and verification are unchanged.
begin;

alter table dominonline_private.social_table_gifts drop constraint social_table_gifts_coin_cost_check;
alter table dominonline_private.social_table_gifts add constraint social_table_gifts_coin_cost_check
 check (coin_cost in (20,30,40) or (coin_cost=0 and item_key='drink_classic_tea'));
alter table dominonline_private.social_table_gifts alter column coin_transaction_id drop not null;
alter table dominonline_private.social_table_gifts add constraint social_table_gifts_paid_ledger
 check ((coin_cost=0) = (coin_transaction_id is null));

-- Latest body: 20261129160000_block_report.sql (only the free first tea is new)
create or replace function dominonline_private.send_table_gift(p_match_id uuid,p_to_user uuid,p_item_key text,p_idempotency_key uuid)
returns jsonb language plpgsql security definer set search_path='' as $$
declare
 caller uuid:=dominonline_private.social_caller();
 existing jsonb;
 session public.match_sessions;
 roster dominonline_private.social_match_rosters;
 receipt_id uuid:=gen_random_uuid();
 debit_id uuid;
 price integer;
 balance bigint;
 checked_at timestamptz;
 day_start timestamptz;
 use_dedicated boolean:=false;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 if p_match_id is null or p_to_user is null or p_idempotency_key is null
  or p_idempotency_key='00000000-0000-0000-0000-000000000000'::uuid then
  return jsonb_build_object('error','social_gift_request_invalid');
 end if;
 -- Historical immutable receipts remain replayable after match expiry/end.
 existing:=dominonline_private.social_existing_table_gift(caller,p_idempotency_key,p_match_id,p_to_user,p_item_key);
 if existing is not null then return existing; end if;
 if p_to_user=caller then return jsonb_build_object('error','social_self_denied'); end if;
 price:=case p_item_key when 'drink_classic_tea' then 20 when 'drink_lemon_tea' then 30 when 'drink_turkish_coffee' then 40 end;
 if price is null then return jsonb_build_object('error','social_gift_item_invalid'); end if;

 -- Match lifecycle lock order matches the existing dedicated service commands.
 perform t.id from public.tournaments t where t.id=(select s.tournament_id from public.match_sessions s where s.id=p_match_id) for update;
 select * into session from public.match_sessions s where s.id=p_match_id for update;
 -- A concurrent identical purchase may have committed while this call waited
 -- for lifecycle admission. Return its receipt BEFORE rejecting an ended or
 -- expired session. The same fence follows the Cloudflare roster lock below.
 existing:=dominonline_private.social_existing_table_gift(caller,p_idempotency_key,p_match_id,p_to_user,p_item_key);
 if existing is not null then return existing; end if;
 checked_at:=clock_timestamp();
 if session.id is not null then
  use_dedicated:=true;
  if session.status<>'in_progress' or session.expires_at<=checked_at or session.last_heartbeat_at is null
   or session.last_heartbeat_at<=checked_at-interval '90 seconds'
   or not exists(select 1 from dominonline_private.match_server_credentials c
    where c.session_id=session.id and c.instance_id=session.server_instance_id and c.registered_at is not null and c.revoked_at is null) then
   return jsonb_build_object('error','social_match_unavailable');
  end if;
  perform p.id from public.match_session_players p where p.match_session_id=session.id and p.user_id in(caller,p_to_user) order by p.user_id for update;
  if (select count(*) from public.match_session_players p where p.match_session_id=session.id
   and p.user_id in(caller,p_to_user) and p.assignment_status='connected')<>2 then
   return jsonb_build_object('error','social_match_member_required');
  end if;
 else
  select * into roster from dominonline_private.social_match_rosters r where r.match_id=p_match_id for update;
  existing:=dominonline_private.social_existing_table_gift(caller,p_idempotency_key,p_match_id,p_to_user,p_item_key);
  if existing is not null then return existing; end if;
  if roster.match_id is null or not roster.active or roster.expires_at<=checked_at then
   return jsonb_build_object('error','social_match_unavailable');
  end if;
  if (select count(*) from dominonline_private.social_match_roster_players p where p.match_id=p_match_id and p.user_id in(caller,p_to_user))<>2 then
   return jsonb_build_object('error','social_match_member_required');
  end if;
 end if;
 -- Session/roster -> both profiles in UUID order. This serializes per-sender
 -- daily counts, concurrent idempotency retries, and balance changes.
 perform p.id from public.profiles p where p.id in(caller,p_to_user) order by p.id for update;
 existing:=dominonline_private.social_existing_table_gift(caller,p_idempotency_key,p_match_id,p_to_user,p_item_key);
 if existing is not null then return existing; end if;
 if not exists(select 1 from public.profiles p where p.id=p_to_user) then
  return jsonb_build_object('error','social_match_member_required');
 end if;
 if dominonline_private.is_blocked_between(caller,p_to_user) then
  return jsonb_build_object('error','social_blocked');
 end if;
 checked_at:=clock_timestamp();
 if (use_dedicated and (session.expires_at<=checked_at or session.last_heartbeat_at<=checked_at-interval '90 seconds'))
  or (not use_dedicated and roster.expires_at<=checked_at) then
  return jsonb_build_object('error','social_match_unavailable');
 end if;
 day_start:=date_trunc('day',checked_at at time zone 'Asia/Baku') at time zone 'Asia/Baku';
 if (select count(*) from dominonline_private.social_table_gifts g where g.from_user=caller
  and g.created_at>=day_start and g.created_at<day_start+interval '1 day')>=10 then
  return jsonb_build_object('error','social_gift_daily_limit');
 end if;
 -- "Çay məndən": the first classic tea a player sends each Baku day is on the house.
 if p_item_key='drink_classic_tea' and not exists(select 1 from dominonline_private.social_table_gifts g
  where g.from_user=caller and g.coin_cost=0 and g.created_at>=day_start and g.created_at<day_start+interval '1 day') then
  price:=0;
 end if;
 select p.coins into balance from public.profiles p where p.id=caller;
 if balance is null or balance<price then return jsonb_build_object('error','social_insufficient_coins'); end if;
 if price>0 then
  select c.transaction_id,c.coin_balance into debit_id,balance
  from dominonline_private.apply_coins(caller,-price,'purchase','table_gift:'||receipt_id::text) c;
 end if;
 insert into dominonline_private.social_table_gifts(id,match_id,from_user,to_user,item_key,coin_cost,coin_balance,coin_transaction_id,idempotency_key,request_fingerprint,created_at)
 values(receipt_id,p_match_id,caller,p_to_user,p_item_key,price,balance,debit_id,p_idempotency_key,
  extensions.digest(p_match_id::text||'|'||p_to_user::text||'|'||p_item_key,'sha256'),checked_at);
 return dominonline_private.social_table_gift_receipt(receipt_id,false,p_to_user);
end $$;

notify pgrst, 'reload schema';
commit;
