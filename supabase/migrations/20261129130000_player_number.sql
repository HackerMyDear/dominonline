-- Player ID numbers for adding friends (2026-11-29).
-- Display names are not unique and hard to type, so every profile gets a random,
-- unique 8-digit number (10000000-99999999). Random, not sequential, so numbers do
-- not reveal signup order and cannot be walked one by one.
begin;

alter table public.profiles add column if not exists player_number bigint;

create function dominonline_private.new_player_number() returns bigint
language plpgsql volatile security definer set search_path = '' as $$
declare candidate bigint;
begin
    loop
        candidate := 10000000 + floor(random() * 90000000)::bigint;
        exit when not exists (select 1 from public.profiles p where p.player_number = candidate);
    end loop;
    return candidate;
end $$;

create function dominonline_private.assign_player_number() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    -- Server-assigned only: an insert can never choose its own number.
    new.player_number := dominonline_private.new_player_number();
    return new;
end $$;

create trigger dominonline_profiles_player_number
    before insert on public.profiles
    for each row execute function dominonline_private.assign_player_number();

-- Backfill existing players one row at a time so each sees the numbers already taken.
do $$
declare r record;
begin
    for r in select p.id from public.profiles p where p.player_number is null order by p.created_at, p.id loop
        update public.profiles p set player_number = dominonline_private.new_player_number() where p.id = r.id;
    end loop;
end $$;

alter table public.profiles alter column player_number set not null;
alter table public.profiles add constraint profiles_player_number_range
    check (player_number between 10000000 and 99999999);
create unique index profiles_player_number_key on public.profiles (player_number);
-- Clients keep column-level UPDATE on display_name only, so player_number is read-only for them.

-- Send a friend request by number ------------------------------------------------------------------
create function dominonline_private.send_friend_request_by_number(target_player_number bigint) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    target uuid;
    relation public.friendships;
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    if target_player_number is null or target_player_number not between 10000000 and 99999999 then
        return jsonb_build_object('error', 'social_number_invalid');
    end if;
    select p.id into target from public.profiles p join auth.users u on u.id = p.id
     where p.player_number = target_player_number and not coalesce(u.is_anonymous, false);
    if target is null then return jsonb_build_object('error', 'social_user_not_found'); end if;
    if target = caller then return jsonb_build_object('error', 'social_self_denied'); end if;
    -- Same locking, limits and result shape as send_friend_request (20261105120000_social_friends.sql).
    perform p.id from public.profiles p where p.id in (caller, target) order by p.id for update;
    if not exists (select 1 from public.profiles p where p.id = caller)
       or not exists (select 1 from public.profiles p where p.id = target) then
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

create function public.send_friend_request_by_number(target_player_number bigint) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.send_friend_request_by_number($1); $$;

-- Friends list also shows each friend's number (extra field; old clients ignore it).
create or replace function dominonline_private.list_friends() returns jsonb
language plpgsql security definer set search_path = '' as $$
declare caller uuid := dominonline_private.social_caller(); result jsonb;
begin
    if caller is null then return jsonb_build_object('error', 'social_auth_required'); end if;
    select coalesce(jsonb_agg(jsonb_build_object('id', f.id, 'friend_id', p.id, 'display_name', p.display_name,
        'player_number', p.player_number,
        'level', p.level, 'online', coalesce(s.last_seen_at > clock_timestamp() - interval '2 minutes', false),
        'status', f.status, 'direction', case when f.status = 'accepted' then 'accepted' when f.requester = caller then 'outgoing' else 'incoming' end)
        order by f.status, p.display_name, f.id), '[]'::jsonb) into result
      from public.friendships f join public.profiles p on p.id = case when f.requester = caller then f.addressee else f.requester end
      left join public.social_presence s on s.user_id = p.id
     where caller in (f.requester, f.addressee);
    return jsonb_build_object('friends', result);
end $$;

revoke all on function dominonline_private.new_player_number(), dominonline_private.assign_player_number(),
    dominonline_private.send_friend_request_by_number(bigint), public.send_friend_request_by_number(bigint)
    from public, anon, authenticated, service_role;
grant execute on function dominonline_private.send_friend_request_by_number(bigint), public.send_friend_request_by_number(bigint)
    to authenticated;
comment on column public.profiles.player_number is
    'Random unique 8-digit player ID shown in the game; friends are added by it. Server-assigned, not client-editable.';
notify pgrst, 'reload schema';
commit;
