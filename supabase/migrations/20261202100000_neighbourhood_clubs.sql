-- Məhəllə klubları + həftəlik klub döyüşü (OYUN_YENILIKLER_PLANI.md item 10).
--
-- * A signed-in (non-guest, non-banned) player belongs to at most one club, tied to a city.
-- * Finished online matches with humans on BOTH teams earn club points through a statement
--   trigger on dominonline_private.online_match_participants, so record_online_match_result
--   is not replaced here (other migrations own it).
-- * Weeks start Monday 00:00 Asia/Baku. Past weeks are finalized lazily (idempotent) into
--   cosmetic trophies only. No coins move anywhere in this file.
begin;

-- Overridable clock: tests replace it to move between weeks.
create function dominonline_private.club_now() returns timestamptz
language sql stable set search_path = '' as $$ select pg_catalog.now(); $$;

create function dominonline_private.club_week_start(p_at timestamptz) returns date
language sql immutable set search_path = '' as $$
    select pg_catalog.date_trunc('week', (p_at at time zone 'Asia/Baku'))::date;
$$;

create table dominonline_private.clubs (
    id uuid primary key default gen_random_uuid(),
    name text not null check (char_length(name) between 3 and 24),
    name_key text not null unique,
    city text not null check (city in ('baku','ganja','sumgait','mingachevir','shirvan','lankaran','shaki',
        'nakhchivan','quba','shamakhi','gabala','khachmaz','yevlakh','masalli','zaqatala','other')),
    emblem smallint not null default 0 check (emblem between 0 and 7),
    color smallint not null default 0 check (color between 0 and 7),
    motto smallint not null default 0 check (motto between 0 and 7),
    created_at timestamptz not null default clock_timestamp()
);
create index clubs_city on dominonline_private.clubs(city);

create table dominonline_private.club_members (
    user_id uuid primary key references auth.users(id) on delete cascade,
    club_id uuid not null references dominonline_private.clubs(id) on delete cascade,
    role text not null default 'member' check (role in ('owner', 'member')),
    joined_at timestamptz not null default clock_timestamp()
);
create index club_members_club on dominonline_private.club_members(club_id, joined_at);
create unique index club_members_one_owner on dominonline_private.club_members(club_id) where role = 'owner';

-- Leaving starts a short global cooldown (anti club-hopping); a kick bars only that club.
create table dominonline_private.club_cooldowns (
    user_id uuid primary key references auth.users(id) on delete cascade,
    until timestamptz not null
);
create table dominonline_private.club_kicks (
    club_id uuid not null references dominonline_private.clubs(id) on delete cascade,
    user_id uuid not null references auth.users(id) on delete cascade,
    until timestamptz not null,
    primary key (club_id, user_id)
);

-- One row per (match, player) that scored. Points stay with the club they were earned for.
create table dominonline_private.club_point_events (
    match_id uuid not null,
    user_id uuid not null references auth.users(id) on delete cascade,
    club_id uuid not null references dominonline_private.clubs(id) on delete cascade,
    week_start date not null,
    points smallint not null check (points between 1 and 5),
    won boolean not null,
    created_at timestamptz not null default clock_timestamp(),
    primary key (match_id, user_id)
);
create index club_point_events_week on dominonline_private.club_point_events(week_start, club_id);
create index club_point_events_user_day on dominonline_private.club_point_events(user_id, created_at);

create table dominonline_private.club_weeks_finalized (
    week_start date primary key,
    finalized_at timestamptz not null default clock_timestamp()
);
create table dominonline_private.club_trophies (
    club_id uuid not null references dominonline_private.clubs(id) on delete cascade,
    week_start date not null,
    kind text not null check (kind in ('gold','silver','bronze','city','samovar_1','samovar_2','samovar_3','full_table','mvp')),
    user_id uuid references auth.users(id) on delete set null,
    points integer not null default 0,
    primary key (club_id, week_start, kind)
);

do $$
declare t text;
begin
    foreach t in array array['clubs','club_members','club_cooldowns','club_kicks','club_point_events',
                             'club_weeks_finalized','club_trophies'] loop
        execute format('alter table dominonline_private.%I enable row level security', t);
        execute format('revoke all on dominonline_private.%I from public, anon, authenticated, service_role', t);
    end loop;
end $$;

