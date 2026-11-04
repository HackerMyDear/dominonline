-- Online match results forwarded by the Cloudflare Worker (src/results/ResultForwarder.ts).
-- Only the service role may record a result. Each match is recorded once: it registers every
-- player's reward event and moves team Elo ratings. Matches with computer seats never reach
-- this function (the Worker only finalizes four signed-in players), so they are never rated.
-- Leagues: bronze < 1100 <= silver < 1300 <= gold < 1500 <= platinum < 1700 <= master.
begin;

create table public.player_ratings (
    user_id uuid primary key references public.profiles(id) on delete cascade,
    rating integer not null default 1000 check (rating between 0 and 5000),
    matches integer not null default 0 check (matches >= 0),
    wins integer not null default 0 check (wins >= 0 and wins <= matches),
    updated_at timestamptz not null default now()
);
create index player_ratings_rank_idx on public.player_ratings(rating desc, updated_at);

create table dominonline_private.online_match_results (
    match_id uuid primary key,
    finalization_id text not null unique,
    winner_team integer not null check (winner_team in (0, 1)),
    rating_changes jsonb not null,
    completed_at timestamptz not null,
    recorded_at timestamptz not null default now()
);

alter table public.player_ratings enable row level security;
alter table dominonline_private.online_match_results enable row level security;
revoke all on public.player_ratings, dominonline_private.online_match_results from public, anon, authenticated, service_role;

create function dominonline_private.rating_league(rating integer) returns text
language sql immutable set search_path = '' as $$
    select case when rating >= 1700 then 'master' when rating >= 1500 then 'platinum'
                when rating >= 1300 then 'gold' when rating >= 1100 then 'silver' else 'bronze' end;
$$;

create function public.record_online_match_result(p_result jsonb)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    match_hex text := p_result->>'matchId';
    match_uuid uuid;
    winner integer;
    seats integer[] := '{}';
    users uuid[] := '{}';
    player jsonb;
    seat integer;
    team_rating numeric[] := array[0, 0];
    expected_team0 numeric;
    row_before public.player_ratings;
    k numeric;
    delta integer;
    changes jsonb := '[]'::jsonb;
    i integer;
begin
    if match_hex is null or match_hex !~ '^[0-9a-f]{32}$'
       or p_result->>'finalizationId' is distinct from match_hex || ':final:v1'
       or jsonb_typeof(p_result->'players') <> 'array' or jsonb_array_length(p_result->'players') <> 4
       or (p_result->>'winner') not in ('0', '1')
       or jsonb_typeof(p_result->'completedAt') <> 'number' or (p_result->>'completedAt')::numeric <= 0 then
        return jsonb_build_object('error', 'result_invalid');
    end if;
    winner := (p_result->>'winner')::integer;
    for player in select * from jsonb_array_elements(p_result->'players') loop
        if player->>'userId' !~* '^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$'
           or (player->>'seat') not in ('0', '1', '2', '3')
           or (player->>'team') is distinct from ((player->>'seat')::integer % 2)::text then
            return jsonb_build_object('error', 'result_invalid');
        end if;
        seats := seats || (player->>'seat')::integer;
        users := users || (player->>'userId')::uuid;
    end loop;
    if (select count(distinct s) from unnest(seats) s) <> 4 or (select count(distinct u) from unnest(users) u) <> 4 then
        return jsonb_build_object('error', 'result_invalid');
    end if;
    if (select count(*) from public.profiles p where p.id = any(users)) <> 4 then
        return jsonb_build_object('error', 'result_unknown_player');
    end if;
    match_uuid := (substr(match_hex, 1, 8) || '-' || substr(match_hex, 9, 4) || '-' || substr(match_hex, 13, 4) || '-'
                   || substr(match_hex, 17, 4) || '-' || substr(match_hex, 21, 12))::uuid;
    -- Serialises concurrent deliveries of the same match.
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended(match_hex, 0));
    if exists (select 1 from dominonline_private.online_match_results r where r.match_id = match_uuid) then
        return jsonb_build_object('duplicate', true);
    end if;

    insert into public.player_ratings(user_id) select unnest(users) on conflict do nothing;
    perform 1 from public.player_ratings r where r.user_id = any(users) order by r.user_id for update;
    for i in 1..4 loop
        seat := seats[i];
        team_rating[seat % 2 + 1] := team_rating[seat % 2 + 1]
            + (select r.rating from public.player_ratings r where r.user_id = users[i]) / 2.0;
    end loop;
    expected_team0 := 1 / (1 + power(10::numeric, (team_rating[2] - team_rating[1]) / 400));
    for i in 1..4 loop
        select r.* into row_before from public.player_ratings r where r.user_id = users[i];
        -- New players settle faster.
        k := case when row_before.matches < 10 then 48 else 32 end;
        delta := round(k * ((case when seats[i] % 2 = winner then 1 else 0 end)
                 - (case when seats[i] % 2 = 0 then expected_team0 else 1 - expected_team0 end)));
        update public.player_ratings r
        set rating = greatest(0, least(5000, r.rating + delta)), matches = r.matches + 1,
            wins = r.wins + (case when seats[i] % 2 = winner then 1 else 0 end), updated_at = now()
        where r.user_id = users[i];
        perform dominonline_private.register_match_reward(users[i], match_uuid, 'online',
            case when seats[i] % 2 = winner then 'online_match_win' else 'online_match_complete' end);
        changes := changes || jsonb_build_object('user_id', users[i], 'before', row_before.rating,
            'after', greatest(0, least(5000, row_before.rating + delta)));
    end loop;
    insert into dominonline_private.online_match_results(match_id, finalization_id, winner_team, rating_changes, completed_at)
    values (match_uuid, p_result->>'finalizationId', winner, changes,
            to_timestamp((p_result->>'completedAt')::numeric / 1000));
    return jsonb_build_object('recorded', true, 'match_id', match_uuid, 'rating_changes', changes);
end;
$$;

create function public.get_my_rating()
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
    mine public.player_ratings;
begin
    if caller is null or not exists (select 1 from public.profiles p where p.id = caller) then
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

-- Public rating table for the game and the website: names, rating and record only.
create function public.get_rating_leaderboard(max_rows integer default 50)
returns table(rank bigint, username text, display_name text, rating integer, matches integer, wins integer, league text)
language sql stable security definer set search_path = '' as $$
    select pg_catalog.row_number() over (order by r.rating desc, r.updated_at),
           p.username, p.display_name, r.rating, r.matches, r.wins, dominonline_private.rating_league(r.rating)
    from public.player_ratings r
    join public.profiles p on p.id = r.user_id
    where r.matches > 0
      and not exists (select 1 from public.user_roles x where x.user_id = r.user_id and x.role = 'admin')
    order by r.rating desc, r.updated_at
    limit least(greatest(coalesce(max_rows, 50), 1), 100);
$$;

revoke all on function dominonline_private.rating_league(integer) from public, anon, authenticated, service_role;
revoke all on function public.record_online_match_result(jsonb), public.get_my_rating(), public.get_rating_leaderboard(integer)
    from public, anon, authenticated, service_role;
grant execute on function public.record_online_match_result(jsonb) to service_role;
grant execute on function public.get_my_rating() to authenticated;
grant execute on function public.get_rating_leaderboard(integer) to anon, authenticated;
notify pgrst, 'reload schema';
commit;
