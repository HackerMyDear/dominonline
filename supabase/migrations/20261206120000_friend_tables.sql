-- "Bizim stol": a named, permanent table for a group of up to four friends, with its own running score.
-- The score counts online matches where at least two current members of the table sat together,
-- from the day the table was opened. Calling the table to a room reuses the existing room invites.
begin;

create table dominonline_private.friend_tables (
    id uuid primary key default gen_random_uuid(),
    name text not null check (char_length(name) between 3 and 24),
    created_at timestamptz not null default clock_timestamp()
);
create table dominonline_private.friend_table_members (
    table_id uuid not null references dominonline_private.friend_tables(id) on delete cascade,
    user_id uuid not null references auth.users(id) on delete cascade,
    role text not null default 'member' check (role in ('owner', 'member')),
    joined_at timestamptz not null default clock_timestamp(),
    primary key (table_id, user_id)
);
create index friend_table_members_user on dominonline_private.friend_table_members(user_id);
create unique index friend_table_members_one_owner on dominonline_private.friend_table_members(table_id) where role = 'owner';
alter table dominonline_private.friend_tables enable row level security;
alter table dominonline_private.friend_table_members enable row level security;
revoke all on dominonline_private.friend_tables, dominonline_private.friend_table_members
    from public, anon, authenticated, service_role;

-- Same name rules as clubs: 3-24 letters/digits/space/.'-, at least one letter, no staff names.
create function dominonline_private.friend_table_name(p_name text) returns text
language plpgsql immutable set search_path = '' as $$
declare clean text := regexp_replace(btrim(coalesce(p_name, '')), '\s+', ' ', 'g');
begin
    if char_length(clean) not between 3 and 24
       or clean !~ '^[A-Za-z0-9ƏəĞğIıİiÖöÜüÇçŞş .''-]+$' or clean !~ '[A-Za-zƏəĞğIıİiÖöÜüÇçŞş]'
       or lower(clean) ~ '(admin|moderator|dominonline|support|official)' then
        return null;
    end if;
    return clean;
end $$;

-- Ownership passes to the longest-seated member; an empty table is cleared away.
create function dominonline_private.friend_table_member_removed() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
    if not exists (select 1 from dominonline_private.friend_table_members m where m.table_id = old.table_id) then
        delete from dominonline_private.friend_tables t where t.id = old.table_id;
    elsif old.role = 'owner' then
        update dominonline_private.friend_table_members m set role = 'owner'
        where (m.table_id, m.user_id) = (select n.table_id, n.user_id from dominonline_private.friend_table_members n
                                         where n.table_id = old.table_id order by n.joined_at, n.user_id limit 1);
    end if;
    return null;
end $$;
create trigger friend_table_member_removed after delete on dominonline_private.friend_table_members
    for each row execute function dominonline_private.friend_table_member_removed();

create function public.create_friend_table(p_name text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    clean text := dominonline_private.friend_table_name(p_name);
    new_id uuid;
begin
    if caller is null then return jsonb_build_object('error', 'table_auth_required'); end if;
    if clean is null then return jsonb_build_object('error', 'table_name_invalid'); end if;
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended('dominonline_friend_table_user:' || caller::text, 0));
    if (select count(*) from dominonline_private.friend_table_members m where m.user_id = caller) >= 3 then
        return jsonb_build_object('error', 'table_limit');
    end if;
    insert into dominonline_private.friend_tables(name) values (clean) returning id into new_id;
    insert into dominonline_private.friend_table_members(table_id, user_id, role) values (new_id, caller, 'owner');
    return jsonb_build_object('table_id', new_id);
end $$;

-- Any member may seat an accepted friend of theirs (up to four seats; three tables per player).
create function public.add_friend_table_member(p_table_id uuid, p_friend_id uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare caller uuid := dominonline_private.social_caller();
begin
    if caller is null then return jsonb_build_object('error', 'table_auth_required'); end if;
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended('dominonline_friend_table:' || coalesce(p_table_id::text, ''), 0));
    if not exists (select 1 from dominonline_private.friend_table_members m where m.table_id = p_table_id and m.user_id = caller) then
        return jsonb_build_object('error', 'table_not_found');
    end if;
    if p_friend_id is null or p_friend_id = caller or not exists (
        select 1 from public.friendships f where f.status = 'accepted'
          and ((f.requester = caller and f.addressee = p_friend_id) or (f.requester = p_friend_id and f.addressee = caller)))
       or dominonline_private.is_blocked_between(caller, p_friend_id) then
        return jsonb_build_object('error', 'table_not_friend');
    end if;
    if exists (select 1 from dominonline_private.friend_table_members m where m.table_id = p_table_id and m.user_id = p_friend_id) then
        return jsonb_build_object('error', 'table_already_seated');
    end if;
    if (select count(*) from dominonline_private.friend_table_members m where m.table_id = p_table_id) >= 4 then
        return jsonb_build_object('error', 'table_full');
    end if;
    if (select count(*) from dominonline_private.friend_table_members m where m.user_id = p_friend_id) >= 3 then
        return jsonb_build_object('error', 'table_friend_limit');
    end if;
    insert into dominonline_private.friend_table_members(table_id, user_id) values (p_table_id, p_friend_id);
    return jsonb_build_object('ok', true);