-- Ownership passes to the longest-serving member; an empty club dissolves. Also covers
-- account deletion (auth.users cascade).
create function dominonline_private.club_member_removed() returns trigger
language plpgsql security definer set search_path = '' as $$
declare heir uuid;
begin
    if old.role = 'owner' then
        select m.user_id into heir from dominonline_private.club_members m
        where m.club_id = old.club_id order by m.joined_at, m.user_id limit 1;
        if heir is not null then
            update dominonline_private.club_members set role = 'owner' where user_id = heir;
        end if;
    end if;
    if not exists (select 1 from dominonline_private.club_members m where m.club_id = old.club_id) then
        delete from dominonline_private.clubs c where c.id = old.club_id;
    end if;
    return null;
end $$;
create trigger club_member_removed after delete on dominonline_private.club_members
    for each row execute function dominonline_private.club_member_removed();

-- Scoring (per human with a club, only when both teams have a human):
--   finish 1, win +2, club-mate partner +1 ("məhəllə cütlüyü"), win vs another club +1 ("derbi").
--   A match against your own club-mate scores nothing (no farming); 20 scored matches per Baku day.
create function dominonline_private.award_club_points() returns trigger
language plpgsql security definer set search_path = '' as $$
declare
    at_time timestamptz := dominonline_private.club_now();
    day_start timestamptz := ((at_time at time zone 'Asia/Baku')::date)::timestamp at time zone 'Asia/Baku';
begin
    begin
        insert into dominonline_private.club_point_events(match_id, user_id, club_id, week_start, points, won, created_at)
        select s.match_id, s.user_id, s.club_id, dominonline_private.club_week_start(at_time),
            1 + (case when s.won then 2 else 0 end) + (case when s.partner then 1 else 0 end)
              + (case when s.won and s.derby then 1 else 0 end),
            s.won, at_time
        from (
            select p.*,
                exists (select 1 from new_rows o join dominonline_private.club_members om on om.user_id = o.user_id
                        where o.match_id = p.match_id and o.team <> p.team and om.club_id = p.club_id) as same_club_opponent,
                exists (select 1 from new_rows o join dominonline_private.club_members om on om.user_id = o.user_id
                        where o.match_id = p.match_id and o.team = p.team and o.user_id <> p.user_id
                          and om.club_id = p.club_id) as partner,
                exists (select 1 from new_rows o join dominonline_private.club_members om on om.user_id = o.user_id
                        where o.match_id = p.match_id and o.team <> p.team and om.club_id <> p.club_id) as derby
            from (select n.match_id, n.user_id, n.team, n.won, m.club_id
                  from new_rows n join dominonline_private.club_members m on m.user_id = n.user_id) p
            where (select count(distinct x.team) from new_rows x where x.match_id = p.match_id) = 2
        ) s
        where not s.same_club_opponent
          and (select count(*) from dominonline_private.club_point_events e
               where e.user_id = s.user_id and e.created_at >= day_start) < 20
        on conflict do nothing;
    exception when others then
        -- Club points must never block a match result from being recorded.
        raise warning 'club points skipped: %', sqlerrm;
    end;
    return null;
end $$;
create trigger award_club_points after insert on dominonline_private.online_match_participants
    referencing new table as new_rows for each statement execute function dominonline_private.award_club_points();

-- Turns every unfinished past week into cosmetic trophies. Safe to call repeatedly.
create function dominonline_private.finalize_club_weeks() returns void
language plpgsql security definer set search_path = '' as $$
declare
    current_week date := dominonline_private.club_week_start(dominonline_private.club_now());
    w date;
