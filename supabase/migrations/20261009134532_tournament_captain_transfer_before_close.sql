begin;
-- Captaincy can change until registration closes; registered members and paid receipts stay frozen.
create or replace function dominonline_private.manage_tournament_team(team_id uuid,action text,target_user_id uuid,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;z public.tournament_teams;r jsonb;data jsonb:=jsonb_build_object('team_id',team_id,'action',action,'target',target_user_id);begin
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_teams where id=team_id) for update;
 r:=dominonline_private.ops_replay(request_id,'manage_team',data);if r is not null then return r;end if;perform dominonline_private.ops_open(t);
 select * into z from public.tournament_teams where id=team_id;
 if z.status not in('forming','ready','registered') or not exists(select 1 from public.tournament_team_members where tournament_team_members.team_id=z.id and user_id=u) then raise exception 'tournament_roster_locked';end if;
 if action='transfer_captain' then
  if z.captain_user_id<>u or target_user_id is null or target_user_id=u or not exists(select 1 from public.tournament_team_members where tournament_team_members.team_id=z.id and user_id=target_user_id) then raise exception 'tournament_captain_required';end if;
  update public.tournament_teams set captain_user_id=target_user_id where id=z.id;
 elsif action='leave' then
  if z.status='registered' then raise exception 'tournament_roster_locked';end if;
  if z.captain_user_id=u and (select count(*) from public.tournament_team_members where tournament_team_members.team_id=z.id)>1 then raise exception 'tournament_transfer_before_leave';end if;
  delete from public.tournament_team_members where tournament_team_members.team_id=z.id and user_id=u;
  if z.captain_user_id=u then delete from public.tournament_teams where id=z.id;else update public.tournament_teams set status='forming' where id=z.id;end if;
 else raise exception 'tournament_invalid_action';end if;
 insert into dominonline_private.tournament_operations_audit(tournament_id,actor_id,action,reference_id,payload) values(t.id,u,action,z.id,data);
 return dominonline_private.ops_receipt(t.id,request_id,'manage_team',data,jsonb_build_object('team_id',z.id,'action',action));end$$;
notify pgrst,'reload schema';
commit;
