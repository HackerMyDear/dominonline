-- Friend rivalry ledger. Historical results cannot be backfilled: they did not retain teams.
begin;

create table dominonline_private.online_match_participants (
    match_id uuid references dominonline_private.online_match_results(match_id) on delete cascade,
    user_id uuid not null,
    team smallint not null check (team in (0, 1)),
    won boolean not null,
    primary key (match_id, user_id)
);
create index online_match_participants_user_id on dominonline_private.online_match_participants(user_id);
alter table dominonline_private.online_match_participants enable row level security;
revoke all on dominonline_private.online_match_participants from public, anon, authenticated, service_role;

-- Preserve the M2 recorder and its existing privileges; only persist the validated human seats.
create or replace function public.record_online_match_result(p_result jsonb)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    match_hex text := p_result->>'matchId';
    match_uuid uuid;
    winner integer;
    bots integer[] := '{}';
    bots_raw jsonb := coalesce(p_result->'bot_seats', p_result->'botSeats');
    mode_raw jsonb := p_result->'mode';
    match_mode text := 'online';
    seats integer[] := '{}';
    users uuid[] := '{}';
    has_profile boolean[] := '{}';
    is_anon boolean[] := '{}';
    rated_users uuid[] := '{}';
    rated_seats integer[] := '{}';
    eligible_users uuid[] := '{}';
    player jsonb;
    team_sum numeric[] := array[0, 0];
    team_humans integer[] := array[0, 0];
    rated_team_humans integer[] := array[0, 0];
    team_rating numeric[];
    expected_team0 numeric;
    row_before public.player_ratings;
    k numeric;
    delta integer;
    changes jsonb := '[]'::jsonb;
    humans integer;
    has_any_anon boolean := false;
    is_rated boolean;
    is_rewarded boolean;
    day_start timestamptz;
    event_id uuid;
    paid_users jsonb := '[]'::jsonb;
    unpaid_users jsonb := '[]'::jsonb;
    prof_exists boolean;
    user_anon boolean;
    i integer;
