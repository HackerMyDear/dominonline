-- Temporary match drinks. Draft only; applying migrations is the user's task.
begin;
create table dominonline_private.social_match_rosters (
 match_id uuid primary key,
 active boolean not null,
 expires_at timestamptz not null,
 updated_at timestamptz not null default clock_timestamp()
);
create table dominonline_private.social_match_roster_players (
 match_id uuid not null references dominonline_private.social_match_rosters(match_id) on delete cascade,
 user_id uuid not null references auth.users(id) on delete cascade,
 seat_index integer not null check(seat_index between 0 and 3),
 primary key(match_id,user_id),unique(match_id,seat_index)
);
create index social_match_roster_players_user on dominonline_private.social_match_roster_players(user_id);
create table dominonline_private.social_table_gifts (
 id uuid primary key default gen_random_uuid(),
 match_id uuid not null,
 from_user uuid not null references auth.users(id) on delete cascade,
 to_user uuid references auth.users(id) on delete set null,
 item_key text not null check(item_key in ('drink_classic_tea','drink_lemon_tea','drink_turkish_coffee')),
 coin_cost integer not null check(coin_cost in (20,30,40)),
 coin_balance bigint not null check(coin_balance>=0),
 coin_transaction_id uuid not null references public.coin_transactions(id) on delete cascade,
 idempotency_key uuid not null,
 request_fingerprint bytea not null,
 created_at timestamptz not null default clock_timestamp(),
 unique(from_user,idempotency_key),check(from_user<>to_user)
);
create index social_table_gifts_sender_day on dominonline_private.social_table_gifts(from_user,created_at);
create index social_table_gifts_recipient on dominonline_private.social_table_gifts(to_user);
create index social_table_gifts_ledger on dominonline_private.social_table_gifts(coin_transaction_id);
alter table dominonline_private.social_match_rosters enable row level security;
alter table dominonline_private.social_match_roster_players enable row level security;
alter table dominonline_private.social_table_gifts enable row level security;
revoke all on dominonline_private.social_match_rosters,dominonline_private.social_match_roster_players,
 dominonline_private.social_table_gifts from public,anon,authenticated,service_role;

-- Only a trusted Worker/server service credential may establish membership.
-- Expiration is derived here; callers cannot choose an arbitrary long TTL.
create function dominonline_private.sync_social_match_roster(p_match_id uuid,p_roster jsonb,p_active boolean)
returns jsonb language plpgsql security definer set search_path='' as $$
declare checked_at timestamptz:=clock_timestamp(); member_count integer;
begin
 if current_setting('role',true) is distinct from 'service_role' then
  raise exception using errcode='42501',message='social_roster_service_required';
 end if;
 if p_match_id is null or p_active is null or p_roster is null or jsonb_typeof(p_roster)<>'array'
  or jsonb_array_length(p_roster)>4 then
  return jsonb_build_object('error','social_roster_invalid');
 end if;
 if p_active then
  if jsonb_array_length(p_roster)<>4 or exists(select 1 from jsonb_array_elements(p_roster) x where jsonb_typeof(x)<>'object') then
   return jsonb_build_object('error','social_roster_invalid');
  end if;
  if exists(
   select 1 from jsonb_array_elements(p_roster) x where (select count(*) from jsonb_object_keys(x))<>2
    or not(x ? 'userId' and x ? 'seat') or jsonb_typeof(x->'userId')<>'string'
    or (x->>'userId')!~*'^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$'
    or jsonb_typeof(x->'seat')<>'number' or (x->>'seat')!~'^[0-3]$'
  ) then return jsonb_build_object('error','social_roster_invalid'); end if;
  select count(*) into member_count from jsonb_array_elements(p_roster) x
  join auth.users u on u.id=(x->>'userId')::uuid join public.profiles p on p.id=u.id
  where not coalesce(u.is_anonymous,false);
  if member_count<>4 or (select count(distinct (x->>'userId')::uuid) from jsonb_array_elements(p_roster) x)<>4
   or (select count(distinct x->>'seat') from jsonb_array_elements(p_roster) x)<>4 then
   return jsonb_build_object('error','social_roster_invalid');
  end if;
 end if;
 insert into dominonline_private.social_match_rosters(match_id,active,expires_at,updated_at)
 values(p_match_id,p_active,checked_at+interval '120 seconds',checked_at)
 on conflict(match_id) do update set active=excluded.active,expires_at=excluded.expires_at,updated_at=excluded.updated_at;
 delete from dominonline_private.social_match_roster_players p where p.match_id=p_match_id;
 if p_active then
  insert into dominonline_private.social_match_roster_players(match_id,user_id,seat_index)
  select p_match_id,(x->>'userId')::uuid,(x->>'seat')::integer from jsonb_array_elements(p_roster) x;
 end if;
 return jsonb_build_object('match_id',p_match_id,'active',p_active,'expires_at',checked_at+interval '120 seconds');
