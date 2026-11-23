-- Wave 6 / S-K4 (M1, M3) + S-GUEST (M4):
--   * M1: public.get_player_access(p_user uuid) (service_role only) -> {banned, banned_until, anonymous, exists}
--   * M3: Ban enforcement across social_caller, daily_caller, friend_room_caller, match reward, gift, shop, tournament & rating RPCs.
--   * M4: Anonymous (guest) sessions are accepted by friend-room RPCs and rejected/unpaid by all reward/economy/social RPCs.
begin;

-- Shared private identity-status helpers (only callable by postgres-owned security definer bodies).
create or replace function dominonline_private.is_user_banned(p_user uuid)
returns boolean language sql stable security definer set search_path = '' as $$
    select p_user is not null and (
        exists (select 1 from dominonline_private.player_bans b where b.user_id = p_user and b.banned_until > now())
        or exists (select 1 from auth.users u where u.id = p_user and u.banned_until > now())
    );
$$;

create or replace function dominonline_private.is_user_anonymous(p_user uuid)
returns boolean language sql stable security definer set search_path = '' as $$
    select p_user is not null and exists (
        select 1 from auth.users u where u.id = p_user and coalesce(u.is_anonymous, false)
    );
$$;

create or replace function dominonline_private.is_caller_anonymous()
returns boolean language sql stable security definer set search_path = '' as $$
    select coalesce(auth.jwt() ->> 'is_anonymous', 'false') = 'true'
        or dominonline_private.is_user_anonymous(auth.uid());
$$;

-- M1: Worker admission access check (service_role only).
create or replace function dominonline_private.get_player_access(p_user uuid)
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    u_exists boolean := false;
    u_anon boolean := false;
    u_auth_ban timestamptz;
    u_admin_ban timestamptz;
    effective_ban timestamptz;
begin
    if p_user is null then
        return jsonb_build_object('banned', false, 'banned_until', null, 'anonymous', false, 'exists', false);
    end if;
    select true, coalesce(u.is_anonymous, false), case when u.banned_until > now() then u.banned_until end
      into u_exists, u_anon, u_auth_ban
    from auth.users u where u.id = p_user;
    if not coalesce(u_exists, false) then
        return jsonb_build_object('banned', false, 'banned_until', null, 'anonymous', false, 'exists', false);
    end if;
    select case when b.banned_until > now() then b.banned_until end
      into u_admin_ban
    from dominonline_private.player_bans b where b.user_id = p_user;
    effective_ban := greatest(u_auth_ban, u_admin_ban);
    return jsonb_build_object(
        'banned', effective_ban is not null,
        'banned_until', effective_ban,
        'anonymous', u_anon,
        'exists', true
    );
end;
$$;

create or replace function public.get_player_access(p_user uuid)
returns jsonb language sql stable security invoker set search_path = '' as $$
    select dominonline_private.get_player_access(p_user);
$$;

-- Caller helpers (M3 + M4) ------------------------------------------------------------------------

-- Social RPCs: registered, non-anonymous, non-banned players only.
create or replace function dominonline_private.social_caller() returns uuid
language sql stable security definer set search_path = '' as $$
    select p.id
    from public.profiles p
    join auth.users u on u.id = p.id
    where p.id = auth.uid()
      and not coalesce(u.is_anonymous, false)
      and coalesce(auth.jwt() ->> 'is_anonymous', 'false') <> 'true'
      and not dominonline_private.is_user_banned(p.id);
$$;

-- Daily / achievement / offline / ad / push RPCs: registered, non-anonymous, non-banned players only.
create or replace function dominonline_private.daily_caller() returns uuid
language sql stable security definer set search_path = '' as $$
    select p.id
    from public.profiles p
    join auth.users u on u.id = p.id
    where p.id = auth.uid()
      and not coalesce(u.is_anonymous, false)
      and coalesce(auth.jwt() ->> 'is_anonymous', 'false') <> 'true'
      and not dominonline_private.is_user_banned(p.id);
$$;

-- Friend-room RPCs: accepts anonymous guests (M4), rejects banned players (M3).
create or replace function dominonline_private.friend_room_caller() returns uuid
language sql stable security definer set search_path = '' as $$
    select u.id
    from auth.users u
    where u.id = auth.uid()
      and not dominonline_private.is_user_banned(u.id);
$$;

-- Friend-room RPCs (redefined to use friend_room_caller) ------------------------------------------

create or replace function public.create_friend_room(
    p_name text, p_password text, p_host text, p_port integer,
    p_encryption_reference text, p_encryption_key text
) returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.friend_room_caller();
    room dominonline_private.friend_rooms;
    room_name text := btrim(p_name);
    room_host text := lower(btrim(p_host));
    room_code text;
    random_code bytea;
    alphabet constant text := 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
    label text;
    i integer;
    retry integer;
