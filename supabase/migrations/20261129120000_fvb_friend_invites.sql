-- Friends-vs-bots invitations without codes (2026-11-29).
-- A room_invites row now points either at a player-hosted friend room (room_id + room_code,
-- unchanged) or at a Cloudflare friends-vs-bots match (match_id). Accepting a match invite
-- returns only the match id; the Worker still enforces the room mode, capacity (2 humans)
-- and expiry on join, so the invite grants nothing the Worker would not.
begin;

alter table public.room_invites alter column room_id drop not null;
alter table public.room_invites alter column room_code drop not null;
alter table public.room_invites add column if not exists match_id text;
alter table public.room_invites add constraint room_invites_match_id_format
    check (match_id is null or match_id ~ '^[0-9a-f]{32}$');
alter table public.room_invites add constraint room_invites_one_target
    check ((match_id is null and room_id is not null and room_code is not null)
        or (match_id is not null and room_id is null and room_code is null));
create index if not exists room_invites_match on public.room_invites(match_id) where match_id is not null;

-- Send ---------------------------------------------------------------------------------------------
create function dominonline_private.send_match_invite(friend_id uuid, match_id text) returns jsonb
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

create function public.send_match_invite(friend_id uuid, match_id text) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.send_match_invite($1, $2); $$;

-- List (both kinds) --------------------------------------------------------------------------------
-- Old clients reject an invite row without room_code and then drop the WHOLE list, so match
-- invites are opt-in: list_my_invites() keeps the old shape; new clients pass
-- include_match_invites=true. The match id itself is only handed out by accept_room_invite.
drop function public.list_my_invites();
drop function dominonline_private.list_my_invites();
create function dominonline_private.list_my_invites(include_match_invites boolean default false) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare caller uuid := dominonline_private.social_caller(); result jsonb;
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    select coalesce(jsonb_agg(q.summary order by q.created_at desc, q.id), '[]'::jsonb) into result from (
        select i.id, i.created_at,
               jsonb_build_object('id', i.id, 'kind', 'room', 'from_user', i.from_user,
                   'from_display_name', p.display_name, 'room_code', i.room_code, 'expires_at', i.expires_at) summary
          from public.room_invites i
          join public.profiles p on p.id = i.from_user
          join dominonline_private.friend_rooms r on r.id = i.room_id and r.owner_id = i.from_user and r.code = i.room_code
         where i.to_user = caller and i.match_id is null and i.accepted_at is null and i.expires_at > clock_timestamp()
           and r.expires_at > clock_timestamp() and r.status = 'open' and r.player_count < 4
           and exists (select 1 from public.friendships f where f.status = 'accepted'
               and least(f.requester, f.addressee) = least(caller, i.from_user)
               and greatest(f.requester, f.addressee) = greatest(caller, i.from_user))
        union all
        select i.id, i.created_at,
               jsonb_build_object('id', i.id, 'kind', 'friends_vs_bots', 'from_user', i.from_user,
                   'from_display_name', p.display_name, 'expires_at', i.expires_at) summary
          from public.room_invites i
          join public.profiles p on p.id = i.from_user
         where include_match_invites is true and i.to_user = caller and i.match_id is not null and i.accepted_at is null and i.expires_at > clock_timestamp()
           and exists (select 1 from public.friendships f where f.status = 'accepted'
               and least(f.requester, f.addressee) = least(caller, i.from_user)
               and greatest(f.requester, f.addressee) = greatest(caller, i.from_user))
        order by 2 desc, 1 limit 50
    ) q;
    return jsonb_build_object('invites', result);
end $$;
create function public.list_my_invites(include_match_invites boolean default false) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.list_my_invites($1); $$;

