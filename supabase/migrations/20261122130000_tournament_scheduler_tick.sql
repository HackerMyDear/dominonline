-- Audit 2026-11-22 (1.7, backend): tournament matches never started on their own.
-- process_tournament_operations, expire_match_sessions, allocate_match_server and
-- evaluate_tournament_no_show existed, but nothing called them ("scheduler_deployed": false).
--
-- tournament_tick() runs one pass of all of them:
--   1. expires stale or never-started match sessions;
--   2. sends the check-in / upcoming / ready-window / starting notifications (every tournament,
--      following process_tournament_operations' 100-row cursor);
--   3. opens a match session ('requested', with its seat roster) for every ready match whose
--      players are all ready, i.e. ops_launch(...)->>'can_launch' is true;
--   4. runs the no-show evaluation once the grace deadline passes; a real no-show is audited
--      once per schedule revision (no result is written; an admin resolves it).
-- Each step runs in its own sub-transaction, so one broken match never stops the others.
-- The game host that serves 'requested' tournament sessions (claim_match_server ->
-- match_server_command) is a separate piece: see Docs/Audit-2026-11-22/TASK_CODEX_O5_TOURNAMENT_HOST.md.
--
-- Only the service role may run a tick (the same tournament_server() check the steps use).
-- When pg_cron is available the tick is scheduled every minute as the service role.
begin;

create function dominonline_private.tournament_tick() returns jsonb
language plpgsql security definer set search_path = '' as $$
declare
    cursor_id uuid := null;
    step jsonb;
    rounds integer := 0;
    expired integer := 0;
    allocated integer := 0;
    no_shows integer := 0;
    failures jsonb := '[]'::jsonb;
    m record;
begin
    if not dominonline_private.tournament_server() then
        raise exception using errcode = '42501', message = 'tournament_server_denied';
    end if;

    begin
        expired := coalesce((dominonline_private.expire_match_sessions()->>'expired_count')::integer, 0);
    exception when others then
        failures := failures || jsonb_build_object('step', 'expire', 'error', sqlerrm);
    end;

    loop
        rounds := rounds + 1;
        begin
            step := dominonline_private.process_tournament_operations(cursor_id);
        exception when others then
            failures := failures || jsonb_build_object('step', 'operations', 'error', sqlerrm);
            exit;
        end;
        exit when step->>'next_cursor' is null or rounds >= 50;
        cursor_id := (step->>'next_cursor')::uuid;
    end loop;

    for m in
        select tm.id from public.tournament_matches tm
        join public.tournaments t on t.id = tm.tournament_id
        -- 1x1 is on the roadmap (20261122130200): only four-player matches get a session.
        where t.operations_enabled and t.status = 'in_progress' and t.team_mode = 'team_2v2' and tm.status = 'ready'
          and not tm.is_bye and tm.game_session_id is null and tm.scheduled_at is not null
          and tm.scheduled_at <= clock_timestamp() and tm.grace_deadline_at >= clock_timestamp()
          and not exists (select 1 from public.match_sessions s where s.tournament_match_id = tm.id
                          and s.status not in ('failed', 'expired', 'cancelled', 'completed'))
        order by tm.scheduled_at, tm.id
        limit 200
    loop
        if coalesce((dominonline_private.ops_launch(m.id)->>'can_launch')::boolean, false) then
            begin
                perform dominonline_private.allocate_match_server(m.id);
                allocated := allocated + 1;
            exception when others then
                failures := failures || jsonb_build_object('step', 'allocate', 'match_id', m.id, 'error', sqlerrm);
            end;
        end if;
    end loop;

    for m in
        select tm.id from public.tournament_matches tm
        join public.tournaments t on t.id = tm.tournament_id
        where t.operations_enabled and tm.status = 'ready' and tm.grace_deadline_at is not null
          and tm.grace_deadline_at < clock_timestamp() and tm.game_session_id is null
          and not exists (select 1 from dominonline_private.tournament_operations_audit a
                          where a.reference_id = tm.id and a.action = 'no_show'
                            and a.payload->>'schedule_revision' = tm.schedule_revision::text)
        order by tm.grace_deadline_at, tm.id
        limit 200
    loop
        begin
            perform dominonline_private.evaluate_tournament_no_show(m.id);
            no_shows := no_shows + 1;
        exception when others then
            failures := failures || jsonb_build_object('step', 'no_show', 'match_id', m.id, 'error', sqlerrm);
        end;
    end loop;

    return jsonb_build_object('expired_sessions', expired, 'operation_rounds', rounds,
        'sessions_opened', allocated, 'no_show_checks', no_shows, 'failures', failures);
end;
$$;

-- Sessions a game host still has to claim (claim_match_server), oldest first, with their seats.
create function dominonline_private.list_pending_tournament_sessions(p_limit integer default 20) returns jsonb
language plpgsql stable security definer set search_path = '' as $$
begin
    if not dominonline_private.tournament_server() then
        raise exception using errcode = '42501', message = 'tournament_server_denied';
    end if;
    return coalesce((select jsonb_agg(x.j order by x.created_at, x.id) from (
        select s.id, s.created_at, jsonb_build_object(
            'session_id', s.id, 'tournament_id', s.tournament_id, 'tournament_match_id', s.tournament_match_id,
            'expected_player_count', s.expected_player_count, 'expires_at', s.expires_at,
            'players', (select jsonb_agg(jsonb_build_object('user_id', p.user_id, 'seat', p.seat_index, 'team', p.team_index)
                                         order by p.seat_index)
                        from public.match_session_players p where p.match_session_id = s.id)) as j
        from public.match_sessions s
        where s.session_type = 'tournament' and s.status = 'requested' and s.expires_at > clock_timestamp()
          and not exists (select 1 from dominonline_private.match_server_credentials c where c.session_id = s.id)
        order by s.created_at, s.id
        limit least(greatest(coalesce(p_limit, 20), 1), 100)) x), '[]'::jsonb);
end;
$$;

create function public.tournament_tick() returns jsonb
language sql security invoker set search_path = '' as $$ select dominonline_private.tournament_tick(); $$;
create function public.list_pending_tournament_sessions(p_limit integer default 20) returns jsonb
language sql stable security invoker set search_path = '' as $$ select dominonline_private.list_pending_tournament_sessions(p_limit); $$;

revoke all on function dominonline_private.tournament_tick(), public.tournament_tick(),
    dominonline_private.list_pending_tournament_sessions(integer), public.list_pending_tournament_sessions(integer)
    from public, anon, authenticated, service_role;
grant execute on function dominonline_private.tournament_tick(), public.tournament_tick(),
    dominonline_private.list_pending_tournament_sessions(integer), public.list_pending_tournament_sessions(integer)
    to service_role;

-- Every minute, as the service role, when pg_cron can be installed (Supabase: yes; local test DB: no).
do $$
begin
    if exists (select 1 from pg_catalog.pg_available_extensions where name = 'pg_cron') then
        create extension if not exists pg_cron;
        perform cron.unschedule(jobid) from cron.job where jobname = 'dominonline-tournament-tick';
        perform cron.schedule('dominonline-tournament-tick', '* * * * *',
            'set role service_role; select dominonline_private.tournament_tick();');
    else
        raise notice 'pg_cron unavailable: call public.tournament_tick() from the Worker cron instead';
    end if;
end $$;

notify pgrst, 'reload schema';
commit;
