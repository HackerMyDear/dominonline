-- Advance each resolved side immediately; preserve an already running destination.
begin;
create or replace function dominonline_private.advance_tournament_bracket(tournament_id uuid) returns void language plpgsql security definer set search_path='' as $$
declare t public.tournaments;m public.tournament_matches;a public.tournament_matches;b public.tournament_matches;
 wa uuid;wb uuid;winner uuid;final_round integer;begin
 select * into t from public.tournaments x where x.id=tournament_id for update;
 if t.bracket_version<>2 or t.status not in('registration_closed','in_progress') then return;end if;
 select max(round_number) into final_round from public.tournament_matches where tournament_matches.tournament_id=t.id;
 for m in select * from public.tournament_matches x where x.tournament_id=t.id order by round_number,match_number loop
  if m.status in('completed','forfeit','cancelled') then continue;end if;
  if m.round_number>1 then
   select * into a from public.tournament_matches x where x.tournament_id=t.id and x.round_number=m.round_number-1 and x.match_number=m.match_number*2-1;
   select * into b from public.tournament_matches x where x.tournament_id=t.id and x.round_number=m.round_number-1 and x.match_number=m.match_number*2;
   wa:=case when a.status in('completed','forfeit') then coalesce(a.winner_participant_id,a.winner_team_id) end;
   wb:=case when b.status in('completed','forfeit') then coalesce(b.winner_participant_id,b.winner_team_id) end;
   if wa is null and wb is null then continue;end if;
   if (a.status in('completed','forfeit') and wa is null) or (b.status in('completed','forfeit') and wb is null) or (wa is not null and wa=wb) then raise exception 'tournament_bracket_inconsistent';end if;
   if (coalesce(m.participant_a_id,m.team_a_id) is not null and coalesce(m.participant_a_id,m.team_a_id) is distinct from wa) or
      (coalesce(m.participant_b_id,m.team_b_id) is not null and coalesce(m.participant_b_id,m.team_b_id) is distinct from wb) then raise exception 'tournament_slot_conflict';end if;
   update public.tournament_matches set participant_a_id=case when t.team_mode='solo_1v1' then wa end,participant_b_id=case when t.team_mode='solo_1v1' then wb end,
    team_a_id=case when t.team_mode='team_2v2' then wa end,team_b_id=case when t.team_mode='team_2v2' then wb end,status=case when m.status='pending' and wa is not null and wb is not null then 'ready' else m.status end where id=m.id;
  else
   wa:=coalesce(m.participant_a_id,m.team_a_id);wb:=coalesce(m.participant_b_id,m.team_b_id);
   if wa is null and wb is null then raise exception 'tournament_empty_first_round';end if;
   if wa is null or wb is null then
    winner:=coalesce(wa,wb);
    update public.tournament_matches set status='completed',is_bye=true,completion_reason='bye',completed_at=clock_timestamp(),
      winner_participant_id=case when t.team_mode='solo_1v1' then winner end,winner_team_id=case when t.team_mode='team_2v2' then winner end where id=m.id;
    insert into public.tournament_match_result_audit(tournament_match_id,source,submitted_result) values(m.id,'bye',jsonb_build_object('winner',winner,'reason','bye'));
   else update public.tournament_matches set status='ready' where id=m.id and status='pending';end if;
  end if;
 end loop;
 select * into m from public.tournament_matches x where x.tournament_id=t.id and x.round_number=final_round and x.match_number=1;
 if t.status='in_progress' and m.status in('completed','forfeit') then
  winner:=coalesce(m.winner_participant_id,m.winner_team_id);
  update public.tournament_participants p set rank=1,placement_from=1,placement_to=1 where p.tournament_id=t.id and
   (p.id=m.winner_participant_id or p.team_id=m.winner_team_id);
  if exists(select 1 from public.tournament_participants p where p.tournament_id=t.id and p.registration_status in('active','eliminated') and p.placement_from is null) then raise exception 'tournament_placements_missing';end if;
  update public.tournaments set status='completed',end_at=clock_timestamp(),updated_at=clock_timestamp(),champion_participant_id=m.winner_participant_id,champion_team_id=m.winner_team_id where id=t.id;
  perform dominonline_private.retry_tournament_rewards(t.id);
 end if;
end $$;

revoke all on function dominonline_private.advance_tournament_bracket(uuid) from public,anon,authenticated,service_role;
commit;
