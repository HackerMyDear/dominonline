-- Wave 5 / O11: "friends vs bots" (2 friends on one team against 2 server bots) shares the
-- offline daily paid limit: 15 paid matches per player per Baku day, offline and friends_vs_bots
-- together. O9 still applies: 2 humans on one team -> coins, no rating.
--
-- record_online_match_result(p_result jsonb) keeps its signature. New optional field:
--   "mode": "friends_vs_bots"   (absent / null / "online" = the old flow, unchanged)
-- A friends_vs_bots payload must have bot_seats, and every human must sit on the same team
-- (otherwise result_invalid). For each human (when there are 2+):
--   * under the shared limit: reward event as before (online rules, 5 coins) and the match
--     uses one of today's 15 paid slots;
--   * at or over the limit: no reward event (no coins, no XP); the match is still recorded and
--     still counts toward achievements and daily tasks, like an unpaid offline match.
-- finish_offline_match now counts friends_vs_bots paid matches in its limit too.
-- Quick Play matches (bot_seats without mode) are not limited: their partners are strangers.
begin;

alter table dominonline_private.online_match_results
    add column mode text not null default 'online' check (mode in ('online', 'friends_vs_bots'));

create table dominonline_private.fvb_match_players (
    match_id uuid not null,
    user_id uuid not null references public.profiles(id) on delete cascade,
    seat integer not null check (seat between 0 and 3),
    won boolean not null,
    paid boolean not null,
    reward_event_id uuid references public.match_reward_events(id) on delete set null,
    recorded_at timestamptz not null default clock_timestamp(),
    primary key (match_id, user_id)
);
create index fvb_match_players_user_day on dominonline_private.fvb_match_players(user_id, recorded_at);
alter table dominonline_private.fvb_match_players enable row level security;
revoke all on dominonline_private.fvb_match_players from public, anon, authenticated, service_role;

-- Shared counter: paid offline matches + paid friends_vs_bots matches since p_day_start.
create function dominonline_private.daily_paid_matches(p_user uuid, p_day_start timestamptz)
returns integer language sql stable security invoker set search_path = '' as $$
    select ((select count(*) from dominonline_private.offline_matches o
             where o.user_id = p_user and o.rewarded and o.finished_at >= p_day_start)
          + (select count(*) from dominonline_private.fvb_match_players f
             where f.user_id = p_user and f.paid and f.recorded_at >= p_day_start))::integer;
$$;
revoke all on function dominonline_private.daily_paid_matches(uuid, timestamptz) from public, anon, authenticated, service_role;

create or replace function public.finish_offline_match(p_match uuid, p_won boolean)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    m dominonline_private.offline_matches;
    finished_now timestamptz;
    day_start timestamptz;
    paid_today integer;
    event_id uuid;
begin
    if caller is null then return jsonb_build_object('error', 'offline_auth_required'); end if;
    if p_match is null or p_won is null then return jsonb_build_object('error', 'offline_match_invalid'); end if;
    -- Lock order: profile, then match (begin_offline_match, apply_coins and friends_vs_bots
    -- results lock the profile too).
    perform 1 from public.profiles p where p.id = caller for update;
    select * into m from dominonline_private.offline_matches x where x.id = p_match for update;
    if m.id is null or m.user_id <> caller then return jsonb_build_object('error', 'offline_match_not_found'); end if;
    if m.status = 'finished' then
        return jsonb_build_object('finished', true, 'duplicate', true, 'match_id', m.id, 'won', m.won,
            'rewarded', m.rewarded, 'reward_event_id', m.reward_event_id);
    end if;
    if m.status = 'cancelled' then return jsonb_build_object('error', 'offline_match_cancelled'); end if;
    finished_now := clock_timestamp();
    if m.status = 'expired' or finished_now - m.started_at > interval '2 hours' then
        update dominonline_private.offline_matches x set status = 'expired' where x.id = m.id;
        return jsonb_build_object('error', 'offline_match_expired');
    end if;
    if finished_now - m.started_at < interval '3 minutes' then
        return jsonb_build_object('error', 'offline_match_too_short',
            'seconds_left', ceil(extract(epoch from (m.started_at + interval '3 minutes' - finished_now)))::integer);
    end if;
    day_start := dominonline_private.baku_today()::timestamp at time zone 'Asia/Baku';
    paid_today := dominonline_private.daily_paid_matches(caller, day_start);
    if paid_today < 15 then
        event_id := dominonline_private.register_match_reward(caller, m.id, 'vs_computer', 'vs_computer_complete');
    end if;
    update dominonline_private.offline_matches x
    set status = 'finished', finished_at = finished_now, won = p_won,
        rewarded = event_id is not null, reward_event_id = event_id
    where x.id = m.id;
    return jsonb_build_object('finished', true, 'duplicate', false, 'match_id', m.id, 'won', p_won,
        'rewarded', event_id is not null, 'reward_event_id', event_id,
        'paid_today', paid_today + case when event_id is null then 0 else 1 end, 'daily_paid_limit', 15);