end $$;

create function public.leave_friend_table(p_table_id uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare caller uuid := dominonline_private.social_caller();
begin
    if caller is null then return jsonb_build_object('error', 'table_auth_required'); end if;
    delete from dominonline_private.friend_table_members m where m.table_id = p_table_id and m.user_id = caller;
    if not found then return jsonb_build_object('error', 'table_not_found'); end if;
    return jsonb_build_object('ok', true);
end $$;

-- The owner can stand someone up from the table or rename it.
create function public.remove_friend_table_member(p_table_id uuid, p_user_id uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare caller uuid := dominonline_private.social_caller();
begin
    if caller is null then return jsonb_build_object('error', 'table_auth_required'); end if;
    if not exists (select 1 from dominonline_private.friend_table_members m
                   where m.table_id = p_table_id and m.user_id = caller and m.role = 'owner') then
        return jsonb_build_object('error', 'table_owner_only');
    end if;
    if p_user_id = caller then return jsonb_build_object('error', 'table_owner_only'); end if;
    delete from dominonline_private.friend_table_members m where m.table_id = p_table_id and m.user_id = p_user_id;
    if not found then return jsonb_build_object('error', 'table_not_found'); end if;
    return jsonb_build_object('ok', true);
end $$;

create function public.rename_friend_table(p_table_id uuid, p_name text) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    clean text := dominonline_private.friend_table_name(p_name);
begin
    if caller is null then return jsonb_build_object('error', 'table_auth_required'); end if;
    if clean is null then return jsonb_build_object('error', 'table_name_invalid'); end if;
    if not exists (select 1 from dominonline_private.friend_table_members m
                   where m.table_id = p_table_id and m.user_id = caller and m.role = 'owner') then
        return jsonb_build_object('error', 'table_owner_only');
    end if;
    update dominonline_private.friend_tables t set name = clean where t.id = p_table_id;
    return jsonb_build_object('ok', true);
end $$;

-- The caller's tables with their running score (newest table first).
create function public.list_friend_tables() returns jsonb
language plpgsql stable security definer set search_path = '' as $$
declare caller uuid := dominonline_private.social_caller();
begin
    if caller is null then return jsonb_build_object('error', 'table_auth_required'); end if;
    return jsonb_build_object('tables', coalesce((
        select jsonb_agg(card order by created_at desc, id)
        from (
            select t.id, t.created_at, (
                with seated as (
                    select m.user_id, m.role, m.joined_at from dominonline_private.friend_table_members m where m.table_id = t.id),
                together as (
                    select r.match_id, r.completed_at
                    from dominonline_private.online_match_results r
                    join dominonline_private.online_match_participants p on p.match_id = r.match_id
                    join seated s on s.user_id = p.user_id
                    where r.completed_at >= t.created_at
                    group by r.match_id, r.completed_at
                    having count(*) >= 2)
                select jsonb_build_object(
                    'id', t.id,
                    'name', t.name,
                    'created_at', floor(extract(epoch from t.created_at) * 1000)::bigint,
                    'my_role', (select s.role from seated s where s.user_id = caller),
                    'matches', (select count(*) from together),
                    'last_played', (select floor(extract(epoch from max(g.completed_at)) * 1000)::bigint from together g),
                    'members', (select jsonb_agg(jsonb_build_object(
                            'user_id', s.user_id,
                            'name', coalesce(nullif(btrim(pr.display_name), ''), pr.username, 'Oyunçu'),
                            'role', s.role,
                            'me', s.user_id = caller,
                            'games', (select count(*) from together g join dominonline_private.online_match_participants p
                                      on p.match_id = g.match_id and p.user_id = s.user_id),
                            'wins', (select count(*) from together g join dominonline_private.online_match_participants p
                                     on p.match_id = g.match_id and p.user_id = s.user_id and p.won))
                        order by s.role = 'owner' desc, s.joined_at, s.user_id)
                        from seated s left join public.profiles pr on pr.id = s.user_id))) as card
            from dominonline_private.friend_tables t
            join dominonline_private.friend_table_members me on me.table_id = t.id and me.user_id = caller
        ) x), '[]'::jsonb));
end $$;

do $$
declare f text;
begin
    foreach f in array array['create_friend_table(text)', 'add_friend_table_member(uuid, uuid)', 'leave_friend_table(uuid)',
                             'remove_friend_table_member(uuid, uuid)', 'rename_friend_table(uuid, text)', 'list_friend_tables()'] loop
        execute format('revoke all on function public.%s from public, anon, authenticated, service_role', f);
        execute format('grant execute on function public.%s to authenticated', f);
    end loop;
end $$;
revoke all on function dominonline_private.friend_table_name(text), dominonline_private.friend_table_member_removed()
    from public, anon, authenticated, service_role;
notify pgrst, 'reload schema';

commit;