begin
    if caller is null then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if room_name is null or char_length(room_name) not between 1 and 40
       or room_name ~ '[[:cntrl:]]' then
        return jsonb_build_object('error', 'friend_room_name_invalid');
    end if;
    if p_password is null or char_length(p_password) not between 4 and 32 or octet_length(p_password) > 72
       or p_password ~ '[[:cntrl:]]' then
        return jsonb_build_object('error', 'friend_room_password_invalid');
    end if;
    if room_host is null or char_length(room_host) not between 1 and 253
       or room_host !~ '^[a-z0-9]([a-z0-9.-]*[a-z0-9])?$'
       or p_port is null or p_port not between 1024 and 65535 then
        return jsonb_build_object('error', 'friend_room_address_invalid');
    end if;
    foreach label in array string_to_array(room_host, '.') loop
        if char_length(label) not between 1 and 63 or label !~ '^[a-z0-9]([a-z0-9-]*[a-z0-9])?$' then
            return jsonb_build_object('error', 'friend_room_address_invalid');
        end if;
    end loop;
    if p_encryption_reference is null or p_encryption_reference !~ '^[a-f0-9]{32}$'
       or p_encryption_key is null or p_encryption_key !~ '^[a-f0-9]{64}$' then
        return jsonb_build_object('error', 'friend_room_transport_invalid');
    end if;

    perform pg_advisory_xact_lock(hashtextextended(caller::text, 713));
    if exists(select 1 from dominonline_private.friend_rooms r
              where r.owner_id = caller and r.expires_at > clock_timestamp()) then
        return jsonb_build_object('error', 'friend_room_already_hosting');
    end if;
    delete from dominonline_private.friend_rooms r where r.owner_id = caller and r.expires_at <= clock_timestamp();
    for retry in 1..8 loop
        random_code := extensions.gen_random_bytes(6);
        room_code := '';
        for i in 0..5 loop
            room_code := room_code || substr(alphabet, (get_byte(random_code, i) % 32) + 1, 1);
        end loop;
        begin
            insert into dominonline_private.friend_rooms
                (owner_id, name, code, password_hash, host, port, encryption_reference, encryption_key)
            values (caller, room_name, room_code, extensions.crypt(p_password, extensions.gen_salt('bf', 10)),
                    room_host, p_port, p_encryption_reference, decode(p_encryption_key, 'hex'))
            returning * into room;
            return jsonb_build_object('id', room.id, 'name', room.name, 'code', room.code, 'expires_at', room.expires_at);
        exception when unique_violation then
            if exists(select 1 from dominonline_private.friend_rooms r where r.owner_id = caller) then
                return jsonb_build_object('error', 'friend_room_already_hosting');
            end if;
        end;
    end loop;
    return jsonb_build_object('error', 'friend_room_create_failed');
end;
$$;

create or replace function public.list_friend_rooms(p_search text default '')
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.friend_room_caller();
    search_text text := btrim(coalesce(p_search, ''));
    summaries jsonb;
begin
    if caller is null then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if char_length(search_text) > 64 or search_text ~ '[[:cntrl:]]' then
        return jsonb_build_object('error', 'friend_room_search_invalid');
    end if;
    delete from dominonline_private.friend_rooms r where r.expires_at <= clock_timestamp();
    select coalesce(jsonb_agg(s.summary order by s.created_at desc, s.id), '[]'::jsonb)
      into summaries
      from (
          select r.id, r.created_at,
                 jsonb_build_object('id', r.id, 'name', r.name, 'code', r.code,
                    'host_display_name', coalesce(nullif(p.display_name, ''), p.username, 'Host'),
                    'player_count', r.player_count, 'status', r.status,
                    'expires_at', r.expires_at) as summary
            from dominonline_private.friend_rooms r
            left join public.profiles p on p.id = r.owner_id
           where r.expires_at > clock_timestamp() and r.status in ('open', 'playing')
             and (search_text = '' or strpos(lower(r.name), lower(search_text)) > 0
                  or strpos(lower(r.code), lower(search_text)) > 0)
           order by r.created_at desc, r.id
           limit 50
      ) s;
    return jsonb_build_object('rooms', summaries);
end;
$$;

