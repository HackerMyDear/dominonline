-- Audit 2026-11-29 (Gemini Neon gap audit, verified by Claude):
-- 1. Friend invites are answered on the spot, so Baku quiet hours (23:00-09:00) must not hold
--    them back; quiet hours stay for automated pushes (daily reminder, tournament start).
-- 2. Adding friends by 8-digit player ID gets a per-player attempt budget (misses count too),
--    so the number space cannot be walked to find players or spam requests.
begin;

-- 1a. Enqueue: quiet hours no longer apply to friend_invite (its 5/hour cap still does).
create or replace function dominonline_private.enqueue_push(p_user uuid, p_kind text, p_title text, p_body text,
    p_target text, p_dedupe text, p_expires_at timestamptz, p_extra jsonb default '{}'::jsonb,
    p_now timestamptz default clock_timestamp())
returns text language plpgsql security definer set search_path = '' as $$
declare
    prefs public.push_prefs;
    allowed boolean;
    baku_local timestamp := p_now at time zone 'Asia/Baku';
    day_start timestamptz := (baku_local::date)::timestamp at time zone 'Asia/Baku';
    blocked text;
    notice uuid;
begin
    if p_user is null or p_kind is null or p_expires_at is null or p_now >= p_expires_at then return 'expired'; end if;
    select * into prefs from public.push_prefs p where p.user_id = p_user;
    allowed := case p_kind when 'friend_invite' then coalesce(prefs.friends, true)
                           when 'tournament_start' then coalesce(prefs.tournaments, true)
                           when 'daily_reminder' then coalesce(prefs.daily, true) end;
    if not coalesce(allowed, false) then return 'pref_off'; end if;
    if not exists (select 1 from public.push_devices d where d.user_id = p_user) then return 'no_device'; end if;
    -- One player's notices are decided one at a time.
    perform 1 from public.profiles p where p.id = p_user for update;
    if exists (select 1 from dominonline_private.push_notices n where n.user_id = p_user and n.dedupe_key = p_dedupe) then
        return 'duplicate';
    end if;
    if p_kind = 'friend_invite' then
        if (select count(*) from dominonline_private.push_notices n where n.user_id = p_user and n.status = 'queued'
            and n.kind = 'friend_invite' and n.created_at > p_now - interval '1 hour') >= 5 then
            blocked := 'hourly_limit';
        end if;
    elsif extract(hour from baku_local) >= 23 or extract(hour from baku_local) < 9 then
        blocked := 'quiet_hours';
    elsif (select count(*) from dominonline_private.push_notices n where n.user_id = p_user and n.status = 'queued'
           and n.kind <> 'friend_invite' and n.created_at >= day_start) >= 2 then
        blocked := 'daily_limit';
    end if;
    insert into dominonline_private.push_notices(user_id, kind, dedupe_key, status, reason, created_at)
    values (p_user, p_kind, p_dedupe, case when blocked is null then 'queued' else 'suppressed' end, blocked, p_now)
    returning id into notice;
    if blocked is not null then return blocked; end if;
    insert into dominonline_private.push_outbox(notice_id, user_id, token, platform, kind, title, body, data, created_at, expires_at)
    select notice, p_user, d.token, d.platform, p_kind, p_title, p_body,
           jsonb_build_object('kind', p_kind, 'target', p_target) || coalesce(p_extra, '{}'::jsonb), p_now, p_expires_at
    from public.push_devices d where d.user_id = p_user;
    return 'queued';
end;
$$;

-- 1b. Delivery: at night only friend invites are handed to the Worker.
create or replace function dominonline_private.claim_push_batch_at(p_limit integer, p_now timestamptz)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    now_at timestamptz := coalesce(p_now, clock_timestamp());
    baku_hour double precision := extract(hour from now_at at time zone 'Asia/Baku');
    quiet boolean := baku_hour >= 23 or baku_hour < 9;
    claimed jsonb;
begin
    update dominonline_private.push_outbox o set status = 'expired', completed_at = now_at
    where o.status in ('pending', 'claimed') and o.expires_at <= now_at;
    -- A lease nobody completed within 5 minutes is claimable again.
    update dominonline_private.push_outbox o set status = case when o.attempts >= 5 then 'failed' else 'pending' end,
        completed_at = case when o.attempts >= 5 then now_at end, last_result = 'lease_expired'
    where o.status = 'claimed' and o.claimed_at < now_at - interval '5 minutes';
    -- Rows whose device was unregistered since enqueue are dropped.
    update dominonline_private.push_outbox o set status = 'failed', completed_at = now_at, last_result = 'device_gone'
    where o.status = 'pending'
      and not exists (select 1 from public.push_devices d where d.token = o.token and d.user_id = o.user_id);
    with picked as (
        select o.id from dominonline_private.push_outbox o
        where o.status = 'pending' and (not quiet or o.kind = 'friend_invite')
        order by o.created_at, o.id
        limit least(greatest(coalesce(p_limit, 100), 1), 500)
        for update skip locked
    ), leased as (
        update dominonline_private.push_outbox o set status = 'claimed', claimed_at = now_at, attempts = o.attempts + 1
        from picked where o.id = picked.id
        returning o.*
    )
    select coalesce(jsonb_agg(jsonb_build_object('id', l.id, 'token', l.token, 'platform', l.platform, 'kind', l.kind,
        'title', l.title, 'body', l.body, 'data', l.data) order by l.created_at, l.id), '[]'::jsonb)
    into claimed from leased l;
    return claimed;
end;
$$;

-- 2. Player-ID attempt budget: 30 lookups per player per hour, hits and misses alike.
create table dominonline_private.friend_number_lookups (
    id uuid primary key default gen_random_uuid(),
    sender_id uuid not null references auth.users(id) on delete cascade,
    looked_up_at timestamptz not null default clock_timestamp()
);
create index friend_number_lookups_sender_time on dominonline_private.friend_number_lookups(sender_id, looked_up_at);
alter table dominonline_private.friend_number_lookups enable row level security;
revoke all on dominonline_private.friend_number_lookups from public, anon, authenticated, service_role;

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

-- 3. The friends-vs-bots push carries the invite id, not the match id: the match id is the join
--    capability and is handed out only by accept_room_invite (see 20261129120000).
create or replace function dominonline_private.push_on_room_invite() returns trigger
language plpgsql security definer set search_path = '' as $$
declare
    sender text;
begin
    select coalesce(nullif(p.display_name, ''), p.username) into sender from public.profiles p where p.id = new.from_user;
    -- A push problem must never block the invite itself.
    begin
        if new.match_id is not null then
            perform dominonline_private.enqueue_push(new.to_user, 'friend_invite', 'Botlara qarşı birgə oyun',
                left(coalesce(sender, 'Dostun') || ' səni botlara qarşı birgə oyuna çağırır.', 300),
                'match_invite:' || new.id, 'invite:' || new.id, new.expires_at, jsonb_build_object('invite_id', new.id));
        else
            perform dominonline_private.enqueue_push(new.to_user, 'friend_invite', 'Masaya dəvət',
                left(coalesce(sender, 'Dostun') || ' səni masaya dəvət edir.', 300),
                'room:' || new.room_code, 'invite:' || new.id, new.expires_at, jsonb_build_object('invite_id', new.id));
        end if;
    exception when others then
        raise warning 'push_on_room_invite: %', sqlerrm;
    end;
    return new;
end;
$$;

notify pgrst, 'reload schema';
commit;
