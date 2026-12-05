-- Player blocking, reporting, and server-relative invite expiry (2026-11-29).
begin;

-- Tables -------------------------------------------------------------------------------------------
create table public.player_blocks (
    blocker uuid not null references auth.users(id) on delete cascade,
    blocked uuid not null references auth.users(id) on delete cascade,
    created_at timestamptz not null default clock_timestamp(),
    primary key (blocker, blocked),
    constraint player_blocks_not_self check (blocker <> blocked)
);
create index player_blocks_blocked on public.player_blocks(blocked);
create index player_blocks_blocker_created on public.player_blocks(blocker, created_at desc);

create table public.player_reports (
    id uuid primary key default gen_random_uuid(),
    reporter uuid not null references auth.users(id) on delete cascade,
    target uuid not null references auth.users(id) on delete cascade,
    reason text not null check (reason in ('abuse', 'cheating', 'name', 'spam', 'other')),
    details text check (details is null or char_length(details) <= 300),
    created_at timestamptz not null default clock_timestamp(),
    constraint player_reports_not_self check (reporter <> target)
);
create index player_reports_reporter_time on public.player_reports(reporter, created_at);
create index player_reports_reporter_target_time on public.player_reports(reporter, target, created_at);
create index player_reports_target on public.player_reports(target);

alter table public.player_blocks enable row level security;
alter table public.player_reports enable row level security;
revoke all on public.player_blocks, public.player_reports from public, anon, authenticated, service_role;
grant select on public.player_blocks to authenticated;
create policy player_blocks_self on public.player_blocks for select to authenticated
    using ((select auth.uid()) = blocker);

-- Block helper -------------------------------------------------------------------------------------
create function dominonline_private.is_blocked_between(a uuid, b uuid) returns boolean
language sql stable security definer set search_path = '' as $$
    select exists (
        select 1 from public.player_blocks pb
         where (pb.blocker = $1 and pb.blocked = $2)
            or (pb.blocker = $2 and pb.blocked = $1)
    );
$$;

