-- Tournaments are 2x2 only for now (main session decision, 2026-11-22). 1x1 moves to the
-- roadmap ("1v1 Bazar") because the Worker hosts four-player matches only.
--   * New 1x1 tournaments cannot be created, and a tournament cannot be switched to 1x1.
--   * Existing 1x1 rows stay (nothing is deleted) and can still be edited, closed or cancelled,
--     but cannot be started.
--   * No two-player tournament match session can be opened, whichever path asks for it
--     (tournament_tick, allocate_match_server).
-- A trigger is used instead of a NOT VALID check constraint: such a constraint would also
-- refuse every later update of an old 1x1 row, including cancelling it.
begin;

create function dominonline_private.tournament_team_only_guard() returns trigger
language plpgsql set search_path = '' as $$
begin
    if new.team_mode = 'solo_1v1' then
        if tg_op = 'INSERT' or old.team_mode is distinct from 'solo_1v1' then
            raise exception using errcode = 'P0001', message = 'tournament_solo_roadmap';
        end if;
        if new.status = 'in_progress' and old.status is distinct from 'in_progress' then
            raise exception using errcode = 'P0001', message = 'tournament_solo_roadmap';
        end if;
    end if;
    return new;
end;
$$;
create trigger tournaments_team_2v2_only before insert or update of team_mode, status on public.tournaments
    for each row execute function dominonline_private.tournament_team_only_guard();

create function dominonline_private.tournament_session_team_only_guard() returns trigger
language plpgsql set search_path = '' as $$
begin
    if new.session_type = 'tournament' and new.expected_player_count <> 4 then
        raise exception using errcode = 'P0001', message = 'tournament_solo_roadmap';
    end if;
    return new;
end;
$$;
create trigger match_sessions_tournament_team_only before insert on public.match_sessions
    for each row execute function dominonline_private.tournament_session_team_only_guard();

revoke all on function dominonline_private.tournament_team_only_guard(),
    dominonline_private.tournament_session_team_only_guard() from public, anon, authenticated, service_role;
comment on trigger tournaments_team_2v2_only on public.tournaments is
    '1x1 tournaments are on the roadmap: no new 1x1 rows, old ones cannot start (20261122130200).';
commit;
