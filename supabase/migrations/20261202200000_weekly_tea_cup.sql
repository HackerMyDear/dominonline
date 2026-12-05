-- Həftəsonu Çay Kuboku (OYUN_YENILIKLER_PLANI.md item 11): a free, recurring weekend 2x2 knockout cup
-- built on the existing tournament system (tournaments / teams / bracket v2 / operations / tournament_tick).
--
-- Every week, with nobody at the admin panel:
--   * Mon..Sat  the next cup exists as an open, visible tournament (metadata.weekly_cup = true). Entry is free.
--               Players join ALONE through the existing register_for_tournament RPC ("tək gəl, cütünü çayxana
--               tapar"), or as a ready pair through the existing team flow (create team / invite / register).
--   * Sat 19:50 Baku  registration closes. Solo players are paired strongest-with-newest into tea-named teams;
--               an odd last solo player is wait-listed and carried to next week's cup with priority.
--               Fewer than 2 teams (4 players): the cup is cancelled kindly and EVERY entrant is carried to
--               next week's cup (nobody has to sign up again). Otherwise the bracket shrinks to the entrants
--               (2 teams = one final, 3 = a bye ...) and the draw is random (team UUID order).
--   * Sat 20:00 Baku  the cup starts; every ready match gets a ready window (opens 5 min before, deadline +10,
--               grace +15). tournament_tick (unchanged) opens the game session when all four are ready.
--   * No-show:  after grace, the side with more ready players goes through by forfeit; a tie gets one second
--               call (a fresh window), then team A (higher draw slot) goes through so the cup always finishes.
--   * Final:    the existing advancement completes the cup and the existing reward finalizer grants the prizes.
-- Prizes are cosmetic and XP only (no coins, no entry fee): champion title + gold armudu glass, finalist badge,
-- participant badge. Regulars (played any earlier weekly cup) who have not joined yet get one push 2 hours before
-- the start (existing push outbox, kind tournament_start, existing quiet hours and daily limits).
--
-- Driver: dominonline_private.weekly_cup_tick_at(now) — pg_cron every minute as service_role, plus the Worker
-- fallback (TournamentHost.tournamentScheduler calls public.weekly_cup_tick when TOURNAMENT_TICK_FALLBACK=on).
-- Config: one row in dominonline_private.weekly_cup_config (day, time, size, enabled ...), SQL-editable.
begin;

-- Config -------------------------------------------------------------------------------------------------
create table dominonline_private.weekly_cup_config (
    id boolean primary key default true check (id),
    enabled boolean not null default true,
    cup_name text not null default 'Həftəsonu Çay Kuboku' check (char_length(cup_name) between 1 and 100),
    description text not null default 'Hər şənbə axşamı pulsuz 2x2 kubok. Tək gəl, cütünü çayxana tapar. Mükafat: titul, nişan və qızıl armudu stəkan.'
        check (char_length(description) <= 2000),
    start_dow integer not null default 6 check (start_dow between 0 and 6),          -- 6 = Saturday (Asia/Baku)
    start_time time not null default '20:00',
    close_before interval not null default '10 minutes' check (close_before >= '2 minutes' and close_before <= '2 hours'),
    reminder_before interval not null default '2 hours' check (reminder_before >= '15 minutes' and reminder_before <= '12 hours'),
    max_players integer not null default 32 check (max_players between 4 and 64 and max_players % 2 = 0),
    minimum_level integer not null default 1 check (minimum_level >= 1),
    updated_at timestamptz not null default now()
);
insert into dominonline_private.weekly_cup_config(id) values (true);
alter table dominonline_private.weekly_cup_config enable row level security;
revoke all on dominonline_private.weekly_cup_config from public, anon, authenticated, service_role;
grant select, update on dominonline_private.weekly_cup_config to service_role;

-- Cosmetic prizes (tournament-exclusive, never sold, never giftable) ----------------------------------------
insert into public.cosmetic_items(item_key, display_name, description, category, rarity, required_level,
    is_purchasable_with_coins, is_giftable, is_tournament_exclusive, sort_order, metadata) values
 ('title_cay_kuboku_cempionu', 'Çay Kubokunun Çempionu', 'Həftəsonu Çay Kubokunu qazananların titulu.',
  'title', 'legendary', 1, false, false, true, 90, '{"weekly_cup":true}'),
 ('badge_cay_kuboku_finalcisi', 'Kubok finalçısı', 'Həftəsonu Çay Kubokunun finalında oynadı.',
  'badge', 'epic', 1, false, false, true, 91, '{"weekly_cup":true}'),
 ('badge_cay_kuboku_istirakcisi', 'Çay kuboku iştirakçısı', 'Həftəsonu Çay Kubokunda masaya oturdu.',
  'badge', 'uncommon', 1, false, false, true, 92, '{"weekly_cup":true}'),
 ('drink_qizil_armudu', 'Qızıl armudu stəkan', 'Yalnız Çay Kubokunun çempionlarına verilən qızılı armudu stəkan.',
  'drink', 'legendary', 1, false, false, true, 29,
  '{"slot":"drink","mesh":"SM_TP_Drink_LemonTea","tint":"gold","weekly_cup":true}')
on conflict (item_key) do nothing;

-- Helpers -----------------------------------------------------------------------------------------------
create function dominonline_private.is_weekly_cup(p_tournament uuid) returns boolean
language sql stable security definer set search_path = '' as $$
    select coalesce((select t.metadata->>'weekly_cup' = 'true' from public.tournaments t where t.id = p_tournament), false);
$$;

-- The next cup start (Baku wall clock) whose registration is still open at p_now.
create function dominonline_private.weekly_cup_start_for(p_now timestamptz) returns timestamptz
language plpgsql stable security definer set search_path = '' as $$
declare
    c dominonline_private.weekly_cup_config;
    d date;
    s timestamptz;
begin
    select * into c from dominonline_private.weekly_cup_config where id;
    d := (p_now at time zone 'Asia/Baku')::date;
    d := d + ((c.start_dow - extract(dow from d)::integer + 7) % 7);
    s := (d + c.start_time) at time zone 'Asia/Baku';
    if s - c.close_before <= p_now then s := ((d + 7) + c.start_time) at time zone 'Asia/Baku'; end if;
    return s;
end;
$$;

-- Creates (idempotently) the cup whose registration is open at p_now. Returns its id.
create function dominonline_private.weekly_cup_ensure(p_now timestamptz) returns uuid
language plpgsql security definer set search_path = '' as $$
declare
    c dominonline_private.weekly_cup_config;
    s timestamptz;
    k text;
    tid uuid;
begin
    select * into c from dominonline_private.weekly_cup_config where id;
    if not found or not c.enabled then return null; end if;
    s := dominonline_private.weekly_cup_start_for(p_now);
    k := 'weekly_cup_' || to_char(s at time zone 'Asia/Baku', 'YYYYMMDD');
    select t.id into tid from public.tournaments t where t.tournament_key = k;
    if tid is not null then return tid; end if;
    insert into public.tournaments(tournament_key, name, description, status, format, team_mode,
        registration_start, registration_end, start_at, minimum_level, max_participants, entry_coin_cost,
        allow_withdrawal, refund_policy, is_visible, metadata,
        operations_enabled, check_in_required, check_in_mode, no_show_policy)
    values (k, c.cup_name, c.description, 'registration_open', 'single_elimination', 'team_2v2',
        least(p_now, clock_timestamp()), s - c.close_before, s, c.minimum_level, c.max_players, 0,
        true, 'none', true,
        jsonb_build_object('weekly_cup', true, 'mode', 'classic_2v2', 'prize', 'cosmetic_only',
            'local_start', to_char(s at time zone 'Asia/Baku', 'YYYY-MM-DD HH24:MI'), 'timezone', 'Asia/Baku'),
        true, false, 'team', 'auto_forfeit_after_grace')
    on conflict (tournament_key) do nothing
    returning id into tid;
    if tid is null then
        select t.id into tid from public.tournaments t where t.tournament_key = k;
        return tid;
    end if;
    insert into public.tournament_reward_definitions(tournament_id, placement_from, placement_to, xp_reward,
        cosmetic_item_id, title_reward, badge_key, metadata) values
     (tid, 1, 1, 150, (select i.id from public.cosmetic_items i where i.item_key = 'drink_qizil_armudu'),
      'title_cay_kuboku_cempionu', null, '{"weekly_cup":"champion"}'),
     (tid, 2, 2, 80, null, null, 'badge_cay_kuboku_finalcisi', '{"weekly_cup":"finalist"}'),
     (tid, 1, 1024, 40, null, null, 'badge_cay_kuboku_istirakcisi', '{"weekly_cup":"participant"}');
    insert into dominonline_private.tournament_admin_audit(tournament_id, actor_id, action, payload)
    values (tid, null, 'weekly_cup_created', jsonb_build_object('key', k, 'start_at', s));
    return tid;
end;
$$;

-- Puts a player into the next cup (carry-over / wait-list). 1 when added.
create function dominonline_private.weekly_cup_carry(p_next uuid, p_user uuid, p_from_key text, p_reason text)
returns integer language plpgsql security definer set search_path = '' as $$
declare n public.tournaments;
begin
    select * into n from public.tournaments t where t.id = p_next for update;
    if n.id is null or n.status <> 'registration_open' or p_user is null then return 0; end if;
    if dominonline_private.is_user_banned(p_user) or dominonline_private.is_user_anonymous(p_user) then return 0; end if;
    if exists (select 1 from public.tournament_participants p where p.tournament_id = n.id and p.user_id = p_user)
       or exists (select 1 from public.tournament_team_members m where m.tournament_id = n.id and m.user_id = p_user) then return 0; end if;
    if (select count(*) from public.tournament_participants p where p.tournament_id = n.id
        and p.registration_status not in ('withdrawn', 'disqualified')) >= n.max_participants then return 0; end if;
    insert into public.tournament_participants(tournament_id, user_id, metadata)
    values (n.id, p_user, jsonb_build_object('entry', 'solo', 'carried_over_from', p_from_key, 'carry_reason', p_reason));
    perform dominonline_private.ops_notify(p_user, n.id, 'tournament_registered', 'tournament', n.id,
        'weekly-carry:' || n.id || ':' || p_user, 'weekly_cup_carried_over:' || p_reason);
    return 1;
end;
$$;

-- Registration close: pair solo players, wait-list an odd one, cancel+carry when too few, else draw the bracket.
create function dominonline_private.weekly_cup_close(p_tournament uuid, p_now timestamptz) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    t public.tournaments;
    solo uuid[];
    n integer;
    i integer;
    existing integer;
    teams integer;
    team uuid;
    waiting uuid;
    next_id uuid;
    carried integer := 0;
    v record;
    names text[] := array['Armudu Stəkan', 'Qənd Parçası', 'Samovar', 'Nəlbəki', 'Mürəbbə', 'Limon Dilimi',
        'Pəxləva', 'Şəkərbura', 'Qoğal', 'Kəklikotu', 'Dağ Çayı', 'Mixək', 'Zəncəfil', 'Hil', 'Badambura', 'Qara Çay'];
begin
    select * into t from public.tournaments x where x.id = p_tournament for update;
    if t.id is null or t.status <> 'registration_open' or p_now < t.registration_end then return null; end if;
    -- Solo entrants, strongest first; stable tie-break by sign-up time.
    select array_agg(p.id order by pr.level desc, p.registered_at, p.id) into solo
    from public.tournament_participants p join public.profiles pr on pr.id = p.user_id
    where p.tournament_id = t.id and p.team_id is null and p.registration_status in ('registered', 'checked_in');
    n := coalesce(cardinality(solo), 0);
    if n % 2 = 1 then
        -- The last one to sign up waits for next week (first come, first seated).
        select p.id into waiting from public.tournament_participants p where p.id = any(solo)
        order by p.registered_at desc, p.id desc limit 1;
        solo := array_remove(solo, waiting);
        n := n - 1;
    end if;
    select count(*) into existing from public.tournament_teams z where z.tournament_id = t.id and z.status in ('registered', 'locked');
    teams := existing + n / 2;

    if teams < 2 then
        next_id := dominonline_private.weekly_cup_ensure(t.start_at + interval '1 minute');
        for v in select p.user_id from public.tournament_participants p where p.tournament_id = t.id
                 and p.registration_status in ('registered', 'checked_in') order by p.registered_at, p.id loop
            carried := carried + dominonline_private.weekly_cup_carry(next_id, v.user_id, t.tournament_key, 'not_enough_players');
        end loop;
        update public.tournaments x set status = 'cancelled', updated_at = p_now,
            metadata = x.metadata || jsonb_build_object('cancel_reason', 'not_enough_players', 'carried_to', next_id, 'carried_count', carried)
        where x.id = t.id;
        insert into dominonline_private.tournament_admin_audit(tournament_id, actor_id, action, payload)
        values (t.id, null, 'weekly_cup_carried_over', jsonb_build_object('teams', teams, 'carried', carried, 'next', next_id));
        return jsonb_build_object('tournament_id', t.id, 'result', 'carried_over', 'teams', teams, 'carried', carried, 'next', next_id);
    end if;

    -- Strongest with newest: i-th strongest sits with the i-th weakest.
    for i in 1 .. n / 2 loop
        insert into public.tournament_teams(tournament_id, name, captain_user_id, status, registered_at)
        values (t.id,
            case when existing + i <= cardinality(names) then names[existing + i] else 'Masa ' || (existing + i) end,
            (select p.user_id from public.tournament_participants p where p.id = solo[i]), 'registered', p_now)
        returning id into team;
        update public.tournament_participants p set team_id = team,
            metadata = p.metadata || jsonb_build_object('auto_paired', true)
        where p.id in (solo[i], solo[n - i + 1]);
        insert into public.tournament_team_members(tournament_id, team_id, user_id, joined_at)
        select t.id, team, p.user_id, p_now from public.tournament_participants p where p.id in (solo[i], solo[n - i + 1]);
    end loop;

    if waiting is not null then
        update public.tournament_participants p set registration_status = 'withdrawn',
            metadata = p.metadata || jsonb_build_object('waitlisted', true)
        where p.id = waiting;
        next_id := dominonline_private.weekly_cup_ensure(t.start_at + interval '1 minute');
        carried := dominonline_private.weekly_cup_carry(next_id,
            (select p.user_id from public.tournament_participants p where p.id = waiting), t.tournament_key, 'odd_player');
    end if;

    update public.tournaments set status = 'registration_closed', updated_at = p_now where id = t.id;
    perform dominonline_private.generate_tournament_bracket(t.id);
    insert into dominonline_private.tournament_admin_audit(tournament_id, actor_id, action, payload)
    values (t.id, null, 'weekly_cup_closed', jsonb_build_object('teams', teams, 'auto_paired', n / 2, 'waitlisted', waiting is not null));
    return jsonb_build_object('tournament_id', t.id, 'result', 'bracket', 'teams', teams, 'waitlisted', waiting is not null);
end;
$$;

create function dominonline_private.weekly_cup_start(p_tournament uuid, p_now timestamptz) returns boolean
language plpgsql security definer set search_path = '' as $$
declare t public.tournaments;
begin
    select * into t from public.tournaments x where x.id = p_tournament for update;
    if t.id is null or t.status <> 'registration_closed' or p_now < t.start_at then return false; end if;
    update public.tournaments set status = 'in_progress', updated_at = p_now where id = t.id;
    update public.tournament_participants set registration_status = 'active'
    where tournament_id = t.id and registration_status in ('registered', 'checked_in');
    perform dominonline_private.advance_tournament_bracket(t.id);
    insert into dominonline_private.tournament_admin_audit(tournament_id, actor_id, action, payload)
    values (t.id, null, 'weekly_cup_started', '{}'::jsonb);
    return true;
end;
$$;

-- Gives a ready match a fresh ready window (first call or second call). Mirrors the admin 'schedule' action.
create function dominonline_private.weekly_cup_set_window(p_match uuid, p_at timestamptz, p_now timestamptz) returns void
language plpgsql security definer set search_path = '' as $$
declare m public.tournament_matches; v uuid;
begin
    update public.tournament_matches x set scheduled_at = p_at,
        ready_window_opens_at = least(p_at, greatest(p_now, p_at - interval '5 minutes')),
        ready_deadline_at = p_at + interval '10 minutes', grace_deadline_at = p_at + interval '15 minutes',
        schedule_revision = x.schedule_revision + 1
    where x.id = p_match returning * into m;
    delete from public.tournament_match_readiness where match_id = m.id;
    for v in select dominonline_private.ops_match_users(m.id) loop
        perform dominonline_private.ops_notify(v, m.tournament_id, 'match_scheduled', 'match', m.id,
            'schedule:' || m.id || ':' || m.schedule_revision, p_at::text);
    end loop;
end;
$$;

create function dominonline_private.weekly_cup_schedule(p_tournament uuid, p_now timestamptz) returns integer
language plpgsql security definer set search_path = '' as $$
declare t public.tournaments; m public.tournament_matches; n integer := 0;
begin
    select * into t from public.tournaments x where x.id = p_tournament for update;
    if t.id is null or t.status not in ('registration_closed', 'in_progress') then return 0; end if;
    for m in select * from public.tournament_matches x where x.tournament_id = t.id and x.status = 'ready' and not x.is_bye
             and x.game_session_id is null and x.scheduled_at is null and x.team_a_id is not null and x.team_b_id is not null
             order by x.round_number, x.match_number loop
        perform dominonline_private.weekly_cup_set_window(m.id, greatest(t.start_at, p_now + interval '3 minutes'), p_now);
        n := n + 1;
    end loop;
    return n;
end;
$$;

-- Unattended forfeit with the same placement arithmetic as record_tournament_match_result.
create function dominonline_private.weekly_cup_forfeit(p_match uuid, p_winner uuid, p_detail jsonb) returns boolean
language plpgsql security definer set search_path = '' as $$
declare t public.tournaments; m public.tournament_matches; loser uuid; lo integer; hi integer;
begin
    select * into t from public.tournaments x where x.id = (select tournament_id from public.tournament_matches where id = p_match) for update;
    select * into m from public.tournament_matches x where x.id = p_match;
    if m.id is null or t.status <> 'in_progress' or m.status <> 'ready' or m.game_session_id is not null
       or m.team_a_id is null or m.team_b_id is null or p_winner is null or p_winner not in (m.team_a_id, m.team_b_id) then return false; end if;
    loser := case when p_winner = m.team_a_id then m.team_b_id else m.team_a_id end;
    lo := (t.bracket_size / (2 ^ m.round_number)::integer) + 1;
    hi := least(t.bracket_entrants, t.bracket_size / (2 ^ (m.round_number - 1))::integer);
    update public.tournament_participants p set wins = wins + 1 where p.tournament_id = t.id and p.team_id = p_winner;
    update public.tournament_participants p set losses = losses + 1, registration_status = 'eliminated',
        eliminated_at = clock_timestamp(), placement_from = lo, placement_to = hi, rank = case when lo = hi then lo end
    where p.tournament_id = t.id and p.team_id = loser;
    update public.tournament_matches set status = 'forfeit', winner_team_id = p_winner, completion_reason = 'forfeit',
        completed_at = clock_timestamp() where id = m.id;
    insert into public.tournament_match_result_audit(tournament_match_id, source, submitted_result)
    values (m.id, 'server', coalesce(p_detail, '{}'::jsonb) || jsonb_build_object('reason', 'weekly_cup_no_show', 'winner_team_id', p_winner));
    perform dominonline_private.advance_tournament_bracket(t.id);
    return true;
end;
$$;

create function dominonline_private.weekly_cup_resolve_no_shows(p_tournament uuid, p_now timestamptz) returns integer
language plpgsql security definer set search_path = '' as $$
declare t public.tournaments; m public.tournament_matches; ra integer; rb integer; n integer := 0;
begin
    select * into t from public.tournaments x where x.id = p_tournament for update;
    if t.id is null or t.status <> 'in_progress' then return 0; end if;
    for m in select * from public.tournament_matches x where x.tournament_id = t.id and x.status = 'ready' and not x.is_bye
             and x.game_session_id is null and x.grace_deadline_at is not null and x.grace_deadline_at < p_now
             -- a session that is still being opened gets to finish first
             and not exists (select 1 from public.match_sessions s where s.tournament_match_id = x.id
                             and s.status not in ('failed', 'expired', 'cancelled', 'completed'))
             order by x.round_number, x.match_number loop
        select count(*) into ra from public.tournament_match_readiness r join public.tournament_participants p
            on p.user_id = r.user_id and p.tournament_id = t.id and p.team_id = m.team_a_id
            where r.match_id = m.id and r.schedule_revision = m.schedule_revision;
        select count(*) into rb from public.tournament_match_readiness r join public.tournament_participants p
            on p.user_id = r.user_id and p.tournament_id = t.id and p.team_id = m.team_b_id
            where r.match_id = m.id and r.schedule_revision = m.schedule_revision;
        if ra = rb and m.schedule_revision < 2 then
            perform dominonline_private.weekly_cup_set_window(m.id, p_now + interval '3 minutes', p_now);  -- second call
        elsif dominonline_private.weekly_cup_forfeit(m.id, case when rb > ra then m.team_b_id else m.team_a_id end,
                jsonb_build_object('ready_a', ra, 'ready_b', rb, 'schedule_revision', m.schedule_revision)) then
            n := n + 1;
        end if;
    end loop;
    return n;
end;
$$;

-- One push to regulars (any earlier weekly cup) who have not joined this one yet.
create function dominonline_private.weekly_cup_reminders(p_tournament uuid, p_now timestamptz) returns integer
language plpgsql security definer set search_path = '' as $$
declare t public.tournaments; c dominonline_private.weekly_cup_config; v record; n integer := 0;
begin
    select * into c from dominonline_private.weekly_cup_config where id;
    select * into t from public.tournaments x where x.id = p_tournament;
    if t.id is null or t.status <> 'registration_open' or p_now < t.start_at - c.reminder_before or p_now >= t.registration_end then return 0; end if;
    for v in select distinct p.user_id from public.tournament_participants p join public.tournaments x on x.id = p.tournament_id
             where x.metadata->>'weekly_cup' = 'true' and x.id <> t.id and x.start_at < t.start_at
               and not exists (select 1 from public.tournament_participants q where q.tournament_id = t.id and q.user_id = p.user_id)
               and not exists (select 1 from public.tournament_team_members q where q.tournament_id = t.id and q.user_id = p.user_id)
             limit 5000 loop
        if dominonline_private.is_user_banned(v.user_id) then continue; end if;
        if dominonline_private.enqueue_push(v.user_id, 'tournament_start', 'Çay kuboku bu axşam',
            left(format('"%s" saat %s-da başlayır. Giriş pulsuzdur, tək gəl, cütünü biz taparıq!', t.name,
                to_char(t.start_at at time zone 'Asia/Baku', 'HH24:MI')), 300),
            'tournament:' || t.id, 'weekly_cup_call:' || t.id, t.registration_end, '{"weekly_cup":true}'::jsonb, p_now) = 'queued' then
            n := n + 1;
        end if;
    end loop;
    return n;
end;
$$;

create function dominonline_private.weekly_cup_tick_at(p_now timestamptz) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    cup uuid;
    t record;
    r jsonb;
    closed jsonb := '[]'::jsonb;
    started integer := 0;
    scheduled integer := 0;
    forfeits integer := 0;
    pushes integer := 0;
    failures jsonb := '[]'::jsonb;
begin
    if not dominonline_private.tournament_server() then
        raise exception using errcode = '42501', message = 'tournament_server_denied';
    end if;
    if not coalesce((select c.enabled from dominonline_private.weekly_cup_config c where c.id), false) then
        return jsonb_build_object('enabled', false);
    end if;
    begin
        cup := dominonline_private.weekly_cup_ensure(p_now);
    exception when others then failures := failures || jsonb_build_object('step', 'ensure', 'error', sqlerrm);
    end;
    for t in select x.id, x.status from public.tournaments x where x.metadata->>'weekly_cup' = 'true'
             and x.status in ('registration_open', 'registration_closed', 'in_progress') order by x.start_at, x.id loop
        begin
            if t.status = 'registration_open' then
                r := dominonline_private.weekly_cup_close(t.id, p_now);
                if r is not null then closed := closed || jsonb_build_array(r); end if;
            end if;
            if dominonline_private.weekly_cup_start(t.id, p_now) then started := started + 1; end if;
            scheduled := scheduled + dominonline_private.weekly_cup_schedule(t.id, p_now);
            forfeits := forfeits + dominonline_private.weekly_cup_resolve_no_shows(t.id, p_now);
            scheduled := scheduled + dominonline_private.weekly_cup_schedule(t.id, p_now);  -- next round after a forfeit
        exception when others then failures := failures || jsonb_build_object('step', 'cup', 'tournament_id', t.id, 'error', sqlerrm);
        end;
    end loop;
    -- A close may have created next week's cup; the reminder pass looks at every open cup.
    for t in select x.id from public.tournaments x where x.metadata->>'weekly_cup' = 'true' and x.status = 'registration_open' loop
        begin
            pushes := pushes + dominonline_private.weekly_cup_reminders(t.id, p_now);
        exception when others then failures := failures || jsonb_build_object('step', 'reminders', 'tournament_id', t.id, 'error', sqlerrm);
        end;
    end loop;
    return jsonb_build_object('enabled', true, 'open_cup', cup, 'closed', closed, 'started', started,
        'scheduled', scheduled, 'forfeits', forfeits, 'pushes', pushes, 'failures', failures);
end;
$$;

-- Player RPCs -------------------------------------------------------------------------------------------
create function dominonline_private.join_weekly_cup(p_tournament uuid, p_request uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare who uuid := auth.uid(); t public.tournaments; p public.profiles; r dominonline_private.tournament_registration_receipts; pid uuid;
begin
    if who is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(who)
       or p_tournament is null or p_request is null then raise exception 'tournament_auth_required'; end if;
    if p_request = '00000000-0000-0000-0000-000000000000'::uuid then raise exception 'tournament_invalid_request'; end if;
    select * into t from public.tournaments x where x.id = p_tournament for update;
    if t.id is null or coalesce(t.metadata->>'weekly_cup', '') <> 'true' then raise exception 'tournament_unavailable'; end if;
    select * into p from public.profiles x where x.id = who;
    if p.id is null then raise exception 'tournament_auth_required'; end if;
    select * into r from dominonline_private.tournament_registration_receipts x where x.user_id = who and x.request_id = p_request;
    if r.participant_id is not null then
        if r.tournament_id <> t.id then raise exception 'tournament_request_conflict'; end if;
        return dominonline_private.tournament_receipt(r, true);
    end if;
    if not t.is_visible or t.status <> 'registration_open' then raise exception 'tournament_registration_closed'; end if;
    if clock_timestamp() < t.registration_start or clock_timestamp() >= t.registration_end then raise exception 'tournament_outside_window'; end if;
    if exists (select 1 from public.tournament_participants x where x.tournament_id = t.id and x.user_id = who) then raise exception 'tournament_already_registered'; end if;
    if exists (select 1 from public.tournament_team_members x where x.tournament_id = t.id and x.user_id = who) then raise exception 'tournament_already_in_team'; end if;
    if p.level < t.minimum_level or (t.maximum_level is not null and p.level > t.maximum_level) then raise exception 'tournament_level_required'; end if;
    if (select count(*) from public.tournament_participants x where x.tournament_id = t.id
        and x.registration_status not in ('withdrawn', 'disqualified')) >= t.max_participants then raise exception 'tournament_full'; end if;
    insert into public.tournament_participants(tournament_id, user_id, metadata) values (t.id, who, '{"entry":"solo"}') returning id into pid;
    insert into dominonline_private.tournament_registration_receipts(user_id, request_id, tournament_id, participant_id, fee_paid, balance_after)
    values (who, p_request, t.id, pid, 0, p.coins) returning * into r;
    perform dominonline_private.ops_notify(who, t.id, 'tournament_registered', 'tournament', t.id, 'registered:' || pid, 'weekly_cup_solo');
    return dominonline_private.tournament_receipt(r, false);
end;
$$;

-- A solo entrant may leave (and come back) until registration closes. Pairs use the team flow.
create function dominonline_private.leave_weekly_cup(p_tournament uuid) returns jsonb
language plpgsql security definer set search_path = '' as $$
declare who uuid := auth.uid(); t public.tournaments; p public.tournament_participants;
begin
    if who is null or dominonline_private.is_caller_anonymous() or dominonline_private.is_user_banned(who) then
        raise exception 'tournament_auth_required'; end if;
    select * into t from public.tournaments x where x.id = p_tournament for update;
    if t.id is null or coalesce(t.metadata->>'weekly_cup', '') <> 'true' then raise exception 'tournament_unavailable'; end if;
    select * into p from public.tournament_participants x where x.tournament_id = t.id and x.user_id = who;
    if p.id is null then raise exception 'tournament_registration_missing'; end if;
    if p.team_id is not null then raise exception 'tournament_roster_locked'; end if;
    if t.status <> 'registration_open' or clock_timestamp() >= t.registration_end or p.registration_status not in ('registered', 'checked_in') then
        raise exception 'tournament_withdrawal_closed'; end if;
    delete from public.tournament_participants where id = p.id;   -- receipts and check-ins cascade; rejoin stays possible
    return jsonb_build_object('withdrawn', true, 'refund_paid', 0, 'duplicate', false);
end;
$$;

-- One card per cup, with the caller's own state. No other player's private data.
create function dominonline_private.weekly_cup_card(p_tournament uuid, p_who uuid) returns jsonb
language plpgsql stable security definer set search_path = '' as $$
declare t public.tournaments; p public.tournament_participants; member boolean; state text; team_name text; next_at timestamptz;
begin
    select * into t from public.tournaments x where x.id = p_tournament;
    if t.id is null then return null; end if;
    select * into p from public.tournament_participants x where x.tournament_id = t.id and x.user_id = p_who;
    member := exists (select 1 from public.tournament_team_members x where x.tournament_id = t.id and x.user_id = p_who);
    state := case
        when p.id is null and member then 'team_forming'
        when p.id is null then 'none'
        when p.metadata ? 'waitlisted' then 'waitlisted'
        when t.status = 'cancelled' then 'carried_over'
        when t.status = 'completed' and p.placement_from = 1 then 'champion'
        when t.status = 'completed' and p.placement_from = 2 then 'finalist'
        when p.registration_status = 'eliminated' then 'eliminated'
        when p.registration_status = 'active' then 'active'
        when p.metadata ? 'carried_over_from' then 'carried_over'
        when p.team_id is null then 'registered_solo'
        else 'registered_team' end;
    select z.name into team_name from public.tournament_teams z
    where z.id = coalesce(p.team_id, (select m.team_id from public.tournament_team_members m where m.tournament_id = t.id and m.user_id = p_who));
    if p.team_id is not null then
        select min(m.scheduled_at) into next_at from public.tournament_matches m
        where m.tournament_id = t.id and m.status = 'ready' and p.team_id in (m.team_a_id, m.team_b_id);
    end if;
    return jsonb_build_object('tournament_id', t.id, 'tournament_key', t.tournament_key, 'name', t.name, 'status', t.status,
        'registration_end', t.registration_end, 'start_at', t.start_at, 'max_participants', t.max_participants,
        'participant_count', (select count(*) from public.tournament_participants x where x.tournament_id = t.id
            and x.registration_status not in ('withdrawn', 'disqualified')),
        'team_count', (select count(*) from public.tournament_teams z where z.tournament_id = t.id and z.status in ('registered', 'locked', 'eliminated')),
        'mode', coalesce(t.metadata->>'mode', 'classic_2v2'), 'my_state', state, 'my_team_name', team_name, 'my_next_match_at', next_at,
        'champion_names', coalesce((select jsonb_agg(coalesce(nullif(v.display_name, ''), v.username) order by v.id)
            from public.tournament_participants x join public.profiles v on v.id = x.user_id
            where x.tournament_id = t.id and t.champion_team_id is not null and x.team_id = t.champion_team_id), '[]'::jsonb),
        'champion_team_name', (select z.name from public.tournament_teams z where z.id = t.champion_team_id),
        'cancel_reason', t.metadata->>'cancel_reason', 'carried_to', t.metadata->>'carried_to');
end;
$$;

create function dominonline_private.weekly_cup_summary() returns jsonb
language plpgsql stable security definer set search_path = '' as $$
declare who uuid := auth.uid(); c dominonline_private.weekly_cup_config;
begin
    select * into c from dominonline_private.weekly_cup_config where id;
    return jsonb_build_object('enabled', coalesce(c.enabled, false), 'timezone', 'Asia/Baku',
        'start_weekday', c.start_dow, 'start_time', left(c.start_time::text, 5), 'server_time', clock_timestamp(),
        'next', dominonline_private.weekly_cup_card((select x.id from public.tournaments x where x.metadata->>'weekly_cup' = 'true'
            and x.is_visible and x.status = 'registration_open' order by x.start_at, x.id limit 1), who),
        'current', dominonline_private.weekly_cup_card((select x.id from public.tournaments x where x.metadata->>'weekly_cup' = 'true'
            and x.is_visible and x.status in ('registration_closed', 'in_progress') order by x.start_at desc, x.id limit 1), who),
        'last', dominonline_private.weekly_cup_card((select x.id from public.tournaments x where x.metadata->>'weekly_cup' = 'true'
            and x.is_visible and x.status in ('completed', 'cancelled') order by x.start_at desc, x.id limit 1), who));
end;
$$;

-- Public surface ----------------------------------------------------------------------------------------
create function public.get_weekly_cup() returns jsonb language sql stable security invoker set search_path = '' as $$
    select dominonline_private.weekly_cup_summary(); $$;
create function public.weekly_cup_tick() returns jsonb language sql security invoker set search_path = '' as $$
    select dominonline_private.weekly_cup_tick_at(clock_timestamp()); $$;

-- The existing client calls these three; weekly cups get the solo path and the list gets a summary card.
create or replace function public.register_for_tournament(tournament_id uuid, request_id uuid) returns jsonb
language plpgsql security invoker set search_path = '' as $$
begin
    if dominonline_private.is_weekly_cup(register_for_tournament.tournament_id) then
        return dominonline_private.join_weekly_cup(register_for_tournament.tournament_id, register_for_tournament.request_id);
    end if;
    return dominonline_private.register_for_tournament(register_for_tournament.tournament_id, register_for_tournament.request_id);
end;
$$;
create or replace function public.withdraw_from_tournament(tournament_id uuid) returns jsonb
language plpgsql security invoker set search_path = '' as $$
begin
    if dominonline_private.is_weekly_cup(withdraw_from_tournament.tournament_id) then
        return dominonline_private.leave_weekly_cup(withdraw_from_tournament.tournament_id);
    end if;
    return dominonline_private.withdraw_from_tournament(withdraw_from_tournament.tournament_id);
end;
$$;
create or replace function public.get_tournaments(list_offset integer default 0, admin_view boolean default false) returns jsonb
language sql security invoker set search_path = '' as $$
    select dominonline_private.get_tournaments(list_offset, admin_view) || jsonb_build_object('weekly_cup', dominonline_private.weekly_cup_summary());
$$;

-- Grants -------------------------------------------------------------------------------------------------
do $$
declare f record;
begin
    for f in select p.oid::regprocedure sig, p.proname from pg_proc p join pg_namespace n on n.oid = p.pronamespace
             where (n.nspname = 'dominonline_private' and (p.proname like 'weekly_cup%' or p.proname in ('is_weekly_cup', 'join_weekly_cup', 'leave_weekly_cup')))
                or (n.nspname = 'public' and p.proname in ('get_weekly_cup', 'weekly_cup_tick')) loop
        execute format('revoke all on function %s from public, anon, authenticated, service_role', f.sig);
        if f.proname in ('weekly_cup_tick_at', 'weekly_cup_tick') then
            execute format('grant execute on function %s to service_role', f.sig);
        elsif f.proname in ('is_weekly_cup', 'join_weekly_cup', 'leave_weekly_cup', 'weekly_cup_summary', 'get_weekly_cup') then
            execute format('grant execute on function %s to authenticated', f.sig);
        end if;
    end loop;
end $$;
revoke all on function public.register_for_tournament(uuid, uuid), public.withdraw_from_tournament(uuid),
    public.get_tournaments(integer, boolean) from public, anon, service_role;
grant execute on function public.register_for_tournament(uuid, uuid), public.withdraw_from_tournament(uuid),
    public.get_tournaments(integer, boolean) to authenticated;

comment on table dominonline_private.weekly_cup_config is
    'Həftəsonu Çay Kuboku schedule (Asia/Baku). Change start_dow/start_time/max_players here; enabled=false pauses new cups.';

-- Every minute, as the service role, when pg_cron exists (Supabase: yes; local PGlite: no).
do $$
begin
    if exists (select 1 from pg_catalog.pg_available_extensions where name = 'pg_cron') then
        create extension if not exists pg_cron;
        perform cron.unschedule(jobid) from cron.job where jobname = 'dominonline-weekly-cup-tick';
        perform cron.schedule('dominonline-weekly-cup-tick', '* * * * *',
            'set role service_role; select dominonline_private.weekly_cup_tick_at(clock_timestamp());');
    else
        raise notice 'pg_cron unavailable: call public.weekly_cup_tick() from the Worker cron instead';
    end if;
end $$;

notify pgrst, 'reload schema';
commit;