end $$;

create function dominonline_private.social_table_gift_receipt(gift_id uuid,is_duplicate boolean,verified_recipient uuid) returns jsonb
language sql security invoker set search_path='' as $$
 select jsonb_build_object('id',g.id,'match_id',g.match_id,'from_user',g.from_user,'to_user',$3,
  'item_key',g.item_key,'coin_cost',g.coin_cost,'coin_balance',g.coin_balance,
  'idempotency_key',g.idempotency_key,'duplicate',$2)
 from dominonline_private.social_table_gifts g where g.id=$1;
$$;

create function dominonline_private.social_existing_table_gift(p_sender uuid,p_key uuid,p_match uuid,p_to uuid,p_item text)
returns jsonb language plpgsql security invoker set search_path='' as $$
declare prior dominonline_private.social_table_gifts;
begin
 select * into prior from dominonline_private.social_table_gifts g where g.from_user=p_sender and g.idempotency_key=p_key;
 if prior.id is null then return null; end if;
 if prior.request_fingerprint is distinct from extensions.digest(p_match::text||'|'||p_to::text||'|'||p_item,'sha256') then
  return jsonb_build_object('error','social_gift_reference_conflict');
 end if;
 -- Recipient account deletion nulls the clear UUID without removing the
 -- sender-owned financial receipt, daily count or immutable request identity.
 return dominonline_private.social_table_gift_receipt(prior.id,true,p_to);
end $$;

create function dominonline_private.send_table_gift(p_match_id uuid,p_to_user uuid,p_item_key text,p_idempotency_key uuid)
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
 select p.coins into balance from public.profiles p where p.id=caller;
 if balance is null or balance<price then return jsonb_build_object('error','social_insufficient_coins'); end if;
 select c.transaction_id,c.coin_balance into debit_id,balance
 from dominonline_private.apply_coins(caller,-price,'purchase','table_gift:'||receipt_id::text) c;
 insert into dominonline_private.social_table_gifts(id,match_id,from_user,to_user,item_key,coin_cost,coin_balance,coin_transaction_id,idempotency_key,request_fingerprint,created_at)
 values(receipt_id,p_match_id,caller,p_to_user,p_item_key,price,balance,debit_id,p_idempotency_key,
  extensions.digest(p_match_id::text||'|'||p_to_user::text||'|'||p_item_key,'sha256'),checked_at);
 return dominonline_private.social_table_gift_receipt(receipt_id,false,p_to_user);
end $$;

create function public.send_table_gift(match_id uuid,to_user uuid,item_key text,idempotency_key uuid) returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.send_table_gift($1,$2,$3,$4); $$;
create function public.sync_social_match_roster(match_id uuid,roster jsonb,active boolean) returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.sync_social_match_roster($1,$2,$3); $$;
revoke all on function dominonline_private.social_table_gift_receipt(uuid,boolean,uuid),
 dominonline_private.social_existing_table_gift(uuid,uuid,uuid,uuid,text),
 dominonline_private.send_table_gift(uuid,uuid,text,uuid),public.send_table_gift(uuid,uuid,text,uuid),
 dominonline_private.sync_social_match_roster(uuid,jsonb,boolean),public.sync_social_match_roster(uuid,jsonb,boolean)
 from public,anon,authenticated,service_role;
grant execute on function dominonline_private.send_table_gift(uuid,uuid,text,uuid),public.send_table_gift(uuid,uuid,text,uuid) to authenticated;
grant execute on function dominonline_private.sync_social_match_roster(uuid,jsonb,boolean),public.sync_social_match_roster(uuid,jsonb,boolean) to service_role;
comment on function public.send_table_gift(uuid,uuid,text,uuid) is 'Temporary match drink purchase; no inventory/XP changes. Server-authenticated dedicated or short-lived Cloudflare service roster required. Listen/LAN rooms without a trusted roster fail closed.';
comment on column dominonline_private.social_table_gifts.to_user is 'Cleared on recipient Auth deletion. Sender-owned immutable financial receipt and daily count remain; SHA-256 request fingerprint prevents reusing its idempotency key for another recipient.';
notify pgrst, 'reload schema';
commit;
