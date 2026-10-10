-- Avoid PL/pgSQL's local `p` row shadowing the roster alias under #variable_conflict use_variable.
do $$
declare definition text;old_fragment text:='jsonb_agg(to_jsonb(p) order by p.seat_index) from public.match_session_players p where p.match_session_id=s.id';
begin
 definition:=pg_get_functiondef('dominonline_private.match_server_command(uuid,uuid,text,text,jsonb)'::regprocedure);
 if strpos(definition,old_fragment)=0 then raise exception 'Unexpected match server command definition; roster patch refused';end if;
 execute replace(definition,old_fragment,'jsonb_agg(to_jsonb(roster) order by roster.seat_index) from public.match_session_players roster where roster.match_session_id=s.id');
end$$;
-- Complete session consistently when the existing service-only result endpoint is used too.
create or replace function dominonline_private.record_tournament_match_result(tournament_match_id uuid,authoritative_game_session_id uuid,match_instance_id uuid,server_result_reference uuid,winner_participant_id uuid default null,winner_team_id uuid default null,result_reason text default 'normal',result_metadata jsonb default '{}') returns jsonb language plpgsql security definer set search_path='' as $$
#variable_conflict use_variable
declare s public.match_sessions;r jsonb;begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='tournament_server_denied';end if;
 perform id from public.tournaments where id=(select tournament_id from public.tournament_matches where id=tournament_match_id) for update;
 select * into s from public.match_sessions where match_sessions.tournament_match_id=record_tournament_match_result.tournament_match_id order by created_at desc,id limit 1 for update;
 if s.id is not null and(s.id is distinct from authoritative_game_session_id or s.server_instance_id is distinct from match_instance_id or s.status not in('in_progress','completed')) then raise exception 'match_result_session_invalid';end if;
 r:=dominonline_private.routing_legacy_record_result(tournament_match_id,authoritative_game_session_id,match_instance_id,server_result_reference,winner_participant_id,winner_team_id,result_reason,result_metadata);
 if s.id is not null and coalesce((r->>'accepted')::boolean,false) then
  update public.match_sessions set status='completed',completed_at=coalesce(completed_at,clock_timestamp()) where id=s.id;
  update public.match_session_players set assignment_status='completed' where match_session_id=s.id;
 end if;
 return r;
end$$;
create index match_sessions_match on public.match_sessions(tournament_match_id);
create index match_join_tickets_owner on dominonline_private.match_join_tickets(user_id);
