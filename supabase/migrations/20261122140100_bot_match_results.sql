-- Wave 4 / O9: online results from matches with server bots (Quick Play fills empty seats).
-- record_online_match_result(p_result jsonb) keeps its signature and its old behaviour when the
-- payload has no bot_seats (the current Worker). New optional field:
--   "bot_seats": [seat, ...]  distinct integers 0..3, at most 3 (one human minimum).
--   Player entries on bot seats are ignored whatever their userId; every human seat needs
--   exactly one entry with a real profile.
-- Outcome:
--   * fewer than 2 humans: the result is recorded, nothing else (no rating, no reward events);
--   * 2+ humans: reward events (coins / XP) for humans only;
--   * rating moves only when both teams have at least one human, and only for humans; a team's
--     rating is the average of its humans. Two players teamed against two bots are not rated:
--     beating bots must not farm rating.
-- The gift gate (5 online matches, 20261122130300) counts only matches without bots, so two
-- alt accounts plus bots cannot open it; achievements and daily tasks still count them.
begin;

alter table dominonline_private.online_match_results
    add column bot_seats integer[] not null default '{}',
    add column rated boolean not null default true,
    add column rewarded boolean not null default true;

create or replace function public.record_online_match_result(p_result jsonb)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    match_hex text := p_result->>'matchId';
    match_uuid uuid;
    winner integer;
    bots integer[] := '{}';
    bots_raw jsonb := coalesce(p_result->'bot_seats', p_result->'botSeats');
    seats integer[] := '{}';
    users uuid[] := '{}';
    player jsonb;
    seat integer;
    team_sum numeric[] := array[0, 0];
    team_humans integer[] := array[0, 0];
    team_rating numeric[];
    expected_team0 numeric;
    row_before public.player_ratings;
    k numeric;
    delta integer;
    changes jsonb := '[]'::jsonb;
    humans integer;
    is_rated boolean;
    is_rewarded boolean;
    i integer;
begin
    if match_hex is null or match_hex !~ '^[0-9a-f]{32}$'
       or p_result->>'finalizationId' is distinct from match_hex || ':final:v1'
       or jsonb_typeof(p_result->'players') <> 'array'
       or (p_result->>'winner') not in ('0', '1')
       or jsonb_typeof(p_result->'completedAt') <> 'number' or (p_result->>'completedAt')::numeric <= 0 then
        return jsonb_build_object('error', 'result_invalid');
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
    if (select count(*) from public.profiles p where p.id = any(users)) <> humans then
        return jsonb_build_object('error', 'result_unknown_player');
    end if;
    match_uuid := (substr(match_hex, 1, 8) || '-' || substr(match_hex, 9, 4) || '-' || substr(match_hex, 13, 4) || '-'
                   || substr(match_hex, 17, 4) || '-' || substr(match_hex, 21, 12))::uuid;
    -- Serialises concurrent deliveries of the same match.
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended(match_hex, 0));
    if exists (select 1 from dominonline_private.online_match_results r where r.match_id = match_uuid) then
        return jsonb_build_object('duplicate', true);
    end if;

    for i in 1..humans loop
        team_humans[seats[i] % 2 + 1] := team_humans[seats[i] % 2 + 1] + 1;
    end loop;
    is_rewarded := humans >= 2;
    is_rated := team_humans[1] > 0 and team_humans[2] > 0;

    if is_rated then
        insert into public.player_ratings(user_id) select unnest(users) on conflict do nothing;
        perform 1 from public.player_ratings r where r.user_id = any(users) order by r.user_id for update;
        for i in 1..humans loop
            team_sum[seats[i] % 2 + 1] := team_sum[seats[i] % 2 + 1]
                + (select r.rating from public.player_ratings r where r.user_id = users[i]);
        end loop;
        team_rating := array[team_sum[1] / team_humans[1], team_sum[2] / team_humans[2]];
        expected_team0 := 1 / (1 + power(10::numeric, (team_rating[2] - team_rating[1]) / 400));
        for i in 1..humans loop
            select r.* into row_before from public.player_ratings r where r.user_id = users[i];
            -- New players settle faster.
            k := case when row_before.matches < 10 then 48 else 32 end;
            delta := round(k * ((case when seats[i] % 2 = winner then 1 else 0 end)
                     - (case when seats[i] % 2 = 0 then expected_team0 else 1 - expected_team0 end)));
            update public.player_ratings r
            set rating = greatest(0, least(5000, r.rating + delta)), matches = r.matches + 1,
                wins = r.wins + (case when seats[i] % 2 = winner then 1 else 0 end), updated_at = now()
            where r.user_id = users[i];
            changes := changes || jsonb_build_object('user_id', users[i], 'before', row_before.rating,
                'after', greatest(0, least(5000, row_before.rating + delta)));
        end loop;
    end if;
    if is_rewarded then
        for i in 1..humans loop
            perform dominonline_private.register_match_reward(users[i], match_uuid, 'online',
                case when seats[i] % 2 = winner then 'online_match_win' else 'online_match_complete' end);
        end loop;
    end if;
    insert into dominonline_private.online_match_results(match_id, finalization_id, winner_team, rating_changes, completed_at,
        bot_seats, rated, rewarded)
    values (match_uuid, p_result->>'finalizationId', winner, changes,
            to_timestamp((p_result->>'completedAt')::numeric / 1000), bots, is_rated, is_rewarded);
    return jsonb_build_object('recorded', true, 'match_id', match_uuid, 'rating_changes', changes,
        'bot_seats', to_jsonb(bots), 'rated', is_rated, 'rewarded', is_rewarded);
end;
$$;

-- Gift gate source: online matches without bots only.
create or replace function dominonline_private.online_play_record(p_user uuid, p_since timestamptz default null)
returns table(matches bigint, wins bigint)
language sql stable security invoker set search_path = '' as $$
    select count(*), count(*) filter (where e.xp_rule_source = 'online_match_win')
    from public.match_reward_events e
    where e.user_id = p_user and e.mode = 'online' and (p_since is null or e.created_at >= p_since)
      and not exists (select 1 from dominonline_private.online_match_results r
                      where r.match_id = e.match_id and cardinality(r.bot_seats) > 0);
$$;

notify pgrst, 'reload schema';
commit;
