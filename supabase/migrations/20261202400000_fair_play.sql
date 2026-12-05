-- "Ədalətli stol" (fair play, plan item 13).
--
-- The match Worker now forwards a `fairPlay` summary with every completed online result:
--   {v:1, durationMs, seats:[{seat, userId, autoPlays, manualPlays, awayMs, disconnects, leftAtEnd}]}
-- autoPlays = legal tiles the server played for the seat on the turn deadline (forced passes are not counted).
--
-- Verdicts (all thresholds live in dominonline_private.fair_play_config and can be tuned without a migration):
--   afk          autoPlays >= 6 AND autoPlays >= 75% of (autoPlays + manualPlays)        -> that player's reward withheld
--   left         leftAtEnd AND (awayMs >= 120 s OR awayMs >= 25% of the match)           -> that player's reward withheld
--   win trading  the same winners beat the same losers 3+ times in 7 days, and every one of
--                those losses had AFK/left evidence on the losing side                   -> winners' reward withheld, match unrated
--                (2 such matches only open a "watch" flag; nothing is withheld)
--   alt farming  a win-trading pattern where a loser account is < 14 days old with <= 20 online matches (label + severity)
-- Friends who simply play together a lot are never punished: every penalty needs behavioural evidence that a side
-- was not playing (auto-played turns or a socket gone for minutes). Co-occurrence alone is never evidence.
--
-- record_online_match_result is redefined as an EXACT copy of 20261201100000_friend_rivalry.sql plus marked
-- "-- fair play" lines. Participants are still inserted with one statement (clubs/season triggers keep working).
-- Missing or malformed fairPlay data never blocks or changes a result (fail-open, old Workers keep working).
begin;

create table dominonline_private.fair_play_config (
    id boolean primary key default true check (id),
    enforce boolean not null default true,          -- false = observe only: flags and stats, no withheld rewards
    afk_min_auto integer not null default 6,
    afk_ratio numeric not null default 0.75,
    left_min_away_ms bigint not null default 120000,
    left_match_share numeric not null default 0.25,
    trade_window interval not null default interval '7 days',
    trade_watch integer not null default 2,
    trade_enforce integer not null default 3,
    alt_account_age interval not null default interval '14 days',
    alt_max_matches integer not null default 20
);
insert into dominonline_private.fair_play_config default values;

-- One row per human seat of a tracked (fairPlay-carrying) online result.
create table dominonline_private.fair_play_match_stats (
    match_id uuid not null references dominonline_private.online_match_results(match_id) on delete cascade,
    user_id uuid not null references auth.users(id) on delete cascade,
    seat smallint not null check (seat between 0 and 3),
    team smallint not null check (team in (0, 1)),
    won boolean not null,
    auto_plays integer not null,
    manual_plays integer not null,
    away_ms bigint not null,
    disconnects integer not null,
    left_at_end boolean not null,
    afk boolean not null,
    left_match boolean not null,
    withheld text check (withheld in ('afk', 'left', 'win_trading')),
    recorded_at timestamptz not null default now(),
    primary key (match_id, user_id)
);
create index fair_play_match_stats_user on dominonline_private.fair_play_match_stats(user_id, recorded_at desc);

-- One row per tracked match with both teams' human sets (sorted), for the win-trading pattern.
create table dominonline_private.fair_play_matches (
    match_id uuid primary key references dominonline_private.online_match_results(match_id) on delete cascade,
    winners uuid[] not null,
    losers uuid[] not null,
    thrown boolean not null,
    duration_ms bigint not null,
    recorded_at timestamptz not null default now()
);
create index fair_play_matches_pair on dominonline_private.fair_play_matches(winners, losers, recorded_at desc);