begin
    if match_hex is null or match_hex !~ '^[0-9a-f]{32}$' then
        return jsonb_build_object('error', 'result_invalid');
    end if;

    match_uuid := (substr(match_hex, 1, 8) || '-' || substr(match_hex, 9, 4) || '-' || substr(match_hex, 13, 4) || '-'
                   || substr(match_hex, 17, 4) || '-' || substr(match_hex, 21, 12))::uuid;

    -- M2: Duplicate check runs BEFORE all other checks, serialized per matchId.
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended(match_hex, 0));
    if exists (select 1 from dominonline_private.online_match_results r where r.match_id = match_uuid) then
        return jsonb_build_object('duplicate', true);
    end if;

    if p_result->>'finalizationId' is distinct from match_hex || ':final:v1'
       or jsonb_typeof(p_result->'players') <> 'array'
       or (p_result->>'winner') not in ('0', '1')
       or jsonb_typeof(p_result->'completedAt') <> 'number' or (p_result->>'completedAt')::numeric <= 0 then
        return jsonb_build_object('error', 'result_invalid');
    end if;
    if mode_raw is not null and jsonb_typeof(mode_raw) <> 'null' then
        if jsonb_typeof(mode_raw) <> 'string' or mode_raw #>> '{}' not in ('online', 'friends_vs_bots') then
            return jsonb_build_object('error', 'result_invalid');
        end if;
        match_mode := mode_raw #>> '{}';
    end if;
    if bots_raw is not null and jsonb_typeof(bots_raw) <> 'null' then
        if jsonb_typeof(bots_raw) <> 'array' or jsonb_array_length(bots_raw) > 3
           or exists (select 1 from jsonb_array_elements(bots_raw) x where jsonb_typeof(x) <> 'number' or x::text !~ '^[0-3]$') then
            return jsonb_build_object('error', 'result_invalid');
        end if;
        select coalesce(array_agg(x::text::integer order by x::text::integer), '{}') into bots from jsonb_array_elements(bots_raw) x;
        if (select count(distinct b) from unnest(bots) b) <> cardinality(bots) then
            return jsonb_build_object('error', 'result_invalid');
        end if;
    end if;
    if match_mode = 'friends_vs_bots' and cardinality(bots) = 0 then
        return jsonb_build_object('error', 'result_invalid');
    end if;
    humans := 4 - cardinality(bots);
    if jsonb_array_length(p_result->'players') not between humans and 4 then
        return jsonb_build_object('error', 'result_invalid');
    end if;
    winner := (p_result->>'winner')::integer;
    for player in select * from jsonb_array_elements(p_result->'players') loop
        if jsonb_typeof(player) <> 'object' or (player->>'seat') not in ('0', '1', '2', '3')
           or (player->>'team') is distinct from ((player->>'seat')::integer % 2)::text then
            return jsonb_build_object('error', 'result_invalid');
        end if;
        continue when (player->>'seat')::integer = any(bots);
        if coalesce(player->>'userId', '') !~* '^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$' then
            return jsonb_build_object('error', 'result_invalid');
        end if;
        seats := seats || (player->>'seat')::integer;
        users := users || (player->>'userId')::uuid;
    end loop;
    if cardinality(seats) <> humans or (select count(distinct s) from unnest(seats) s) <> humans
       or (select count(distinct u) from unnest(users) u) <> humans then
        return jsonb_build_object('error', 'result_invalid');
    end if;

    for i in 1..humans loop
        team_humans[seats[i] % 2 + 1] := team_humans[seats[i] % 2 + 1] + 1;
        prof_exists := exists (select 1 from public.profiles p where p.id = users[i]);
        user_anon := dominonline_private.is_user_anonymous(users[i]);
        has_profile := has_profile || prof_exists;
        is_anon := is_anon || user_anon;
        if user_anon then
            has_any_anon := true;
        end if;
        if prof_exists and not user_anon then
            eligible_users := eligible_users || users[i];
            rated_users := rated_users || users[i];
            rated_seats := rated_seats || seats[i];
            rated_team_humans[seats[i] % 2 + 1] := rated_team_humans[seats[i] % 2 + 1] + 1;
        end if;
    end loop;

    -- friends_vs_bots: all humans on one team, the other team is all bots.
    if match_mode = 'friends_vs_bots' and team_humans[1] > 0 and team_humans[2] > 0 then
        return jsonb_build_object('error', 'result_invalid');
    end if;

    -- M2: Any anonymous player makes the whole match unrated; deleted players are skipped.
    is_rated := (not has_any_anon) and rated_team_humans[1] > 0 and rated_team_humans[2] > 0;

    if is_rated then
        insert into public.player_ratings(user_id) select unnest(rated_users) on conflict do nothing;
        perform 1 from public.player_ratings r where r.user_id = any(rated_users) order by r.user_id for update;
        for i in 1..cardinality(rated_users) loop
            team_sum[rated_seats[i] % 2 + 1] := team_sum[rated_seats[i] % 2 + 1]
                + (select r.rating from public.player_ratings r where r.user_id = rated_users[i]);
        end loop;
        team_rating := array[team_sum[1] / rated_team_humans[1], team_sum[2] / rated_team_humans[2]];
        expected_team0 := 1 / (1 + power(10::numeric, (team_rating[2] - team_rating[1]) / 400));
        for i in 1..cardinality(rated_users) loop
            select r.* into row_before from public.player_ratings r where r.user_id = rated_users[i];
            k := case when row_before.matches < 10 then 48 else 32 end;
            delta := round(k * ((case when rated_seats[i] % 2 = winner then 1 else 0 end)
                     - (case when rated_seats[i] % 2 = 0 then expected_team0 else 1 - expected_team0 end)));
            update public.player_ratings r
            set rating = greatest(0, least(5000, r.rating + delta)), matches = r.matches + 1,
                wins = r.wins + (case when rated_seats[i] % 2 = winner then 1 else 0 end), updated_at = now()
            where r.user_id = rated_users[i];
            changes := changes || jsonb_build_object('user_id', rated_users[i], 'before', row_before.rating,
                'after', greatest(0, least(5000, row_before.rating + delta)));
        end loop;
    end if;

    is_rewarded := humans >= 2;
    if is_rewarded and match_mode = 'friends_vs_bots' then
        if cardinality(eligible_users) > 0 then
            perform 1 from public.profiles p where p.id = any(eligible_users) order by p.id for update;
        end if;
        day_start := dominonline_private.baku_today()::timestamp at time zone 'Asia/Baku';
        for i in 1..humans loop
            if not has_profile[i] or is_anon[i] then
                unpaid_users := unpaid_users || to_jsonb(users[i]);
                continue;
            end if;
            event_id := null;
            if dominonline_private.daily_paid_matches(users[i], day_start) < 15 then
                event_id := dominonline_private.register_match_reward(users[i], match_uuid, 'online',
                    case when seats[i] % 2 = winner then 'online_match_win' else 'online_match_complete' end);
                if event_id is not null then
                    paid_users := paid_users || to_jsonb(users[i]);
                else
                    unpaid_users := unpaid_users || to_jsonb(users[i]);
                end if;
            else
                unpaid_users := unpaid_users || to_jsonb(users[i]);
            end if;
            insert into dominonline_private.fvb_match_players(match_id, user_id, seat, won, paid, reward_event_id)
            values (match_uuid, users[i], seats[i], seats[i] % 2 = winner, event_id is not null, event_id);
        end loop;
        is_rewarded := jsonb_array_length(paid_users) > 0;
    elsif is_rewarded then
        for i in 1..humans loop
            if not has_profile[i] or is_anon[i] then
                unpaid_users := unpaid_users || to_jsonb(users[i]);
                continue;
            end if;
            event_id := dominonline_private.register_match_reward(users[i], match_uuid, 'online',
                case when seats[i] % 2 = winner then 'online_match_win' else 'online_match_complete' end);
            if event_id is not null then
                paid_users := paid_users || to_jsonb(users[i]);
            else
                unpaid_users := unpaid_users || to_jsonb(users[i]);
            end if;
        end loop;
        is_rewarded := jsonb_array_length(paid_users) > 0;
    else
        -- Solo human + 3 bots: still list anonymous/deleted seats in unpaid_users for transparency.
        for i in 1..humans loop
            if not has_profile[i] or is_anon[i] then
                unpaid_users := unpaid_users || to_jsonb(users[i]);
            end if;
        end loop;
    end if;

    insert into dominonline_private.online_match_results(match_id, finalization_id, winner_team, rating_changes, completed_at,
        bot_seats, rated, rewarded, mode)
    values (match_uuid, p_result->>'finalizationId', winner, changes,
            to_timestamp((p_result->>'completedAt')::numeric / 1000), bots, is_rated, is_rewarded, match_mode);

    insert into dominonline_private.online_match_participants(match_id, user_id, team, won)
    select match_uuid, users[n], (seats[n] % 2)::smallint, seats[n] % 2 = winner
    from generate_subscripts(users, 1) n;

    if match_mode = 'friends_vs_bots' then
        return jsonb_build_object('recorded', true, 'match_id', match_uuid, 'mode', match_mode, 'rating_changes', changes,
            'bot_seats', to_jsonb(bots), 'rated', is_rated, 'rewarded', is_rewarded,
            'paid_users', paid_users, 'unpaid_users', unpaid_users, 'daily_paid_limit', 15);
    end if;
    return jsonb_build_object('recorded', true, 'match_id', match_uuid, 'rating_changes', changes,
        'bot_seats', to_jsonb(bots), 'rated', is_rated, 'rewarded', is_rewarded,
        'unpaid_users', unpaid_users);
end;
$$;

create function public.get_friend_rivalries()
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
    result jsonb;
begin
    if caller is null then raise exception 'unauthenticated'; end if;
    select coalesce(jsonb_agg(to_jsonb(r) order by r.friend_id), '[]'::jsonb) into result
    from (
        select other.user_id as friend_id,
            count(*) filter (where mine.team <> other.team and mine.won) as my_wins,
            count(*) filter (where mine.team <> other.team and other.won) as their_wins,
            count(*) filter (where mine.team = other.team) as together_games,
            count(*) filter (where mine.team = other.team and mine.won) as together_wins
        from dominonline_private.online_match_participants mine
        join dominonline_private.online_match_participants other
            on other.match_id = mine.match_id and other.user_id <> caller
        where mine.user_id = caller
            and exists (select 1 from public.friendships f where f.status = 'accepted'
                and ((f.requester = caller and f.addressee = other.user_id)
                    or (f.addressee = caller and f.requester = other.user_id)))
        group by other.user_id
    ) r;
    return result;
end;
$$;
revoke all on function public.get_friend_rivalries() from public, anon, authenticated, service_role;
grant execute on function public.get_friend_rivalries() to authenticated;

notify pgrst, 'reload schema';
commit;