begin
    if not exists (select 1 from dominonline_private.club_point_events e where e.week_start < current_week
                   and not exists (select 1 from dominonline_private.club_weeks_finalized f where f.week_start = e.week_start)) then
        return;
    end if;
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended('dominonline_club_weeks', 0));
    for w in select distinct e.week_start from dominonline_private.club_point_events e
             where e.week_start < current_week
               and not exists (select 1 from dominonline_private.club_weeks_finalized f where f.week_start = e.week_start)
             order by 1 loop
        create temporary table if not exists pg_temp.club_week_totals(club_id uuid, city text, points integer, members integer,
            created_at timestamptz) on commit drop;
        truncate pg_temp.club_week_totals;
        insert into pg_temp.club_week_totals
        select c.id, c.city, sum(e.points)::integer, count(distinct e.user_id)::integer, c.created_at
        from dominonline_private.club_point_events e join dominonline_private.clubs c on c.id = e.club_id
        where e.week_start = w group by c.id;

        insert into dominonline_private.club_trophies(club_id, week_start, kind, points)
        select r.club_id, w, (array['gold','silver','bronze'])[r.place], r.points
        from (select t.club_id, t.points, row_number() over (order by t.points desc, t.members desc, t.created_at) as place
              from pg_temp.club_week_totals t where t.points >= 10) r
        where r.place <= 3;

        insert into dominonline_private.club_trophies(club_id, week_start, kind, points)
        select r.club_id, w, 'city', r.points
        from (select t.club_id, t.points,
                     row_number() over (partition by t.city order by t.points desc, t.members desc, t.created_at) as place
              from pg_temp.club_week_totals t where t.points >= 10 and t.city <> 'other') r
        where r.place = 1;

        insert into dominonline_private.club_trophies(club_id, week_start, kind, points)
        select t.club_id, w, case when t.points >= 150 then 'samovar_3' when t.points >= 75 then 'samovar_2' else 'samovar_1' end, t.points
        from pg_temp.club_week_totals t where t.points >= 25;

        insert into dominonline_private.club_trophies(club_id, week_start, kind, points)
        select t.club_id, w, 'full_table', t.points from pg_temp.club_week_totals t where t.members >= 4;

        insert into dominonline_private.club_trophies(club_id, week_start, kind, user_id, points)
        select r.club_id, w, 'mvp', r.user_id, r.points
        from (select e.club_id, e.user_id, sum(e.points)::integer as points,
                     row_number() over (partition by e.club_id order by sum(e.points) desc, min(e.created_at)) as place
              from dominonline_private.club_point_events e where e.week_start = w group by e.club_id, e.user_id) r
        where r.place = 1 and r.points >= 5;

        insert into dominonline_private.club_weeks_finalized(week_start) values (w) on conflict do nothing;
    end loop;
end $$;

-- Shared card for a club (list rows and the home screen).
create function dominonline_private.club_card(p_club uuid, p_week date) returns jsonb
language sql stable security definer set search_path = '' as $$
    select jsonb_build_object(
        'id', c.id, 'name', c.name, 'city', c.city, 'emblem', c.emblem, 'color', c.color, 'motto', c.motto,
        'members', (select count(*) from dominonline_private.club_members m where m.club_id = c.id),
        'week_points', coalesce((select sum(e.points) from dominonline_private.club_point_events e
                                 where e.club_id = c.id and e.week_start = p_week), 0),
        'trophies', (select jsonb_build_object(
            'gold', count(*) filter (where t.kind = 'gold'), 'silver', count(*) filter (where t.kind = 'silver'),
            'bronze', count(*) filter (where t.kind = 'bronze'), 'city', count(*) filter (where t.kind = 'city'),
            'samovar', count(*) filter (where t.kind like 'samovar_%'), 'full_table', count(*) filter (where t.kind = 'full_table'))
            from dominonline_private.club_trophies t where t.club_id = c.id))
    from dominonline_private.clubs c where c.id = p_club;
$$;

create function public.get_club_home() returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    now_at timestamptz := dominonline_private.club_now();
    week date := dominonline_private.club_week_start(now_at);
    mine dominonline_private.club_members;
    club jsonb;
    rank_info jsonb;
    last_week jsonb;
    cooldown timestamptz;
begin
    if caller is null then return jsonb_build_object('error', 'club_auth_required'); end if;
    perform dominonline_private.finalize_club_weeks();
    select m.* into mine from dominonline_private.club_members m where m.user_id = caller;
    select c.until into cooldown from dominonline_private.club_cooldowns c where c.user_id = caller and c.until > now_at;
    if mine.club_id is not null then
        club := dominonline_private.club_card(mine.club_id, week);
        with totals as (
            select c.id, c.city, coalesce(sum(e.points), 0) as points
            from dominonline_private.clubs c
            left join dominonline_private.club_point_events e on e.club_id = c.id and e.week_start = week
            group by c.id)
        select jsonb_build_object(
            'rank', 1 + (select count(*) from totals o where o.points > t.points),
            'city_rank', 1 + (select count(*) from totals o where o.city = t.city and o.points > t.points),
            'clubs', (select count(*) from totals),
            'city_clubs', (select count(*) from totals o where o.city = t.city))
        into rank_info from totals t where t.id = mine.club_id;
        select jsonb_build_object('week_start', w.week_start,
            'points', coalesce((select sum(e.points) from dominonline_private.club_point_events e
                                where e.club_id = mine.club_id and e.week_start = w.week_start), 0),
            'trophies', coalesce((select jsonb_agg(t.kind order by t.kind) from dominonline_private.club_trophies t
                                  where t.club_id = mine.club_id and t.week_start = w.week_start), '[]'::jsonb))
        into last_week from (select (week - 7) as week_start) w;
        club := club || rank_info || jsonb_build_object(
            'my_role', mine.role,
            'week_matches', (select count(*) from dominonline_private.club_point_events e
                             where e.club_id = mine.club_id and e.week_start = week),
            'active_members', (select count(distinct e.user_id) from dominonline_private.club_point_events e
                               where e.club_id = mine.club_id and e.week_start = week),
            'last_week', last_week,
            'members', (select coalesce(jsonb_agg(jsonb_build_object(
                    'user_id', m.user_id, 'name', coalesce(nullif(btrim(p.display_name), ''), p.username, 'Oyunçu'),
                    'role', m.role, 'me', m.user_id = caller,
                    'week_points', coalesce((select sum(e.points) from dominonline_private.club_point_events e
                        where e.user_id = m.user_id and e.club_id = m.club_id and e.week_start = week), 0))
                    order by coalesce((select sum(e.points) from dominonline_private.club_point_events e
                        where e.user_id = m.user_id and e.club_id = m.club_id and e.week_start = week), 0) desc, m.joined_at), '[]'::jsonb)
                from dominonline_private.club_members m left join public.profiles p on p.id = m.user_id
                where m.club_id = mine.club_id));
    end if;
    return jsonb_build_object(
        'club', club,
        'week_start', week,
        'week_ends_at', floor(extract(epoch from ((week + 7)::timestamp at time zone 'Asia/Baku')) * 1000)::bigint,
        'goals', jsonb_build_array(25, 75, 150),
        'max_members', 30,
        'cooldown_until', case when cooldown is null then null else floor(extract(epoch from cooldown) * 1000)::bigint end);