create table dominonline_private.fair_play_flags (
    id bigint generated always as identity primary key,
    kind text not null check (kind in ('win_trading', 'alt_farming', 'afk_farming', 'rage_quit')),
    user_id uuid not null references auth.users(id) on delete cascade,
    group_key text not null,
    related_users uuid[] not null default '{}',
    severity smallint not null check (severity in (1, 2)),   -- 1 watch, 2 action taken
    hits integer not null default 1,
    last_match uuid,
    evidence jsonb not null default '{}',
    status text not null default 'open' check (status in ('open', 'dismissed', 'confirmed')),
    note text,
    reviewed_by uuid references auth.users(id) on delete set null,
    reviewed_at timestamptz,
    created_at timestamptz not null default now(),
    updated_at timestamptz not null default now()
);
create unique index fair_play_flags_open on dominonline_private.fair_play_flags(kind, user_id, group_key) where status = 'open';

alter table dominonline_private.fair_play_config enable row level security;
alter table dominonline_private.fair_play_match_stats enable row level security;
alter table dominonline_private.fair_play_matches enable row level security;
alter table dominonline_private.fair_play_flags enable row level security;
revoke all on dominonline_private.fair_play_config, dominonline_private.fair_play_match_stats,
    dominonline_private.fair_play_matches, dominonline_private.fair_play_flags from public, anon, authenticated, service_role;

create function dominonline_private.fair_play_flag(p_kind text, p_user uuid, p_group text, p_related uuid[],
    p_severity integer, p_match uuid, p_evidence jsonb)
returns void language plpgsql security definer set search_path = '' as $$
begin
    if not exists (select 1 from auth.users u where u.id = p_user) then return; end if;
    insert into dominonline_private.fair_play_flags(kind, user_id, group_key, related_users, severity, last_match, evidence)
    values (p_kind, p_user, p_group, p_related, p_severity, p_match, p_evidence)
    on conflict (kind, user_id, group_key) where status = 'open' do update
        set hits = dominonline_private.fair_play_flags.hits + 1,
            severity = greatest(dominonline_private.fair_play_flags.severity, excluded.severity),
            last_match = excluded.last_match, evidence = excluded.evidence, updated_at = now();
end;
$$;

