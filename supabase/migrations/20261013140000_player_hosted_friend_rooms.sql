-- A password-gated directory for casual player-hosted rooms. The player's
-- device owns gameplay; this directory does not allocate servers or rewards.
begin;

create table dominonline_private.friend_rooms (
    id uuid primary key default gen_random_uuid(),
    owner_id uuid not null unique references auth.users(id) on delete cascade,
    name text not null check(char_length(name) between 1 and 40),
    code text not null unique check(code ~ '^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{6}$'),
    password_hash text not null,
    host text not null,
    port integer not null check(port between 1024 and 65535),
    encryption_reference text not null check(encryption_reference ~ '^[a-f0-9]{32}$'),
    encryption_key bytea not null check(octet_length(encryption_key) = 32),
    player_count integer not null default 1 check(player_count between 1 and 4),
    status text not null default 'starting' check(status in ('starting', 'open', 'playing')),
    created_at timestamptz not null default clock_timestamp(),
    expires_at timestamptz not null default clock_timestamp() + interval '90 seconds'
);
create index friend_rooms_expiry on dominonline_private.friend_rooms(expires_at);

create table dominonline_private.friend_room_join_attempts (
    room_id uuid not null references dominonline_private.friend_rooms(id) on delete cascade,
    user_id uuid not null references auth.users(id) on delete cascade,
    window_started_at timestamptz not null default clock_timestamp(),
    failures integer not null default 0 check(failures between 0 and 5),
    blocked_until timestamptz,
    primary key(room_id, user_id)
);
alter table dominonline_private.friend_rooms enable row level security;
alter table dominonline_private.friend_room_join_attempts enable row level security;
revoke all on dominonline_private.friend_rooms, dominonline_private.friend_room_join_attempts
    from public, anon, authenticated, service_role;

create function public.create_friend_room(
    p_name text, p_password text, p_host text, p_port integer,
    p_encryption_reference text, p_encryption_key text
) returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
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
    if caller is null or not exists(select 1 from auth.users u where u.id = caller) then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if room_name is null or char_length(room_name) not between 1 and 40
       or room_name ~ '[[:cntrl:]]' then
        return jsonb_build_object('error', 'friend_room_name_invalid');
    end if;
    -- bcrypt silently truncates after 72 bytes: reject longer input instead.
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

    -- Serialize create against another create by this account, including when
    -- no row exists yet. Each account may advertise one active room.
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
            -- Only a random public code collision is retried. The owner lock
            -- prevents concurrent rooms for this account.
            if exists(select 1 from dominonline_private.friend_rooms r where r.owner_id = caller) then
                return jsonb_build_object('error', 'friend_room_already_hosting');
            end if;
        end;
    end loop;
    return jsonb_build_object('error', 'friend_room_create_failed');
end;
$$;

create function public.list_friend_rooms(p_search text default '')
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
    search_text text := btrim(coalesce(p_search, ''));
    summaries jsonb;
begin
    if caller is null or not exists(select 1 from auth.users u where u.id = caller) then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if char_length(search_text) > 64 or search_text ~ '[[:cntrl:]]' then
        return jsonb_build_object('error', 'friend_room_search_invalid');
    end if;
    -- Expired advertisements and their secrets are removed opportunistically.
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

create function public.join_friend_room(p_code text, p_password text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
    room dominonline_private.friend_rooms;
    attempt dominonline_private.friend_room_join_attempts;
    room_code text := upper(btrim(p_code));
    checked_at timestamptz := clock_timestamp();
begin
    if caller is null or not exists(select 1 from auth.users u where u.id = caller) then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if room_code is null or room_code !~ '^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{6}$' then
        return jsonb_build_object('error', 'friend_room_code_invalid');
    end if;
    if p_password is null or char_length(p_password) not between 4 and 32 or octet_length(p_password) > 72
       or p_password ~ '[[:cntrl:]]' then
        return jsonb_build_object('error', 'friend_room_password_invalid');
    end if;
    -- The lock makes lifecycle checks, throttling and secret release atomic
    -- with a host's heartbeat, match start and close.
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
        -- Do not raise: an exception would roll back these throttle writes.
        return jsonb_build_object('error', 'friend_room_wrong_password');
    end if;
    delete from dominonline_private.friend_room_join_attempts a where a.room_id = room.id and a.user_id = caller;
    return jsonb_build_object('id', room.id, 'name', room.name, 'code', room.code,
        'host', room.host, 'port', room.port, 'encryption_reference', room.encryption_reference,
        'encryption_key', encode(room.encryption_key, 'hex'), 'expires_at', room.expires_at);
end;
$$;

create function public.update_friend_room(p_room_id uuid, p_player_count integer, p_status text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
    room dominonline_private.friend_rooms;
begin
    if caller is null or not exists(select 1 from auth.users u where u.id = caller) then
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

create function public.close_friend_room(p_room_id uuid)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare caller uuid := auth.uid();
begin
    if caller is null or not exists(select 1 from auth.users u where u.id = caller) then
        return jsonb_build_object('error', 'friend_room_auth_required');
    end if;
    if p_room_id is null then
        return jsonb_build_object('error', 'friend_room_owner_required');
    end if;
    delete from dominonline_private.friend_rooms r where r.id = p_room_id and r.owner_id = caller;
    if not found and exists(select 1 from dominonline_private.friend_rooms r where r.id = p_room_id) then
        return jsonb_build_object('error', 'friend_room_owner_required');
    end if;
    -- Closing an already removed room is idempotent; its key is gone.
    return jsonb_build_object('id', p_room_id, 'closed', true);
end;
$$;

revoke all on function public.create_friend_room(text,text,text,integer,text,text),
    public.list_friend_rooms(text), public.join_friend_room(text,text),
    public.update_friend_room(uuid,integer,text), public.close_friend_room(uuid)
    from public, anon, authenticated, service_role;
grant execute on function public.create_friend_room(text,text,text,integer,text,text),
    public.list_friend_rooms(text), public.join_friend_room(text,text),
    public.update_friend_room(uuid,integer,text), public.close_friend_room(uuid)
    to authenticated;
notify pgrst, 'reload schema';
commit;