end $$;

create function public.list_clubs(p_city text default null, p_search text default null) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    week date := dominonline_private.club_week_start(dominonline_private.club_now());
    search text := nullif(lower(btrim(coalesce(p_search, ''))), '');
begin
    if caller is null then return jsonb_build_object('error', 'club_auth_required'); end if;
    if search is not null and char_length(search) > 24 then return jsonb_build_object('error', 'club_name_invalid'); end if;
    perform dominonline_private.finalize_club_weeks();
    return jsonb_build_object('clubs', coalesce((
        select jsonb_agg(dominonline_private.club_card(r.id, week) || jsonb_build_object('rank', r.place) order by r.place)
        from (select c.id, row_number() over (order by coalesce(sum(e.points), 0) desc,
                         (select count(*) from dominonline_private.club_members m where m.club_id = c.id) desc, c.created_at) as place
              from dominonline_private.clubs c
              left join dominonline_private.club_point_events e on e.club_id = c.id and e.week_start = week
              where (p_city is null or p_city = '' or c.city = p_city)
                and (search is null or strpos(c.name_key, search) > 0)
              group by c.id
              order by place limit 20) r), '[]'::jsonb));
end $$;

create function dominonline_private.club_join_block(p_caller uuid, p_club uuid) returns text
language sql stable security definer set search_path = '' as $$
    select case
        when exists (select 1 from dominonline_private.club_members m where m.user_id = p_caller) then 'club_already_member'
        when exists (select 1 from dominonline_private.club_cooldowns c where c.user_id = p_caller
                     and c.until > dominonline_private.club_now()) then 'club_cooldown'
        when p_club is not null and exists (select 1 from dominonline_private.club_kicks k where k.club_id = p_club
                     and k.user_id = p_caller and k.until > dominonline_private.club_now()) then 'club_kicked'
    end;
$$;

create function public.create_club(p_name text, p_city text, p_emblem integer default 0, p_color integer default 0,
    p_motto integer default 0) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    clean text := regexp_replace(btrim(coalesce(p_name, '')), '\s+', ' ', 'g');
    blocked text;
    new_id uuid;
begin
    if caller is null then return jsonb_build_object('error', 'club_auth_required'); end if;
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended('dominonline_club_user:' || caller::text, 0));
    blocked := dominonline_private.club_join_block(caller, null);
    if blocked is not null then return jsonb_build_object('error', blocked); end if;
    if char_length(clean) not between 3 and 24
       or clean !~ '^[A-Za-z0-9ƏəĞğIıİiÖöÜüÇçŞş .''-]+$' or clean !~ '[A-Za-zƏəĞğIıİiÖöÜüÇçŞş]' then
        return jsonb_build_object('error', 'club_name_invalid');
    end if;
    if lower(clean) ~ '(admin|moderator|dominonline|support|official)' then
        return jsonb_build_object('error', 'club_name_invalid');
    end if;
    if coalesce(p_city, '') not in ('baku','ganja','sumgait','mingachevir','shirvan','lankaran','shaki','nakhchivan',
        'quba','shamakhi','gabala','khachmaz','yevlakh','masalli','zaqatala','other')
       or coalesce(p_emblem, -1) not between 0 and 7 or coalesce(p_color, -1) not between 0 and 7
       or coalesce(p_motto, -1) not between 0 and 7 then
        return jsonb_build_object('error', 'club_invalid');
    end if;
    if exists (select 1 from dominonline_private.clubs c where c.name_key = lower(clean)) then
        return jsonb_build_object('error', 'club_name_taken');
    end if;
    insert into dominonline_private.clubs(name, name_key, city, emblem, color, motto)
    values (clean, lower(clean), p_city, p_emblem, p_color, p_motto)
    on conflict (name_key) do nothing returning id into new_id;
    if new_id is null then return jsonb_build_object('error', 'club_name_taken'); end if;
    insert into dominonline_private.club_members(user_id, club_id, role) values (caller, new_id, 'owner');
    return jsonb_build_object('club_id', new_id);