end;
$$;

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
    player jsonb;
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
    day_start timestamptz;
    event_id uuid;
    paid_users jsonb := '[]'::jsonb;
    unpaid_users jsonb := '[]'::jsonb;
    i integer;
begin
    if match_hex is null or match_hex !~ '^[0-9a-f]{32}$'
       or p_result->>'finalizationId' is distinct from match_hex || ':final:v1'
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
    end loop;
    -- friends_vs_bots: all humans on one team, the other team is all bots.
    if match_mode = 'friends_vs_bots' and team_humans[1] > 0 and team_humans[2] > 0 then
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
    if is_rewarded and match_mode = 'friends_vs_bots' then
        -- Same lock as finish_offline_match: the profile row guards the shared daily counter.
        perform 1 from public.profiles p where p.id = any(users) order by p.id for update;
        day_start := dominonline_private.baku_today()::timestamp at time zone 'Asia/Baku';
        for i in 1..humans loop
            event_id := null;
            if dominonline_private.daily_paid_matches(users[i], day_start) < 15 then
                event_id := dominonline_private.register_match_reward(users[i], match_uuid, 'online',
                    case when seats[i] % 2 = winner then 'online_match_win' else 'online_match_complete' end);
                paid_users := paid_users || to_jsonb(users[i]);
            else
                unpaid_users := unpaid_users || to_jsonb(users[i]);
            end if;
            insert into dominonline_private.fvb_match_players(match_id, user_id, seat, won, paid, reward_event_id)
            values (match_uuid, users[i], seats[i], seats[i] % 2 = winner, event_id is not null, event_id);
        end loop;
        is_rewarded := jsonb_array_length(paid_users) > 0;
    elsif is_rewarded then
        for i in 1..humans loop
            perform dominonline_private.register_match_reward(users[i], match_uuid, 'online',
                case when seats[i] % 2 = winner then 'online_match_win' else 'online_match_complete' end);
        end loop;
    end if;
    insert into dominonline_private.online_match_results(match_id, finalization_id, winner_team, rating_changes, completed_at,
        bot_seats, rated, rewarded, mode)
    values (match_uuid, p_result->>'finalizationId', winner, changes,
            to_timestamp((p_result->>'completedAt')::numeric / 1000), bots, is_rated, is_rewarded, match_mode);
    if match_mode = 'friends_vs_bots' then
        return jsonb_build_object('recorded', true, 'match_id', match_uuid, 'mode', match_mode, 'rating_changes', changes,
            'bot_seats', to_jsonb(bots), 'rated', is_rated, 'rewarded', is_rewarded,
            'paid_users', paid_users, 'unpaid_users', unpaid_users, 'daily_paid_limit', 15);
    end if;
    return jsonb_build_object('recorded', true, 'match_id', match_uuid, 'rating_changes', changes,
        'bot_seats', to_jsonb(bots), 'rated', is_rated, 'rewarded', is_rewarded);
end;
$$;

-- Unpaid friends_vs_bots matches still count toward achievements and daily tasks (paid ones are
-- already counted through their online reward event).
create or replace function dominonline_private.completed_play_record(p_user uuid, p_since timestamptz default null,
    p_online_only boolean default false)
returns table(matches bigint, wins bigint)
language sql stable security invoker set search_path = '' as $$
    select sum(x.matches)::bigint, sum(x.wins)::bigint from (
        select count(*) as matches,
               count(*) filter (where e.xp_rule_source in ('online_match_win', 'tournament_win')) as wins
        from public.match_reward_events e
        where e.user_id = p_user and (e.mode = 'online' or (e.mode = 'tournament' and not p_online_only))
          and (p_since is null or e.created_at >= p_since)
        union all
        select count(*), count(*) filter (where o.won)
        from dominonline_private.offline_matches o
        where o.user_id = p_user and o.status = 'finished' and not p_online_only
          and (p_since is null or o.finished_at >= p_since)
        union all
        select count(*), count(*) filter (where f.won)
        from dominonline_private.fvb_match_players f
        where f.user_id = p_user and not f.paid
          and (p_since is null or f.recorded_at >= p_since)) x;
$$;

notify pgrst, 'reload schema';
commit;