-- Pure read + flag side effects; returns
--   {valid, withheld:{userId: reason}, unrated, stats:[...], winners, losers, thrown, duration_ms}
create function dominonline_private.fair_play_verdict(p_match uuid, p_fp jsonb, p_users uuid[], p_seats integer[],
    p_winner integer, p_mode text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    cfg dominonline_private.fair_play_config;
    entry jsonb;
    idx integer;
    seat_no integer;
    auto_n bigint; manual_n bigint; away bigint; disc bigint; left_end boolean;
    duration bigint;
    is_afk boolean; is_left boolean;
    stats jsonb := '[]'::jsonb;
    withheld jsonb := '{}'::jsonb;
    seen integer[] := '{}';
    win_set uuid[]; lose_set uuid[];
    loser_threw boolean := false;
    prior integer;
    pattern integer;
    young boolean;
    kind text;
    grp text;
    u uuid;
    unrated boolean := false;
    num_ok text := '^[0-9]{1,15}$';
begin
    select c.* into cfg from dominonline_private.fair_play_config c;
    if p_fp is null or jsonb_typeof(p_fp) <> 'object' or jsonb_typeof(p_fp->'seats') <> 'array'
       or jsonb_array_length(p_fp->'seats') > 4 or coalesce(p_fp->>'durationMs', '') !~ num_ok
       or cfg is null then
        return jsonb_build_object('valid', false);
    end if;
    duration := (p_fp->>'durationMs')::bigint;
    for entry in select * from jsonb_array_elements(p_fp->'seats') loop
        if jsonb_typeof(entry) <> 'object' or coalesce(entry->>'seat', '') !~ '^[0-3]$'
           or coalesce(entry->>'autoPlays', '') !~ num_ok or coalesce(entry->>'manualPlays', '') !~ num_ok
           or coalesce(entry->>'awayMs', '') !~ num_ok or coalesce(entry->>'disconnects', '') !~ num_ok
           or jsonb_typeof(entry->'leftAtEnd') <> 'boolean' then
            return jsonb_build_object('valid', false);
        end if;
        seat_no := (entry->>'seat')::integer;
        idx := array_position(p_seats, seat_no);
        if idx is null or seat_no = any(seen) or (entry->>'userId') is distinct from p_users[idx]::text then
            return jsonb_build_object('valid', false);
        end if;
        seen := seen || seat_no;
        auto_n := (entry->>'autoPlays')::bigint; manual_n := (entry->>'manualPlays')::bigint;
        away := (entry->>'awayMs')::bigint; disc := (entry->>'disconnects')::bigint;
        left_end := (entry->>'leftAtEnd')::boolean;
        is_afk := auto_n >= cfg.afk_min_auto and auto_n >= cfg.afk_ratio * (auto_n + manual_n);
        is_left := left_end and (away >= cfg.left_min_away_ms or (duration > 0 and away >= cfg.left_match_share * duration));
        stats := stats || jsonb_build_object('user_id', p_users[idx], 'seat', seat_no, 'team', seat_no % 2,
            'won', seat_no % 2 = p_winner, 'auto_plays', least(auto_n, 2000000000), 'manual_plays', least(manual_n, 2000000000),
            'away_ms', away, 'disconnects', least(disc, 2000000000), 'left_at_end', left_end, 'afk', is_afk, 'left', is_left);
        if is_left then withheld := withheld || jsonb_build_object(p_users[idx]::text, 'left');
        elsif is_afk then withheld := withheld || jsonb_build_object(p_users[idx]::text, 'afk'); end if;
        if (is_afk or is_left) and seat_no % 2 <> p_winner then loser_threw := true; end if;
    end loop;

    select coalesce(array_agg(p_users[i] order by p_users[i]), '{}') into win_set
        from generate_subscripts(p_users, 1) i where p_seats[i] % 2 = p_winner;
    select coalesce(array_agg(p_users[i] order by p_users[i]), '{}') into lose_set
        from generate_subscripts(p_users, 1) i where p_seats[i] % 2 <> p_winner;

    -- Win trading: needs human winners AND human losers, and the losing side must have thrown this match.
    if p_mode = 'online' and cardinality(win_set) > 0 and cardinality(lose_set) > 0 and loser_threw then
        select count(*) into prior from dominonline_private.fair_play_matches f
            where f.winners = win_set and f.losers = lose_set and f.thrown
              and f.recorded_at > now() - cfg.trade_window and f.match_id <> p_match;
        pattern := prior + 1;
        if pattern >= cfg.trade_watch then
            young := exists (select 1 from auth.users au where au.id = any(lose_set)
                and au.created_at > now() - cfg.alt_account_age
                and (select count(*) from dominonline_private.online_match_participants op where op.user_id = au.id) <= cfg.alt_max_matches);
            kind := case when young then 'alt_farming' else 'win_trading' end;
            grp := array_to_string(win_set, ',') || '>' || array_to_string(lose_set, ',');
            foreach u in array win_set || lose_set loop
                perform dominonline_private.fair_play_flag(kind, u, grp, win_set || lose_set,
                    case when pattern >= cfg.trade_enforce then 2 else 1 end, p_match,
                    jsonb_build_object('thrown_losses_7d', pattern, 'winners', win_set, 'losers', lose_set, 'young_loser', young));
            end loop;
            if pattern >= cfg.trade_enforce then
                unrated := true;
                foreach u in array win_set loop
                    if not withheld ? u::text then withheld := withheld || jsonb_build_object(u::text, 'win_trading'); end if;
                end loop;
            end if;
        end if;
    end if;

    if not cfg.enforce then
        return jsonb_build_object('valid', true, 'withheld', '{}'::jsonb, 'would_withhold', withheld, 'unrated', false,
            'stats', stats, 'winners', win_set, 'losers', lose_set, 'thrown', loser_threw, 'duration_ms', duration);
    end if;
    return jsonb_build_object('valid', true, 'withheld', withheld, 'unrated', unrated, 'stats', stats,
        'winners', win_set, 'losers', lose_set, 'thrown', loser_threw, 'duration_ms', duration);
end;
$$;

-- Persists a valid verdict after the result row exists, then opens repeat-offender watch flags.
create function dominonline_private.fair_play_store(p_match uuid, p_verdict jsonb)
returns void language plpgsql security definer set search_path = '' as $$
declare
    s jsonb;
    target uuid;
    bad integer;
    reason text;
begin
    if p_verdict is null or not coalesce((p_verdict->>'valid')::boolean, false) then return; end if;
    insert into dominonline_private.fair_play_matches(match_id, winners, losers, thrown, duration_ms)
    values (p_match, array(select jsonb_array_elements_text(p_verdict->'winners')::uuid),
        array(select jsonb_array_elements_text(p_verdict->'losers')::uuid),
        (p_verdict->>'thrown')::boolean, (p_verdict->>'duration_ms')::bigint)
    on conflict do nothing;
    for s in select * from jsonb_array_elements(p_verdict->'stats') loop
        target := (s->>'user_id')::uuid;
        continue when not exists (select 1 from auth.users u where u.id = target);
        reason := coalesce(p_verdict->'withheld'->>target::text, p_verdict->'would_withhold'->>target::text);
        insert into dominonline_private.fair_play_match_stats(match_id, user_id, seat, team, won, auto_plays, manual_plays,
            away_ms, disconnects, left_at_end, afk, left_match, withheld)
        values (p_match, target, (s->>'seat')::smallint, (s->>'team')::smallint, (s->>'won')::boolean,
            (s->>'auto_plays')::integer, (s->>'manual_plays')::integer, (s->>'away_ms')::bigint,
            (s->>'disconnects')::integer, (s->>'left_at_end')::boolean, (s->>'afk')::boolean, (s->>'left')::boolean,
            case when p_verdict->'withheld' ? target::text then reason end)
        on conflict do nothing;
        if (s->>'afk')::boolean then
            select count(*) filter (where x.afk) into bad from (select st.afk from dominonline_private.fair_play_match_stats st
                where st.user_id = target order by st.recorded_at desc limit 10) x;
            if bad >= 3 then
                perform dominonline_private.fair_play_flag('afk_farming', target, 'self', '{}', 1, p_match,
                    jsonb_build_object('afk_in_last_10', bad));
            end if;
        end if;
        if (s->>'left')::boolean then
            select count(*) filter (where x.left_match) into bad from (select st.left_match from dominonline_private.fair_play_match_stats st
                where st.user_id = target order by st.recorded_at desc limit 20) x;
            if bad >= 3 then
                perform dominonline_private.fair_play_flag('rage_quit', target, 'self', '{}', 1, p_match,
                    jsonb_build_object('left_in_last_20', bad));
            end if;
        end if;
    end loop;
end;
$$;

-- Reliability over the last 30 tracked matches (90 days). Only tracked matches count, so nobody starts "unreliable".
create function dominonline_private.fair_play_reliability(p_user uuid)
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    tracked integer;
    bad integer;
    lefts integer;
    afks integer;
    clean integer;
begin
    select count(*), count(*) filter (where x.afk or x.left_match), count(*) filter (where x.left_match),
           count(*) filter (where x.afk and not x.left_match)
      into tracked, bad, lefts, afks
      from (select st.afk, st.left_match from dominonline_private.fair_play_match_stats st
            where st.user_id = p_user and st.recorded_at > now() - interval '90 days'
            order by st.recorded_at desc limit 30) x;
    clean := case when tracked > 0 then round(100.0 * (tracked - bad) / tracked)::integer end;
    return jsonb_build_object('tracked', tracked, 'left', lefts, 'afk', afks, 'clean_pct', clean,
        'tier', case when tracked < 5 then 'new'
                     when bad >= 3 and clean < 75 then 'low'
                     when tracked >= 10 and clean >= 90 then 'good'
                     else 'normal' end);
end;
$$;

-- Lobby/profile badges: tier only plus clean percentage, never per-match details. At most 8 users.
create function public.get_fair_play_badges(p_users uuid[])
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    result jsonb;
begin
    if auth.uid() is null then raise exception 'unauthenticated'; end if;
    if p_users is null or cardinality(p_users) > 8 then raise exception 'invalid_users'; end if;
    select coalesce(jsonb_agg(jsonb_build_object('user_id', u, 'tier', r->>'tier',
            'clean_pct', case when r->>'tier' = 'new' then null else r->'clean_pct' end) order by u), '[]'::jsonb)
      into result
      from (select distinct u from unnest(p_users) u where u is not null) d,
           lateral (select dominonline_private.fair_play_reliability(d.u) r) z;
    return result;
end;
$$;

-- The caller's own record, including how many matches were not rewarded and why.
create function public.get_my_fair_play()
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
begin
    if caller is null then raise exception 'unauthenticated'; end if;
    return dominonline_private.fair_play_reliability(caller) || jsonb_build_object(
        'withheld_30d', (select count(*) from dominonline_private.fair_play_match_stats st
            where st.user_id = caller and st.withheld is not null and st.recorded_at > now() - interval '30 days'),
        'last_withheld', (select st.withheld from dominonline_private.fair_play_match_stats st
            where st.user_id = caller and st.withheld is not null order by st.recorded_at desc limit 1));
end;
$$;

-- Worker quick play preference (service_role only): "new" players count as "normal".
create function public.get_quickplay_reliability(p_user uuid)
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    tier text := dominonline_private.fair_play_reliability(p_user)->>'tier';
begin
    return jsonb_build_object('tier', case when tier in ('good', 'low') then tier else 'normal' end);
end;
$$;

create function dominonline_private.admin_list_fair_play_flags(p_status text, p_limit integer)
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    result jsonb;
begin
    perform dominonline_private.require_admin();
    if coalesce(p_status, 'open') not in ('open', 'dismissed', 'confirmed') then raise exception 'invalid_status'; end if;
    select coalesce(jsonb_agg(to_jsonb(x) order by x.severity desc, x.updated_at desc), '[]'::jsonb) into result
    from (
        select f.id, f.kind, f.user_id, p.username, p.display_name, f.related_users, f.severity, f.hits, f.last_match,
               f.evidence, f.status, f.note, f.created_at, f.updated_at,
               dominonline_private.fair_play_reliability(f.user_id) as reliability
        from dominonline_private.fair_play_flags f left join public.profiles p on p.id = f.user_id
        where f.status = coalesce(p_status, 'open')
        order by f.severity desc, f.updated_at desc
        limit greatest(1, least(coalesce(p_limit, 50), 200))
    ) x;
    return result;
end;
$$;

create function dominonline_private.admin_review_fair_play_flag(p_flag bigint, p_status text, p_note text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    actor uuid := dominonline_private.require_admin();
begin
    if p_status not in ('dismissed', 'confirmed') then raise exception 'invalid_status'; end if;
    update dominonline_private.fair_play_flags f
       set status = p_status, note = left(nullif(btrim(coalesce(p_note, '')), ''), 300), reviewed_by = actor,
           reviewed_at = now(), updated_at = now()
     where f.id = p_flag and f.status = 'open';
    if not found then return jsonb_build_object('error', 'flag_not_open'); end if;
    return jsonb_build_object('ok', true);
end;
$$;

-- Observe-only switch for the owner if false positives ever show up.
create function dominonline_private.admin_set_fair_play_enforce(p_enforce boolean)
returns jsonb language plpgsql security definer set search_path = '' as $$
begin
    perform dominonline_private.require_admin();
    if p_enforce is null then raise exception 'invalid_value'; end if;
    update dominonline_private.fair_play_config set enforce = p_enforce;
    return jsonb_build_object('ok', true, 'enforce', p_enforce);
end;
$$;

create function public.admin_list_fair_play_flags(p_status text default 'open', p_limit integer default 50) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.admin_list_fair_play_flags(p_status, p_limit); $$;
create function public.admin_review_fair_play_flag(p_flag bigint, p_status text, p_note text default null) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_review_fair_play_flag(p_flag, p_status, p_note); $$;
create function public.admin_set_fair_play_enforce(p_enforce boolean) returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.admin_set_fair_play_enforce(p_enforce); $$;

revoke all on function dominonline_private.fair_play_flag(text, uuid, text, uuid[], integer, uuid, jsonb),
    dominonline_private.fair_play_verdict(uuid, jsonb, uuid[], integer[], integer, text),
    dominonline_private.fair_play_store(uuid, jsonb), dominonline_private.fair_play_reliability(uuid),
    dominonline_private.admin_list_fair_play_flags(text, integer), dominonline_private.admin_review_fair_play_flag(bigint, text, text),
    dominonline_private.admin_set_fair_play_enforce(boolean),
    public.get_fair_play_badges(uuid[]), public.get_my_fair_play(), public.get_quickplay_reliability(uuid),
    public.admin_list_fair_play_flags(text, integer), public.admin_review_fair_play_flag(bigint, text, text),
    public.admin_set_fair_play_enforce(boolean)
    from public, anon, authenticated, service_role;
grant execute on function public.get_fair_play_badges(uuid[]), public.get_my_fair_play() to authenticated;
grant execute on function public.get_quickplay_reliability(uuid) to service_role;
-- Admin wrappers follow the existing moderation pattern: the private body re-checks the admin role.
grant execute on function dominonline_private.admin_list_fair_play_flags(text, integer),
    dominonline_private.admin_review_fair_play_flag(bigint, text, text), dominonline_private.admin_set_fair_play_enforce(boolean),
    public.admin_list_fair_play_flags(text, integer), public.admin_review_fair_play_flag(bigint, text, text),
    public.admin_set_fair_play_enforce(boolean)
    to authenticated;

-- EXACT copy of the latest recorder (20261201100000_friend_rivalry.sql) plus the lines marked "-- fair play".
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
    fp_verdict jsonb := '{}'::jsonb; -- fair play
    fp_extra jsonb := '{}'::jsonb; -- fair play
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

    -- fair play: verdict from the Worker telemetry; a failure never blocks or changes the result.
    begin
        fp_verdict := coalesce(dominonline_private.fair_play_verdict(match_uuid, p_result->'fairPlay', users, seats, winner, match_mode), '{}'::jsonb);
    exception when others then
        fp_verdict := '{}'::jsonb;
    end;

    -- M2: Any anonymous player makes the whole match unrated; deleted players are skipped.
    is_rated := (not has_any_anon) and rated_team_humans[1] > 0 and rated_team_humans[2] > 0
        and not coalesce((fp_verdict->>'unrated')::boolean, false); -- fair play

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
            if dominonline_private.daily_paid_matches(users[i], day_start) < 15
               and not coalesce(fp_verdict->'withheld' ? users[i]::text, false) then -- fair play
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
            if coalesce(fp_verdict->'withheld' ? users[i]::text, false) then -- fair play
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

    begin -- fair play
        perform dominonline_private.fair_play_store(match_uuid, fp_verdict);
    exception when others then
        null;
    end;
    if jsonb_typeof(fp_verdict->'withheld') = 'object' and fp_verdict->'withheld' <> '{}'::jsonb then -- fair play
        fp_extra := jsonb_build_object('fair_play_withheld', fp_verdict->'withheld');
    end if;

    if match_mode = 'friends_vs_bots' then
        return jsonb_build_object('recorded', true, 'match_id', match_uuid, 'mode', match_mode, 'rating_changes', changes,
            'bot_seats', to_jsonb(bots), 'rated', is_rated, 'rewarded', is_rewarded,
            'paid_users', paid_users, 'unpaid_users', unpaid_users, 'daily_paid_limit', 15) || fp_extra; -- fair play
    end if;
    return jsonb_build_object('recorded', true, 'match_id', match_uuid, 'rating_changes', changes,
        'bot_seats', to_jsonb(bots), 'rated', is_rated, 'rewarded', is_rewarded,
        'unpaid_users', unpaid_users) || fp_extra; -- fair play
end;
$$;

notify pgrst, 'reload schema';
commit;