-- Accept (both kinds) ------------------------------------------------------------------------------
create or replace function dominonline_private.accept_room_invite(p_id uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    invitation public.room_invites;
    room dominonline_private.friend_rooms;
    checked_at timestamptz;
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    select * into invitation from public.room_invites i where i.id = p_id and i.to_user = caller;
    if invitation.id is null then return jsonb_build_object('error', 'social_invite_denied'); end if;
    perform p.id from public.profiles p where p.id in (caller, invitation.from_user) order by p.id for update;

    if invitation.match_id is not null then
        select * into invitation from public.room_invites i where i.id = p_id and i.to_user = caller for update;
        checked_at := clock_timestamp();
        if invitation.id is null then return jsonb_build_object('error', 'social_invite_denied'); end if;
        if invitation.expires_at <= checked_at then return jsonb_build_object('error', 'social_invite_expired'); end if;
        if not exists (select 1 from public.friendships f where f.status = 'accepted'
            and least(f.requester, f.addressee) = least(caller, invitation.from_user)
            and greatest(f.requester, f.addressee) = greatest(caller, invitation.from_user)) then
            return jsonb_build_object('error', 'social_friend_required');
        end if;
        update public.room_invites i set accepted_at = coalesce(i.accepted_at, checked_at) where i.id = invitation.id;
        return jsonb_build_object('kind', 'friends_vs_bots', 'match_id', invitation.match_id);
    end if;

    -- Player-hosted friend room: unchanged contract from 20261105120000_social_friends.sql.
    -- Lock room before invitation: close_friend_room locks room then cascades its
    -- invitations. Matching that order avoids a close-versus-accept deadlock.
    select * into room from dominonline_private.friend_rooms r where r.id = invitation.room_id for update;
    select * into invitation from public.room_invites i where i.id = p_id and i.to_user = caller for update;
    checked_at := clock_timestamp();
    if invitation.id is null then return jsonb_build_object('error', 'social_invite_denied'); end if;
    if invitation.expires_at <= checked_at then return jsonb_build_object('error', 'social_invite_expired'); end if;
    if not exists (select 1 from public.friendships f where f.status = 'accepted'
        and least(f.requester, f.addressee) = least(caller, invitation.from_user)
        and greatest(f.requester, f.addressee) = greatest(caller, invitation.from_user)) then
        return jsonb_build_object('error', 'social_friend_required');
    end if;
    if room.id is null or room.owner_id <> invitation.from_user or room.code <> invitation.room_code
        or room.expires_at <= checked_at or room.status = 'starting' then
        return jsonb_build_object('error', 'friend_room_unavailable');
    end if;
    if room.status = 'playing' then return jsonb_build_object('error', 'friend_room_playing'); end if;
    if room.player_count >= 4 then return jsonb_build_object('error', 'friend_room_full'); end if;
    update public.room_invites i set accepted_at = coalesce(i.accepted_at, checked_at) where i.id = invitation.id;
    return jsonb_build_object('id', room.id, 'name', room.name, 'code', room.code, 'host', room.host, 'port', room.port,
        'encryption_reference', room.encryption_reference, 'encryption_key', encode(room.encryption_key, 'hex'),
        'expires_at', room.expires_at);
end $$;

-- Push: the old producer concatenated room_code, which is null for match invites.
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
                'match:' || new.match_id, 'invite:' || new.id, new.expires_at, jsonb_build_object('invite_id', new.id));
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

revoke all on function dominonline_private.send_match_invite(uuid, text), public.send_match_invite(uuid, text),
    dominonline_private.list_my_invites(boolean), public.list_my_invites(boolean)
    from public, anon, authenticated, service_role;
grant execute on function dominonline_private.send_match_invite(uuid, text), public.send_match_invite(uuid, text),
    dominonline_private.list_my_invites(boolean), public.list_my_invites(boolean)
    to authenticated;
-- The match id is the join capability: players may not read it from the table directly
-- (it is returned only by a valid accept_room_invite).
revoke select on public.room_invites from authenticated;
grant select (id, from_user, to_user, room_id, room_code, created_at, expires_at, accepted_at)
    on public.room_invites to authenticated;
comment on function public.send_match_invite(uuid, text) is
    'Invite an accepted friend to the caller''s friends-vs-bots match. friend_id is the friend''s auth user id.';
comment on column public.room_invites.match_id is
    'Friends-vs-bots Cloudflare match id (32 hex). Set instead of room_id/room_code.';
notify pgrst, 'reload schema';
commit;