create or replace function public.join_friend_room(p_code text, p_password text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.friend_room_caller();
    room dominonline_private.friend_rooms;
    attempt dominonline_private.friend_room_join_attempts;
    room_code text := upper(btrim(p_code));
    checked_at timestamptz := clock_timestamp();
begin
    if caller is null then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if room_code is null or room_code !~ '^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{6}$' then
        return jsonb_build_object('error', 'friend_room_code_invalid');
    end if;
    if p_password is null or char_length(p_password) not between 4 and 32 or octet_length(p_password) > 72
       or p_password ~ '[[:cntrl:]]' then
        return jsonb_build_object('error', 'friend_room_password_invalid');
    end if;
    select * into room from dominonline_private.friend_rooms r where r.code = room_code for update;
    checked_at := clock_timestamp();
    if room.id is null or room.expires_at <= checked_at then
        return jsonb_build_object('error', 'friend_room_unavailable');
    end if;
    if room.status = 'starting' then
        return jsonb_build_object('error', 'friend_room_unavailable');
    end if;
    if room.status = 'playing' then
        return jsonb_build_object('error', 'friend_room_playing');
    end if;
    if room.player_count >= 4 then
        return jsonb_build_object('error', 'friend_room_full');
    end if;
    insert into dominonline_private.friend_room_join_attempts(room_id, user_id)
        values(room.id, caller) on conflict do nothing;
    select * into attempt from dominonline_private.friend_room_join_attempts a
        where a.room_id = room.id and a.user_id = caller for update;
    if attempt.blocked_until > checked_at then
        return jsonb_build_object('error', 'friend_room_rate_limited', 'retry_after_seconds',
                                 greatest(1, ceil(extract(epoch from attempt.blocked_until - checked_at))::integer));
    end if;
    if attempt.window_started_at <= checked_at - interval '60 seconds' then
        update dominonline_private.friend_room_join_attempts a
           set failures = 0, window_started_at = checked_at, blocked_until = null
         where a.room_id = room.id and a.user_id = caller returning * into attempt;
    end if;
    if extensions.crypt(p_password, room.password_hash) is distinct from room.password_hash then
        update dominonline_private.friend_room_join_attempts a
           set failures = least(5, a.failures + 1),
               blocked_until = case when a.failures >= 4 then checked_at + interval '60 seconds' else null end
         where a.room_id = room.id and a.user_id = caller;
        return jsonb_build_object('error', 'friend_room_wrong_password');
    end if;
    delete from dominonline_private.friend_room_join_attempts a where a.room_id = room.id and a.user_id = caller;
    return jsonb_build_object('id', room.id, 'name', room.name, 'code', room.code,
        'host', room.host, 'port', room.port, 'encryption_reference', room.encryption_reference,
        'encryption_key', encode(room.encryption_key, 'hex'), 'expires_at', room.expires_at);
end;
$$;

create or replace function public.update_friend_room(p_room_id uuid, p_player_count integer, p_status text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.friend_room_caller();
    room dominonline_private.friend_rooms;
begin
    if caller is null then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if p_room_id is null or p_player_count is null or p_player_count not between 1 and 4
       or p_status is null or p_status not in ('open', 'playing') then
        return jsonb_build_object('error', 'friend_room_update_invalid');
    end if;
    select * into room from dominonline_private.friend_rooms r
        where r.id = p_room_id and r.owner_id = caller for update;
    if room.id is null then
        return jsonb_build_object('error', 'friend_room_owner_required');
    end if;
    if room.expires_at <= clock_timestamp() then
        delete from dominonline_private.friend_rooms r where r.id = room.id;
        return jsonb_build_object('error', 'friend_room_unavailable');
    end if;
    update dominonline_private.friend_rooms r
       set player_count = p_player_count, status = p_status,
           expires_at = least(clock_timestamp() + interval '90 seconds', room.created_at + interval '8 hours')
     where r.id = room.id returning * into room;
    return jsonb_build_object('id', room.id, 'player_count', room.player_count,
                             'status', room.status, 'expires_at', room.expires_at);
end;
$$;

create or replace function public.close_friend_room(p_room_id uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare caller uuid := dominonline_private.friend_room_caller();
begin
    if caller is null then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if p_room_id is null then
        return jsonb_build_object('error', 'friend_room_owner_required');
    end if;
    delete from dominonline_private.friend_rooms r where r.id = p_room_id and r.owner_id = caller;
    if not found and exists(select 1 from dominonline_private.friend_rooms r where r.id = p_room_id) then
        return jsonb_build_object('error', 'friend_room_owner_required');
    end if;
    return jsonb_build_object('id', p_room_id, 'closed', true);
end;
$$;

-- Match rewards: never register events for anonymous users; reject banned/anonymous on claim/lookup.

create or replace function dominonline_private.register_match_reward(target_user uuid, completed_match uuid, match_mode text, xp_source text)
returns uuid language plpgsql security definer set search_path = '' as $$
declare event_uuid uuid; coin_source text;
begin
    if target_user is null or completed_match is null or xp_source is null then
        raise exception using errcode = '22023', message = 'Invalid verified completion';
    end if;
    coin_source := case match_mode
        when 'vs_computer' then 'vs_computer_complete'
        when 'online' then 'online_match_complete'
        when 'tournament' then 'tournament_match_complete'
        else null end;
    if coin_source is null then
        raise exception using errcode = '22023', message = 'Invalid match mode';
    end if;
    -- Anonymous (guest) accounts never receive match reward events, coins or XP (M2/M4).
    if dominonline_private.is_user_anonymous(target_user) then
        return null;
    end if;
    insert into public.match_reward_events(user_id, match_id, mode, xp_rule_source, coin_rule_source)
    values (target_user, completed_match, match_mode, xp_source, coin_source)
    on conflict (user_id, match_id) do nothing returning id into event_uuid;
    if event_uuid is null then
        select e.id into event_uuid from public.match_reward_events e
        where e.user_id = target_user and e.mode = match_mode and e.match_id = completed_match and e.xp_rule_source = xp_source;
        if event_uuid is null then raise exception using errcode = '22023', message = 'Completion source conflict'; end if;
    end if;
    return event_uuid;
end;
$$;

create or replace function dominonline_private.claim_own_match_reward(reward_event uuid, reward_choice text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
    event_row public.match_reward_events%rowtype;
    xp_rule public.xp_reward_rules%rowtype;
    coin_rule public.coin_reward_rules%rowtype;
    desired_state text;
    xp_source text;
    awarded_coins bigint;
    before_level integer;
    duplicate boolean := false;
begin
    if caller is null or dominonline_private.is_caller_anonymous() then
        raise exception using errcode = '42501', message = 'Authentication required';
    end if;
    if dominonline_private.is_user_banned(caller) then
        raise exception using errcode = '42501', message = 'player_banned';
    end if;
    if reward_event is null or reward_choice is null or reward_choice not in ('normal', 'rewarded') then
        raise exception using errcode = '22023', message = 'Invalid reward choice';
    end if;
    select e.* into event_row from public.match_reward_events e where e.id = reward_event and e.user_id = caller for update;
    if not found then raise exception using errcode = '42501', message = 'Reward event unavailable'; end if;
    desired_state := case reward_choice when 'normal' then 'normal_claimed' else 'rewarded_claimed' end;
    if event_row.reward_state <> 'pending' then
        if event_row.reward_state <> desired_state then raise exception using errcode = 'P0001', message = 'reward_outcome_conflict'; end if;
        duplicate := true;
    else
        select r.* into xp_rule from public.xp_reward_rules r where r.source = event_row.xp_rule_source for share;
        select r.* into coin_rule from public.coin_reward_rules r where r.source = event_row.coin_rule_source for share;
        if not xp_rule.enabled or not coin_rule.enabled then raise exception using errcode = 'P0001', message = 'reward_rule_disabled'; end if;
        if reward_choice = 'rewarded' then
            if not coin_rule.rewarded_enabled then raise exception using errcode = 'P0001', message = 'reward_ad_unavailable'; end if;
            perform 1 from dominonline_private.rewarded_ad_verifications v
            where v.event_id = event_row.id and v.consumed_at is null and v.expires_at > clock_timestamp() for update;
            if not found then raise exception using errcode = 'P0001', message = 'reward_ad_unverified'; end if;
            awarded_coins := coin_rule.rewarded_total_amount;
        else
            awarded_coins := coin_rule.normal_amount;
        end if;
        select p.level into before_level from public.profiles p where p.id = caller for update;
        xp_source := case event_row.mode when 'vs_computer' then 'vs_computer' when 'online' then 'online_match' else 'tournament' end;
        if xp_rule.xp_amount > 0 then perform dominonline_private.apply_xp(caller, xp_rule.xp_amount, xp_source, event_row.id::text); end if;
        perform dominonline_private.apply_coins(caller, awarded_coins, 'match_reward', event_row.id::text);
        if reward_choice = 'rewarded' then update dominonline_private.rewarded_ad_verifications set consumed_at = clock_timestamp() where event_id = event_row.id; end if;
        update public.match_reward_events e set reward_state = desired_state, claimed_at = clock_timestamp(),
            xp_gained = xp_rule.xp_amount, coins_gained = awarded_coins, level_before = before_level,
            total_xp = p.xp, coin_balance = p.coins, level_after = p.level
        from public.profiles p
        where e.id = event_row.id and p.id = caller returning e.* into event_row;
    end if;
    return jsonb_build_object('event_id', event_row.id, 'match_id', event_row.match_id, 'user_id', caller, 'reward_state', event_row.reward_state,
        'xp_gained', event_row.xp_gained, 'coins_gained', event_row.coins_gained, 'total_xp', event_row.total_xp, 'coin_balance', event_row.coin_balance,
        'level_before', event_row.level_before, 'level', event_row.level_after, 'level_up', event_row.level_after > event_row.level_before, 'duplicate', duplicate);
end;
$$;

create or replace function public.get_my_match_reward(completed_match uuid)
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare caller uuid := auth.uid(); result jsonb;
begin
    if caller is null or dominonline_private.is_caller_anonymous() then
        raise exception using errcode = '42501', message = 'Authentication required';
    end if;
    if dominonline_private.is_user_banned(caller) then
        raise exception using errcode = '42501', message = 'player_banned';
    end if;
    select jsonb_build_object('event_id', e.id, 'match_id', e.match_id, 'user_id', e.user_id, 'reward_state', e.reward_state,
        'normal_coins', c.normal_amount, 'rewarded_total_coins', c.rewarded_total_amount, 'xp_amount', x.xp_amount,
        'ad_available', false, 'enabled', x.enabled and c.enabled) into result
    from public.match_reward_events e
    join public.coin_reward_rules c on c.source = e.coin_rule_source
    join public.xp_reward_rules x on x.source = e.xp_rule_source
    where e.user_id = caller and e.match_id = completed_match;
    if result is null then raise exception using errcode = 'P0001', message = 'reward_completion_unverified'; end if;
    return result;
end;
$$;

-- Gift RPCs: reject banned and anonymous callers.

create or replace function dominonline_private.lookup_gift_recipient(exact_username text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare who uuid := auth.uid(); result jsonb;
begin
    if who is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(who)
       or not exists(select 1 from public.profiles where id = who) then
        raise exception 'gift_auth_required';
    end if;
    if exact_username is null or btrim(exact_username) !~ '^[A-Za-z0-9_]{3,20}$' then raise exception 'gift_invalid_username'; end if;
    perform dominonline_private.gift_throttle(who, 'lookup', 10);
    select jsonb_build_object('user_id', p.id, 'username', p.username, 'display_name', p.display_name, 'level', p.level)
    into result from public.profiles p where lower(p.username) = lower(btrim(exact_username));
    return case when result is null then '[]'::jsonb else jsonb_build_array(result) end;
end;
$$;

create or replace function dominonline_private.gift_cosmetic(recipient_username text, cosmetic_key text, gift_reference uuid, gift_message text default null)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    who uuid := auth.uid(); recipient uuid; sender public.profiles%rowtype; item public.cosmetic_items%rowtype;
    old public.gift_transactions%rowtype; owned public.player_inventory%rowtype;
    clean_name text := lower(btrim(recipient_username)); clean_message text := nullif(btrim(gift_message), '');
    grant_result jsonb; debit_id uuid; balance bigint; gift_id uuid := gen_random_uuid();
begin
    if who is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(who) then
        raise exception 'gift_auth_required';
    end if;
    if gift_reference is null or gift_reference = '00000000-0000-0000-0000-000000000000' then raise exception 'gift_invalid_reference'; end if;
    if clean_name is null or clean_name !~ '^[a-z0-9_]{3,20}$' then raise exception 'gift_invalid_username'; end if;
    if length(clean_message) > 80 or clean_message ~ '[[:cntrl:]<>]' then raise exception 'gift_invalid_message'; end if;
    select id into recipient from public.profiles where lower(username) = clean_name;
    select * into old from public.gift_transactions where sender_user_id = who and request_id = gift_reference;
    if old.id is not null then recipient := old.recipient_user_id; end if;
    if recipient is null then raise exception 'gift_recipient_not_found'; end if;
    perform p.id from public.profiles p where p.id in (who, recipient) order by p.id for update;
    select * into sender from public.profiles where id = who;
    if sender.id is null then raise exception 'gift_auth_required'; end if;
    select * into old from public.gift_transactions where sender_user_id = who and request_id = gift_reference;
    if old.id is not null then
        if old.recipient_username <> clean_name or old.item_key is distinct from cosmetic_key or old.message is distinct from clean_message then raise exception 'gift_reference_conflict'; end if;
        if old.status <> 'completed' then raise exception 'gift_not_completed'; end if;
        return dominonline_private.gift_receipt(old, true);
    end if;
    if who = recipient then raise exception 'gift_self_denied'; end if;
    if (select r.matches from dominonline_private.online_play_record(who) r) < 5 then
        raise exception 'gift_sender_too_new';
    end if;
    select * into item from public.cosmetic_items where item_key = cosmetic_key for share;
    if item.id is null or not item.is_active or not exists(select 1 from public.cosmetic_categories c where c.category = item.category and c.is_active) then raise exception 'gift_item_unavailable'; end if;
    if not item.is_giftable or not item.is_purchasable_with_coins or item.coin_price is null or item.is_admin_grant_only
       or (item.is_tournament_exclusive and not item.allow_tournament_coin_purchase) then raise exception 'gift_not_giftable'; end if;
    if sender.level < item.required_level then raise exception 'gift_level_required'; end if;
    select * into owned from public.player_inventory where user_id = recipient and item_id = item.id for update;
    if owned.id is not null and (owned.expires_at is null or owned.expires_at > now()) and not item.is_stackable then raise exception 'gift_already_owned'; end if;
    if owned.id is not null and item.is_stackable and (owned.quantity = 2147483647 or (item.max_owned is not null and owned.quantity >= item.max_owned)) then raise exception 'gift_quantity_limit'; end if;
    if sender.coins < item.coin_price then raise exception 'gift_insufficient_coins'; end if;
    perform dominonline_private.gift_throttle(who, 'send', 5);
    balance := sender.coins;
    if item.coin_price > 0 then
        select transaction_id, coin_balance into debit_id, balance from dominonline_private.apply_coins(who, -item.coin_price, 'purchase', 'gift:' || gift_reference::text);
    end if;
    grant_result := dominonline_private.grant_cosmetic(recipient, cosmetic_key, 'gift', gift_id::text, 1, null);
    insert into public.gift_transactions(id, sender_user_id, recipient_user_id, item_id, item_key, recipient_username,
        coin_cost, coin_balance, coin_transaction_id, inventory_id, status, request_id, message, completed_at)
    values (gift_id, who, recipient, item.id, item.item_key, clean_name, item.coin_price, balance, debit_id,
        (grant_result ->> 'inventory_id')::uuid, 'completed', gift_reference, clean_message, now()) returning * into old;
    return dominonline_private.gift_receipt(old, false);
end;
$$;

create or replace function dominonline_private.get_my_gifts(history_limit integer default 50)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare who uuid := auth.uid(); result jsonb;
begin
    if who is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(who)
       or not exists(select 1 from public.profiles where id = who) then
        raise exception 'gift_auth_required';
    end if;
    if history_limit is null or history_limit < 1 or history_limit > 50 then raise exception 'gift_invalid_limit'; end if;
    select coalesce(jsonb_agg(j order by created_at desc, id desc), '[]'::jsonb) into result from (
        select g.id, g.created_at, jsonb_build_object('gift_id', g.id, 'request_id', g.request_id,
            'sender_user_id', g.sender_user_id, 'recipient_user_id', g.recipient_user_id,
            'sender_username', s.username, 'sender_display_name', s.display_name,
            'recipient_username', r.username, 'recipient_display_name', r.display_name,
            'item_key', g.item_key, 'item_name', i.display_name, 'coin_cost', g.coin_cost, 'status', g.status,
            'message', g.message, 'created_at', g.created_at, 'is_received', g.recipient_user_id = who,
            'is_read', m.gift_id is not null) j
        from public.gift_transactions g
        join public.profiles s on s.id = g.sender_user_id
        join public.profiles r on r.id = g.recipient_user_id
        join public.cosmetic_items i on i.id = g.item_id
        left join dominonline_private.gift_read_markers m on m.gift_id = g.id
        where g.sender_user_id = who or g.recipient_user_id = who
        order by g.created_at desc, g.id desc limit history_limit
    ) rows;
    return jsonb_build_object('user_id', who, 'gifts', result, 'unread_count',
        (select count(*) from public.gift_transactions g where g.recipient_user_id = who and g.status = 'completed'
         and not exists(select 1 from dominonline_private.gift_read_markers m where m.gift_id = g.id)));
end;
$$;

create or replace function dominonline_private.mark_gift_read(gift_id uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare who uuid := auth.uid();
begin
    if who is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(who)
       or not exists(select 1 from public.gift_transactions g where g.id = gift_id and g.recipient_user_id = who) then
        raise exception 'gift_read_denied';
    end if;
    insert into dominonline_private.gift_read_markers(gift_id) values (gift_id) on conflict do nothing;
    return jsonb_build_object('gift_id', gift_id, 'is_read', true);
end;
$$;

-- Shop / cosmetics RPCs: reject banned and anonymous callers.

create or replace function dominonline_private.equip_own_cosmetic(cosmetic_key text, slot_category text default null)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare own uuid := auth.uid(); player_level integer; item public.cosmetic_items; owned public.player_inventory;
begin
    if own is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(own) then
        raise insufficient_privilege using message = 'cosmetic_auth_required';
    end if;
    select level into player_level from public.profiles where id = own for update;
    if not found then raise exception 'cosmetic_user_missing'; end if;
    select * into item from public.cosmetic_items where item_key = cosmetic_key for share;
    if not found or not item.is_active then raise exception 'cosmetic_unavailable'; end if;
    if (slot_category is not null and slot_category <> item.category) or not exists(select 1 from public.cosmetic_categories where category = item.category and is_active) then
        raise exception 'cosmetic_category_invalid';
    end if;
    select * into owned from public.player_inventory where user_id = own and item_id = item.id for share;
    if not found then raise exception 'cosmetic_not_owned'; end if;
    if owned.expires_at is not null and owned.expires_at <= now() then raise exception 'cosmetic_expired'; end if;
    if player_level < item.required_level then raise exception 'cosmetic_level_locked'; end if;
    insert into public.player_equipped_cosmetics(user_id, category, item_id) values (own, item.category, item.id)
    on conflict (user_id, category) do update set item_id = excluded.item_id, updated_at = now();
    return public.get_my_cosmetics();
end;
$$;

create or replace function dominonline_private.unequip_own_cosmetic(slot_category text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare own uuid := auth.uid();
begin
    if own is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(own) then
        raise insufficient_privilege using message = 'cosmetic_auth_required';
    end if;
    perform 1 from public.profiles where id = own for update;
    if not found then raise exception 'cosmetic_user_missing'; end if;
    if not exists(select 1 from public.cosmetic_categories where category = slot_category and is_active) then
        raise exception 'cosmetic_category_invalid';
    end if;
    if slot_category = 'name_style' then return dominonline_private.equip_own_cosmetic('name_standard', 'name_style'); end if;
    delete from public.player_equipped_cosmetics where user_id = own and category = slot_category;
    return public.get_my_cosmetics();
end;
$$;

create or replace function dominonline_private.purchase_own_cosmetic(cosmetic_key text, purchase_reference uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    own uuid := auth.uid(); player_level integer; balance bigint; item public.cosmetic_items;
    previous dominonline_private.cosmetic_purchase_receipts; ledger uuid; grant_result jsonb; inventory_uuid uuid;
begin
    if own is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(own) then
        raise insufficient_privilege using message = 'cosmetic_auth_required';
    end if;
    if purchase_reference is null or purchase_reference = '00000000-0000-0000-0000-000000000000' then raise exception 'cosmetic_reference_invalid'; end if;
    select level, coins into player_level, balance from public.profiles where id = own for update;
    if not found then raise exception 'cosmetic_user_missing'; end if;
    select * into previous from dominonline_private.cosmetic_purchase_receipts where user_id = own and request_id = purchase_reference;
    if found then
        if previous.item_key <> cosmetic_key then raise exception 'cosmetic_reference_conflict'; end if;
        return to_jsonb(previous) - 'coin_transaction_id' || jsonb_build_object('duplicate', true);
    end if;
    select * into item from public.cosmetic_items where item_key = cosmetic_key for share;
    if not found or not item.is_active or not exists(select 1 from public.cosmetic_categories where category = item.category and is_active) then
        raise exception 'cosmetic_unavailable';
    end if;
    if not item.is_purchasable_with_coins or item.coin_price is null or item.is_admin_grant_only
       or (item.is_tournament_exclusive and not item.allow_tournament_coin_purchase) then
        raise exception 'cosmetic_purchase_restricted';
    end if;
    if player_level < item.required_level then raise exception 'cosmetic_level_locked'; end if;
    if exists(select 1 from public.player_inventory v where v.user_id = own and v.item_id = item.id
              and (v.expires_at is null or v.expires_at > now())
              and (not item.is_stackable or (item.max_owned is not null and v.quantity >= item.max_owned))) then
        raise exception 'cosmetic_already_owned';
    end if;
    if balance < item.coin_price then raise exception 'cosmetic_insufficient_coins'; end if;
    if item.coin_price > 0 then
        select transaction_id, coin_balance into ledger, balance from dominonline_private.apply_coins(own, -item.coin_price, 'purchase', 'cosmetic:' || purchase_reference::text);
    end if;
    grant_result := dominonline_private.grant_cosmetic(own, item.item_key, 'coin_purchase', purchase_reference::text);
    inventory_uuid := (grant_result ->> 'inventory_id')::uuid;
    insert into dominonline_private.cosmetic_purchase_receipts(user_id, request_id, item_id, item_key, inventory_id, coin_transaction_id, amount_paid, coin_balance, quantity)
    select own, purchase_reference, item.id, item.item_key, inventory_uuid, ledger, item.coin_price, balance, v.quantity
    from public.player_inventory v where v.id = inventory_uuid returning * into previous;
    return to_jsonb(previous) - 'coin_transaction_id' || jsonb_build_object('duplicate', false);
end;
$$;

-- Ad SSV confirmation: defense-in-depth against anonymous users.
create or replace function public.confirm_ad_reward(p_grant uuid, p_user uuid, p_transaction text, p_ad_unit text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    g dominonline_private.ad_reward_grants;
    prior dominonline_private.ad_reward_grants;
    used integer;
    award bigint;
    paid_step integer;
    balance bigint;
begin
    if p_grant is null or p_user is null or p_transaction is null or char_length(p_transaction) not between 1 and 128
       or (p_ad_unit is not null and char_length(p_ad_unit) not between 1 and 128) then
        return jsonb_build_object('result', 'invalid');
    end if;
    if dominonline_private.is_user_anonymous(p_user) then
        return jsonb_build_object('result', 'unknown_grant');
    end if;
    perform 1 from public.profiles p where p.id = p_user for update;
    if not found then return jsonb_build_object('result', 'unknown_grant'); end if;
    select * into prior from dominonline_private.ad_reward_grants r where r.provider_transaction_id = p_transaction;
    if found then
        return jsonb_build_object('result', 'duplicate', 'grant_id', prior.id, 'status', prior.status, 'coins', coalesce(prior.coins, 0));
    end if;
    select * into g from dominonline_private.ad_reward_grants r where r.id = p_grant for update;
    if not found or g.user_id <> p_user then return jsonb_build_object('result', 'unknown_grant'); end if;
    if g.status <> 'pending' then
        return jsonb_build_object('result', 'already_resolved', 'grant_id', g.id, 'status', g.status);
    end if;
    if g.expires_at < now() then
        update dominonline_private.ad_reward_grants r
        set status = 'rejected', reject_reason = 'expired', provider_transaction_id = p_transaction, ad_unit = p_ad_unit, resolved_at = now()
        where r.id = g.id;
        return jsonb_build_object('result', 'rejected', 'grant_id', g.id, 'reason', 'expired');
    end if;
    if g.placement = 'free_coins' then
        select count(*) into used from dominonline_private.ad_reward_grants r
        where r.user_id = g.user_id and r.reward_day = g.reward_day and r.placement = 'free_coins' and r.status = 'granted';
        paid_step := used + 1;
        select l.coins into award from public.ad_reward_ladder l where l.step = paid_step;
    elsif not exists(select 1 from dominonline_private.ad_reward_grants r
                     where r.user_id = g.user_id and r.reward_day = g.reward_day and r.placement = 'daily_double' and r.status = 'granted') then
        select c.coins into award from dominonline_private.daily_reward_claims c where c.user_id = g.user_id and c.reward_day = g.reward_day;
    end if;
    if award is null then
        update dominonline_private.ad_reward_grants r
        set status = 'rejected', reject_reason = 'limit', provider_transaction_id = p_transaction, ad_unit = p_ad_unit, resolved_at = now()
        where r.id = g.id;
        return jsonb_build_object('result', 'rejected', 'grant_id', g.id, 'reason', 'limit');
    end if;
    select a.coin_balance into balance from dominonline_private.apply_coins(g.user_id, award, 'ad_reward', 'ad:' || g.id::text) a;
    update dominonline_private.ad_reward_grants r
    set status = 'granted', step = paid_step, coins = award, provider_transaction_id = p_transaction, ad_unit = p_ad_unit, resolved_at = now()
    where r.id = g.id;
    return jsonb_build_object('result', 'granted', 'grant_id', g.id, 'coins', award, 'coin_balance', balance);
end;
$$;

-- Tournament registration/withdrawal & rating: reject banned and anonymous callers.

create or replace function dominonline_private.register_for_tournament(tournament_id uuid, request_id uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare who uuid := auth.uid(); t public.tournaments; r dominonline_private.tournament_registration_receipts; p public.profiles; pid uuid; balance bigint;
begin
    if who is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(who)
       or tournament_id is null or request_id is null then
        raise exception 'tournament_auth_required';
    end if;
    if request_id = '00000000-0000-0000-0000-000000000000'::uuid then raise exception 'tournament_invalid_request'; end if;
    select * into t from public.tournaments x where x.id = tournament_id for update;
    if t.id is null then raise exception 'tournament_unavailable'; end if;
    select * into p from public.profiles where id = who for update;
    if p.id is null then raise exception 'tournament_auth_required'; end if;
    select * into r from dominonline_private.tournament_registration_receipts x where x.user_id = who and x.request_id = register_for_tournament.request_id;
    if r.participant_id is not null then
        if r.tournament_id <> t.id then raise exception 'tournament_request_conflict'; end if;
        return dominonline_private.tournament_receipt(r, true);
    end if;
    if not t.is_visible or t.status <> 'registration_open' then raise exception 'tournament_registration_closed'; end if;
    if clock_timestamp() < t.registration_start or clock_timestamp() >= t.registration_end then raise exception 'tournament_outside_window'; end if;
    if exists(select 1 from public.tournament_participants x where x.tournament_id = t.id and x.user_id = who) then raise exception 'tournament_already_registered'; end if;
    if p.level < t.minimum_level or (t.maximum_level is not null and p.level > t.maximum_level) then raise exception 'tournament_level_required'; end if;
    if (select count(*) from public.tournament_participants x where x.tournament_id = t.id and x.registration_status not in ('withdrawn', 'disqualified')) >= t.max_participants then raise exception 'tournament_full'; end if;
    if p.coins < t.entry_coin_cost then raise exception 'tournament_insufficient_coins'; end if;
    balance := p.coins;
    if t.entry_coin_cost > 0 then select coin_balance into balance from dominonline_private.apply_coins(who, -t.entry_coin_cost, 'purchase', 'tournament-entry:' || request_id::text); end if;
    insert into public.tournament_participants(tournament_id, user_id) values (t.id, who) returning id into pid;
    insert into dominonline_private.tournament_registration_receipts(user_id, request_id, tournament_id, participant_id, fee_paid, balance_after) values (who, request_id, t.id, pid, t.entry_coin_cost, balance) returning * into r;
    return dominonline_private.tournament_receipt(r, false);
end;
$$;

create or replace function dominonline_private.withdraw_from_tournament(tournament_id uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare who uuid := auth.uid(); t public.tournaments; p public.tournament_participants; r dominonline_private.tournament_registration_receipts; refund bigint := 0;
begin
    if who is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(who) then
        raise exception 'tournament_auth_required';
    end if;
    select * into t from public.tournaments x where x.id = tournament_id for update;
    select * into p from public.tournament_participants x where x.tournament_id = t.id and x.user_id = who;
    if p.id is null then raise exception 'tournament_registration_missing'; end if;
    if p.registration_status = 'withdrawn' then
        return jsonb_build_object('withdrawn', true, 'refund_paid', (select refund_paid from dominonline_private.tournament_registration_receipts where participant_id = p.id), 'duplicate', true);
    end if;
    if not t.allow_withdrawal or t.status <> 'registration_open' or clock_timestamp() >= t.registration_end or p.registration_status not in ('registered', 'checked_in') then
        raise exception 'tournament_withdrawal_closed';
    end if;
    select * into r from dominonline_private.tournament_registration_receipts where participant_id = p.id;
    if t.refund_policy = 'full_before_close' and r.fee_paid > 0 then
        refund := r.fee_paid;
        perform dominonline_private.apply_coins(who, refund, 'correction', 'tournament-refund:' || p.id::text);
    end if;
    update public.tournament_participants set registration_status = 'withdrawn', team_id = null where id = p.id;
    update dominonline_private.tournament_registration_receipts set refund_paid = refund where participant_id = p.id;
    return jsonb_build_object('withdrawn', true, 'refund_paid', refund, 'duplicate', false);
end;
$$;

create or replace function public.get_my_rating()
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    mine public.player_ratings;
begin
    if caller is null then
        return jsonb_build_object('error', 'rating_auth_required');
    end if;
    select r.* into mine from public.player_ratings r where r.user_id = caller;
    if mine.user_id is null then
        return jsonb_build_object('rating', 1000, 'matches', 0, 'wins', 0, 'league', 'bronze', 'rank', null);
    end if;
    return jsonb_build_object('rating', mine.rating, 'matches', mine.matches, 'wins', mine.wins,
        'league', dominonline_private.rating_league(mine.rating),
        'rank', (select count(*) + 1 from public.player_ratings r where r.matches > 0 and r.rating > mine.rating));
end;
$$;

-- Grants ------------------------------------------------------------------------------------------
revoke all on function
    dominonline_private.is_user_banned(uuid),
    dominonline_private.is_user_anonymous(uuid),
    dominonline_private.is_caller_anonymous(),
    dominonline_private.friend_room_caller(),
    dominonline_private.social_caller(),
    dominonline_private.daily_caller(),
    dominonline_private.get_player_access(uuid),
    public.get_player_access(uuid)
    from public, anon, authenticated, service_role;

grant execute on function
    dominonline_private.get_player_access(uuid),
    public.get_player_access(uuid)
    to service_role;

notify pgrst, 'reload schema';
commit;
