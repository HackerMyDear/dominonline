begin;
-- A missed allocation deadline is not proof that a player failed to attend.
-- Keep the evaluator advisory, with explicit absent-member evidence and no result writes.
create or replace function dominonline_private.evaluate_tournament_no_show(match_id uuid)
returns jsonb language plpgsql security definer set search_path='' as $$
declare m public.tournament_matches;t public.tournaments;r jsonb;n integer;missing_ready jsonb;missing_check jsonb;ineligible jsonb;absent boolean;
begin
 if not dominonline_private.tournament_server() and not dominonline_private.tournament_admin() then
  raise exception using errcode='42501',message='tournament_trusted_denied';
 end if;
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_matches where id=match_id) for update;
 select * into m from public.tournament_matches where id=match_id;
 if m.id is null or t.id is null or not t.operations_enabled or t.status<>'in_progress' or m.status<>'ready' or m.is_bye or m.game_session_id is not null or m.grace_deadline_at is null or clock_timestamp()<=m.grace_deadline_at then
  raise exception 'tournament_no_show_not_due';
 end if;
 n:=case when t.team_mode='team_2v2' then 4 else 2 end;
 if (select count(*) from dominonline_private.ops_match_users(m.id))<>n then raise exception 'tournament_invalid_team';end if;
 select coalesce(jsonb_agg(u order by u),'[]') into missing_ready from dominonline_private.ops_match_users(m.id) u
 where not exists(select 1 from public.tournament_match_readiness v where v.match_id=m.id and v.user_id=u and v.schedule_revision=m.schedule_revision);
 select coalesce(jsonb_agg(u order by u),'[]') into missing_check from dominonline_private.ops_match_users(m.id) u
 where t.check_in_required and not exists(select 1 from public.tournament_check_ins c where c.tournament_id=t.id and c.user_id=u);
 select coalesce(jsonb_agg(u order by u),'[]') into ineligible from dominonline_private.ops_match_users(m.id) u
 where not exists(select 1 from public.tournament_participants p where p.tournament_id=t.id and p.user_id=u and p.registration_status in('registered','checked_in','active'));
 absent:=jsonb_array_length(missing_ready)>0 or jsonb_array_length(missing_check)>0 or jsonb_array_length(ineligible)>0;
 r:=dominonline_private.ops_launch(m.id)||jsonb_build_object(
  'no_show',absent,'reason',case when absent then 'no_show' else 'server_allocation_delayed' end,
  'check_in_missed',jsonb_array_length(missing_check)>0,'missing_ready_users',missing_ready,'missing_check_in_users',missing_check,'ineligible_users',ineligible,
  'supported_resolution_reasons',jsonb_build_array('no_show','check_in_missed','forfeit','opponent_no_show'),
  'policy',t.no_show_policy,'automatic_result_written',false,'requires_trusted_resolution',true);
 if absent and not exists(select 1 from dominonline_private.tournament_operations_audit where reference_id=m.id and action='no_show' and payload->>'schedule_revision'=m.schedule_revision::text) then
  insert into dominonline_private.tournament_operations_audit(tournament_id,actor_id,action,reference_id,payload) values(t.id,auth.uid(),'no_show',m.id,r);
 end if;
 return r;
end$$;
comment on function public.evaluate_tournament_no_show(uuid) is 'Trusted absence evidence and policy/audit foundation. All-ready allocation delay is not player no-show; no automatic result or elimination.';
notify pgrst,'reload schema';
commit;