-- Block / unblock / list RPCs ----------------------------------------------------------------------
create function dominonline_private.block_player(target uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    if target is null or target = caller then return jsonb_build_object('error', 'social_self_denied'); end if;
    perform p.id from public.profiles p where p.id in (caller, target) order by p.id for update;
    if not exists (select 1 from public.profiles p join auth.users u on u.id = p.id
                    where p.id = target and not coalesce(u.is_anonymous, false)) then
        return jsonb_build_object('error', 'social_user_not_found');
    end if;
    if not exists (select 1 from public.player_blocks pb where pb.blocker = caller and pb.blocked = target) then
        if (select count(*) from public.player_blocks pb where pb.blocker = caller) >= 500 then
            return jsonb_build_object('error', 'social_block_limit');
        end if;
    end if;
    delete from public.room_invites i
     where (i.from_user = caller and i.to_user = target)
        or (i.from_user = target and i.to_user = caller);
    delete from public.friendships f
     where least(f.requester, f.addressee) = least(caller, target)
       and greatest(f.requester, f.addressee) = greatest(caller, target);
    insert into public.player_blocks(blocker, blocked)
    values (caller, target)
    on conflict (blocker, blocked) do nothing;
    return jsonb_build_object('blocked', true, 'user_id', target);
end $$;

create function dominonline_private.unblock_player(target uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    if target is null or target = caller then return jsonb_build_object('error', 'social_self_denied'); end if;
    delete from public.player_blocks pb where pb.blocker = caller and pb.blocked = target;
    return jsonb_build_object('unblocked', true, 'user_id', target);
end $$;

create function dominonline_private.list_blocked_players() returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    result jsonb;
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    select coalesce(jsonb_agg(jsonb_build_object(
        'user_id', p.id,
        'display_name', p.display_name,
        'player_number', p.player_number
    ) order by pb.created_at desc, p.id), '[]'::jsonb) into result
      from public.player_blocks pb
      join public.profiles p on p.id = pb.blocked
     where pb.blocker = caller;
    return jsonb_build_object('blocked', result);
end $$;

-- Report RPC ---------------------------------------------------------------------------------------
create function dominonline_private.report_player(target uuid, reason text, details text default null) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    clean_reason text := lower(btrim(reason));
    clean_details text := nullif(btrim(details), '');
    checked_at timestamptz;
    day_start timestamptz;
    report_id uuid;
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    if target is null or target = caller then return jsonb_build_object('error', 'social_self_denied'); end if;
    if clean_reason is null or clean_reason not in ('abuse', 'cheating', 'name', 'spam', 'other') then
        return jsonb_build_object('error', 'social_report_reason_invalid');
    end if;
    if clean_details is not null and (char_length(clean_details) > 300 or clean_details ~ '[[:cntrl:]]') then
        return jsonb_build_object('error', 'social_report_details_invalid');
    end if;
    perform p.id from public.profiles p where p.id in (caller, target) order by p.id for update;
    if not exists (select 1 from public.profiles p where p.id = target) then
        return jsonb_build_object('error', 'social_user_not_found');
    end if;
    checked_at := clock_timestamp();
    day_start := date_trunc('day', checked_at at time zone 'Asia/Baku') at time zone 'Asia/Baku';
    if exists (select 1 from public.player_reports r
                where r.reporter = caller and r.target = report_player.target
                  and r.created_at >= day_start and r.created_at < day_start + interval '1 day') then
        return jsonb_build_object('error', 'social_report_duplicate');
    end if;
    if (select count(*) from public.player_reports r
         where r.reporter = caller
           and r.created_at >= day_start and r.created_at < day_start + interval '1 day') >= 10 then
        return jsonb_build_object('error', 'social_report_limit');
    end if;
    insert into public.player_reports(reporter, target, reason, details, created_at)
    values (caller, report_player.target, clean_reason, clean_details, checked_at)
    returning id into report_id;
    return jsonb_build_object('id', report_id, 'reported', true);
end $$;

create function public.block_player(target uuid) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.block_player($1); $$;
create function public.unblock_player(target uuid) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.unblock_player($1); $$;
create function public.list_blocked_players() returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.list_blocked_players(); $$;
create function public.report_player(target uuid, reason text, details text default null) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.report_player($1, $2, $3); $$;

-- Enforce blocking in existing social RPCs (latest bodies copied verbatim + block check) -----------

-- Latest body: 20261105120000_social_friends.sql
create or replace function dominonline_private.send_friend_request(target_display_name text) returns jsonb
language plpgsql security definer set search_path='' as $$
declare
 caller uuid:=dominonline_private.social_caller();
 clean_name text:=btrim(target_display_name);
 targets uuid[];
 target uuid;
 relation public.friendships;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 if clean_name is null or char_length(clean_name) not between 1 and 64 or clean_name ~ '[[:cntrl:]]' then
  return jsonb_build_object('error','social_name_invalid');
 end if;
 -- Display names are not unique. Exact case-sensitive matches only; never pick
 -- an arbitrary account when several profiles share the requested name.
 select array_agg(p.id) into targets from public.profiles p join auth.users u on u.id=p.id
 where p.display_name collate "C"=clean_name collate "C" and not coalesce(u.is_anonymous,false);
 if coalesce(cardinality(targets),0)=0 then return jsonb_build_object('error','social_user_not_found'); end if;
 if cardinality(targets)<>1 then return jsonb_build_object('error','social_name_ambiguous'); end if;
 target:=targets[1];
 if target=caller then return jsonb_build_object('error','social_self_denied'); end if;
 -- Every social relationship mutation takes both profile locks in UUID order.
 -- Counts and inserts/accepts are serialized even for different friend pairs.
 perform p.id from public.profiles p where p.id in(caller,target) order by p.id for update;
 if not exists(select 1 from public.profiles p where p.id=caller)
 or not exists(select 1 from public.profiles p where p.id=target) then
  return jsonb_build_object('error','social_user_not_found');
 end if;
 if exists(select 1 from public.player_blocks pb where pb.blocker=target and pb.blocked=caller) then
  return jsonb_build_object('error','social_user_not_found');
 end if;
 if exists(select 1 from public.player_blocks pb where pb.blocker=caller and pb.blocked=target) then
  return jsonb_build_object('error','social_blocked');
 end if;
 select * into relation from public.friendships f
 where least(f.requester,f.addressee)=least(caller,target)
 and greatest(f.requester,f.addressee)=greatest(caller,target);
 if relation.id is null then
  if dominonline_private.social_friend_count(caller)>=200 or dominonline_private.social_friend_count(target)>=200 then
   return jsonb_build_object('error','social_friend_limit');
  end if;
  if (select count(*) from public.friendships f where f.requester=caller and f.status='pending')>=20 then
   return jsonb_build_object('error','social_pending_limit');
  end if;
  insert into public.friendships(requester,addressee) values(caller,target) returning * into relation;
 end if;
 return jsonb_build_object('id',relation.id,'friend_id',target,'status',relation.status,'direction',
  case when relation.status='accepted' then 'accepted' when relation.requester=caller then 'outgoing' else 'incoming' end);
end $$;

-- Latest body: 20261129140000_invite_push_night_and_id_limit.sql
create or replace function dominonline_private.send_friend_request_by_number(target_player_number bigint) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    target uuid;
    relation public.friendships;
    checked_at timestamptz := clock_timestamp();
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    if target_player_number is null or target_player_number not between 10000000 and 99999999 then
        return jsonb_build_object('error', 'social_number_invalid');
    end if;
    -- No profile lock here: taking the caller's lock before the ordered pair lock below could
    -- deadlock two players adding each other. Parallel calls can overshoot the budget by a few.
    delete from dominonline_private.friend_number_lookups l
     where l.sender_id = caller and l.looked_up_at <= checked_at - interval '1 hour';
    if (select count(*) from dominonline_private.friend_number_lookups l where l.sender_id = caller) >= 30 then
        return jsonb_build_object('error', 'social_lookup_limit');
    end if;
    insert into dominonline_private.friend_number_lookups(sender_id, looked_up_at) values (caller, checked_at);
    select p.id into target from public.profiles p join auth.users u on u.id = p.id
     where p.player_number = target_player_number and not coalesce(u.is_anonymous, false);
    if target is null then return jsonb_build_object('error', 'social_user_not_found'); end if;
    if target = caller then return jsonb_build_object('error', 'social_self_denied'); end if;
    -- Same locking, limits and result shape as send_friend_request (20261105120000_social_friends.sql).
    perform p.id from public.profiles p where p.id in (caller, target) order by p.id for update;
    if not exists (select 1 from public.profiles p where p.id = target) then
        return jsonb_build_object('error', 'social_user_not_found');
    end if;
    if exists (select 1 from public.player_blocks pb where pb.blocker = target and pb.blocked = caller) then
        return jsonb_build_object('error', 'social_user_not_found');
    end if;
    if exists (select 1 from public.player_blocks pb where pb.blocker = caller and pb.blocked = target) then
        return jsonb_build_object('error', 'social_blocked');
    end if;
    select * into relation from public.friendships f
     where least(f.requester, f.addressee) = least(caller, target)
       and greatest(f.requester, f.addressee) = greatest(caller, target);
    if relation.id is null then
        if dominonline_private.social_friend_count(caller) >= 200 or dominonline_private.social_friend_count(target) >= 200 then
            return jsonb_build_object('error', 'social_friend_limit');
        end if;
        if (select count(*) from public.friendships f where f.requester = caller and f.status = 'pending') >= 20 then
            return jsonb_build_object('error', 'social_pending_limit');
        end if;
        insert into public.friendships(requester, addressee) values (caller, target) returning * into relation;
    end if;
    return jsonb_build_object('id', relation.id, 'friend_id', target, 'status', relation.status, 'direction',
        case when relation.status = 'accepted' then 'accepted' when relation.requester = caller then 'outgoing' else 'incoming' end);
end $$;

-- Latest body: 20261105120000_social_friends.sql
create or replace function dominonline_private.send_room_invite(friend_id uuid,room_code text) returns jsonb
language plpgsql security definer set search_path='' as $$
declare
 caller uuid:=dominonline_private.social_caller();
 clean_code text:=upper(btrim(room_code));
 room dominonline_private.friend_rooms;
 invitation public.room_invites;
 checked_at timestamptz;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 if friend_id is null or friend_id=caller then return jsonb_build_object('error','social_self_denied'); end if;
 if clean_code is null or clean_code !~ '^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{6}$' then
  return jsonb_build_object('error','friend_room_code_invalid');
 end if;
 perform p.id from public.profiles p where p.id in(caller,friend_id) order by p.id for update;
 if dominonline_private.is_blocked_between(caller,friend_id) then
  return jsonb_build_object('error','social_blocked');
 end if;
 if not exists(select 1 from public.friendships f where f.status='accepted'
  and least(f.requester,f.addressee)=least(caller,friend_id) and greatest(f.requester,f.addressee)=greatest(caller,friend_id)) then
  return jsonb_build_object('error','social_friend_required');
 end if;
 select * into room from dominonline_private.friend_rooms r where r.code=clean_code for update;
 checked_at:=clock_timestamp();
 if room.id is null or room.owner_id<>caller then return jsonb_build_object('error','social_room_owner_required'); end if;
 if room.expires_at<=checked_at or room.status='starting' then return jsonb_build_object('error','friend_room_unavailable'); end if;
 if room.status='playing' then return jsonb_build_object('error','friend_room_playing'); end if;
 if room.player_count>=4 then return jsonb_build_object('error','friend_room_full'); end if;
 delete from public.room_invites i where i.from_user=caller and i.expires_at<=checked_at;
 delete from dominonline_private.social_invite_sends s where s.sender_id=caller and s.sent_at<=checked_at-interval '1 hour';
 if (select count(*) from dominonline_private.social_invite_sends s where s.sender_id=caller)>=30 then
  return jsonb_build_object('error','social_invite_limit');
 end if;
 insert into dominonline_private.social_invite_sends(sender_id,sent_at) values(caller,checked_at);
 insert into public.room_invites(from_user,to_user,room_id,room_code,created_at,expires_at)
 values(caller,friend_id,room.id,room.code,checked_at,checked_at+interval '10 minutes') returning * into invitation;
 return jsonb_build_object('id',invitation.id,'expires_at',invitation.expires_at);
end $$;

-- Latest body: 20261129120000_fvb_friend_invites.sql
create or replace function dominonline_private.send_match_invite(friend_id uuid, match_id text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    clean_match text := lower(btrim(match_id));
    invitation public.room_invites;
    checked_at timestamptz;
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    if friend_id is null or friend_id = caller then return jsonb_build_object('error', 'social_self_denied'); end if;
    if clean_match is null or clean_match !~ '^[0-9a-f]{32}$' then
        return jsonb_build_object('error', 'social_match_invalid');
    end if;
    perform p.id from public.profiles p where p.id in (caller, friend_id) order by p.id for update;
    if dominonline_private.is_blocked_between(caller, friend_id) then
        return jsonb_build_object('error', 'social_blocked');
    end if;
    if not exists (select 1 from public.friendships f where f.status = 'accepted'
        and least(f.requester, f.addressee) = least(caller, friend_id)
        and greatest(f.requester, f.addressee) = greatest(caller, friend_id)) then
        return jsonb_build_object('error', 'social_friend_required');
    end if;
    checked_at := clock_timestamp();
    -- Re-inviting to the same live match is idempotent: no second push, no budget spent,
    -- and the friend's banner keeps a valid invite id.
    select * into invitation from public.room_invites i
     where i.from_user = caller and i.to_user = friend_id and i.match_id = clean_match
       and i.accepted_at is null and i.expires_at > checked_at;
    if invitation.id is not null then
        return jsonb_build_object('id', invitation.id, 'expires_at', invitation.expires_at, 'duplicate', true);
    end if;
    delete from public.room_invites i where i.from_user = caller and i.expires_at <= checked_at;
    delete from dominonline_private.social_invite_sends s where s.sender_id = caller and s.sent_at <= checked_at - interval '1 hour';
    if (select count(*) from dominonline_private.social_invite_sends s where s.sender_id = caller) >= 30 then
        return jsonb_build_object('error', 'social_invite_limit');
    end if;
    -- One live match invite per sender and recipient: a newer room replaces the older one.
    delete from public.room_invites i
     where i.from_user = caller and i.to_user = friend_id and i.match_id is not null and i.accepted_at is null;
    insert into dominonline_private.social_invite_sends(sender_id, sent_at) values (caller, checked_at);
    insert into public.room_invites(from_user, to_user, match_id, created_at, expires_at)
    values (caller, friend_id, clean_match, checked_at, checked_at + interval '10 minutes')
    returning * into invitation;
    return jsonb_build_object('id', invitation.id, 'expires_at', invitation.expires_at);
end $$;

-- Latest body: 20261105130000_social_table_gifts.sql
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
 select p.coins into balance from public.profiles p where p.id=caller;
 if balance is null or balance<price then return jsonb_build_object('error','social_insufficient_coins'); end if;
 select c.transaction_id,c.coin_balance into debit_id,balance
 from dominonline_private.apply_coins(caller,-price,'purchase','table_gift:'||receipt_id::text) c;
 insert into dominonline_private.social_table_gifts(id,match_id,from_user,to_user,item_key,coin_cost,coin_balance,coin_transaction_id,idempotency_key,request_fingerprint,created_at)
 values(receipt_id,p_match_id,caller,p_to_user,p_item_key,price,balance,debit_id,p_idempotency_key,
  extensions.digest(p_match_id::text||'|'||p_to_user::text||'|'||p_item_key,'sha256'),checked_at);
 return dominonline_private.social_table_gift_receipt(receipt_id,false,p_to_user);
end $$;

-- Latest body: 20261129120000_fvb_friend_invites.sql (adds server_now + expires_in_seconds for I6 clock skew + block filter)
create or replace function dominonline_private.list_my_invites(include_match_invites boolean default false) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    checked_at timestamptz := clock_timestamp();
    result jsonb;
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    select coalesce(jsonb_agg(q.summary order by q.created_at desc, q.id), '[]'::jsonb) into result from (
        select i.id, i.created_at,
               jsonb_build_object('id', i.id, 'kind', 'room', 'from_user', i.from_user,
                   'from_display_name', p.display_name, 'room_code', i.room_code, 'expires_at', i.expires_at,
                   'expires_in_seconds', greatest(1, ceil(extract(epoch from i.expires_at - checked_at))::integer)) summary
          from public.room_invites i
          join public.profiles p on p.id = i.from_user
          join dominonline_private.friend_rooms r on r.id = i.room_id and r.owner_id = i.from_user and r.code = i.room_code
         where i.to_user = caller and i.match_id is null and i.accepted_at is null and i.expires_at > checked_at
           and r.expires_at > checked_at and r.status = 'open' and r.player_count < 4
           and not dominonline_private.is_blocked_between(caller, i.from_user)
           and exists (select 1 from public.friendships f where f.status = 'accepted'
               and least(f.requester, f.addressee) = least(caller, i.from_user)
               and greatest(f.requester, f.addressee) = greatest(caller, i.from_user))
        union all
        select i.id, i.created_at,
               jsonb_build_object('id', i.id, 'kind', 'friends_vs_bots', 'from_user', i.from_user,
                   'from_display_name', p.display_name, 'expires_at', i.expires_at,
                   'expires_in_seconds', greatest(1, ceil(extract(epoch from i.expires_at - checked_at))::integer)) summary
          from public.room_invites i
          join public.profiles p on p.id = i.from_user
         where include_match_invites is true and i.to_user = caller and i.match_id is not null and i.accepted_at is null and i.expires_at > checked_at
           and not dominonline_private.is_blocked_between(caller, i.from_user)
           and exists (select 1 from public.friendships f where f.status = 'accepted'
               and least(f.requester, f.addressee) = least(caller, i.from_user)
               and greatest(f.requester, f.addressee) = greatest(caller, i.from_user))
        order by 2 desc, 1 limit 50
    ) q;
    return jsonb_build_object('invites', result, 'server_now', checked_at);
end $$;

-- Grants -------------------------------------------------------------------------------------------
revoke all on function
    dominonline_private.is_blocked_between(uuid, uuid),
    dominonline_private.block_player(uuid), public.block_player(uuid),
    dominonline_private.unblock_player(uuid), public.unblock_player(uuid),
    dominonline_private.list_blocked_players(), public.list_blocked_players(),
    dominonline_private.report_player(uuid, text, text), public.report_player(uuid, text, text)
    from public, anon, authenticated, service_role;

grant execute on function
    dominonline_private.block_player(uuid), public.block_player(uuid),
    dominonline_private.unblock_player(uuid), public.unblock_player(uuid),
    dominonline_private.list_blocked_players(), public.list_blocked_players(),
    dominonline_private.report_player(uuid, text, text), public.report_player(uuid, text, text)
    to authenticated;

comment on table public.player_blocks is 'Self-only read; players see only who they blocked. Blocking in either direction stops friend requests, invites, and table gifts.';
comment on table public.player_reports is 'Moderation reports; no client read access. Limited to 10 reports/day per reporter and 1 per target/day.';
notify pgrst, 'reload schema';
commit;