end $$;

create function public.join_club(p_club_id uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    blocked text;
begin
    if caller is null then return jsonb_build_object('error', 'club_auth_required'); end if;
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended('dominonline_club_user:' || caller::text, 0));
    perform 1 from dominonline_private.clubs c where c.id = p_club_id for update;
    if not found then return jsonb_build_object('error', 'club_not_found'); end if;
    blocked := dominonline_private.club_join_block(caller, p_club_id);
    if blocked is not null then return jsonb_build_object('error', blocked); end if;
    if (select count(*) from dominonline_private.club_members m where m.club_id = p_club_id) >= 30 then
        return jsonb_build_object('error', 'club_full');
    end if;
    insert into dominonline_private.club_members(user_id, club_id) values (caller, p_club_id);
    return jsonb_build_object('club_id', p_club_id);
end $$;

create function public.leave_club() returns jsonb
language plpgsql security definer set search_path = '' as $$
declare caller uuid := dominonline_private.social_caller();
begin
    if caller is null then return jsonb_build_object('error', 'club_auth_required'); end if;
    delete from dominonline_private.club_members m where m.user_id = caller;
    if not found then return jsonb_build_object('error', 'club_not_member'); end if;
    insert into dominonline_private.club_cooldowns(user_id, until)
    values (caller, dominonline_private.club_now() + interval '12 hours')
    on conflict (user_id) do update set until = excluded.until;
    return jsonb_build_object('left', true);
end $$;

create function public.kick_club_member(p_user_id uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.social_caller();
    my_club uuid;
begin
    if caller is null then return jsonb_build_object('error', 'club_auth_required'); end if;
    select m.club_id into my_club from dominonline_private.club_members m where m.user_id = caller and m.role = 'owner';
    if my_club is null then return jsonb_build_object('error', 'club_owner_required'); end if;
    if p_user_id is null or p_user_id = caller then return jsonb_build_object('error', 'club_invalid'); end if;
    delete from dominonline_private.club_members m where m.user_id = p_user_id and m.club_id = my_club;
    if not found then return jsonb_build_object('error', 'club_not_member'); end if;
    insert into dominonline_private.club_kicks(club_id, user_id, until)
    values (my_club, p_user_id, dominonline_private.club_now() + interval '7 days')
    on conflict (club_id, user_id) do update set until = excluded.until;
    return jsonb_build_object('kicked', true);
end $$;

-- Moderation: an admin removes an offensive club outright (members are free to join elsewhere).
create function public.admin_remove_club(p_club_id uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
begin
    if auth.uid() is null or not exists (select 1 from public.user_roles r where r.user_id = auth.uid() and r.role = 'admin') then
        return jsonb_build_object('error', 'club_admin_required');
    end if;
    delete from dominonline_private.clubs c where c.id = p_club_id;
    if not found then return jsonb_build_object('error', 'club_not_found'); end if;
    return jsonb_build_object('removed', true);
end $$;

revoke all on function dominonline_private.club_now(), dominonline_private.club_week_start(timestamptz),
    dominonline_private.club_member_removed(), dominonline_private.award_club_points(),
    dominonline_private.finalize_club_weeks(), dominonline_private.club_card(uuid, date),
    dominonline_private.club_join_block(uuid, uuid),
    public.get_club_home(), public.list_clubs(text, text), public.create_club(text, text, integer, integer, integer),
    public.join_club(uuid), public.leave_club(), public.kick_club_member(uuid), public.admin_remove_club(uuid)
    from public, anon, authenticated, service_role;
grant execute on function public.get_club_home(), public.list_clubs(text, text),
    public.create_club(text, text, integer, integer, integer), public.join_club(uuid), public.leave_club(),
    public.kick_club_member(uuid), public.admin_remove_club(uuid) to authenticated;

notify pgrst, 'reload schema';
commit;
