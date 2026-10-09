-- Additive authoritative progression. Registration and economy primitives are unchanged.
begin;
alter table public.tournaments add column bracket_version integer not null default 0 check(bracket_version in(0,2)),
 add column bracket_size integer check(bracket_size between 2 and 1024),
 add column bracket_entrants integer check(bracket_entrants between 2 and 1024),
 add column champion_participant_id uuid,add column champion_team_id uuid,
 add column reward_distribution_status text not null default 'pending' check(reward_distribution_status in('pending','processing','completed','failed')),
 add column reward_attempts integer not null default 0 check(reward_attempts>=0),add column reward_error_code text;
alter table public.tournaments add constraint tournament_champion_participant_fk foreign key(id,champion_participant_id) references public.tournament_participants(tournament_id,id),
 add constraint tournament_champion_team_fk foreign key(id,champion_team_id) references public.tournament_teams(tournament_id,id);
create index tournament_champion_participant_idx on public.tournaments(id,champion_participant_id);
create index tournament_champion_team_idx on public.tournaments(id,champion_team_id);
alter table public.tournament_participants add column placement_from integer check(placement_from>0),
 add column placement_to integer check(placement_to>=placement_from);
alter table public.tournament_matches add column game_session_id uuid unique,add column match_instance_id uuid unique,
 add column server_result_reference uuid unique,add column completion_reason text check(completion_reason in('normal','forfeit','disconnect_forfeit','bye','admin_resolution')),
 add column is_bye boolean not null default false;
create table dominonline_private.tournament_result_receipts(
 match_id uuid primary key references public.tournament_matches(id) on delete cascade,
 result_payload jsonb not null,receipt jsonb not null,created_at timestamptz not null default now()
);
create table public.tournament_match_result_audit(
 id uuid primary key default gen_random_uuid(),tournament_match_id uuid not null references public.tournament_matches(id) on delete cascade,
 submitted_result jsonb,previous_result jsonb,source text not null check(source in('server','conflict','admin_dispute','bye')),
 admin_user_id uuid references auth.users(id) on delete set null,reason text check(char_length(reason) between 10 and 1000),created_at timestamptz not null default now()
);
create index tournament_result_audit_match_idx on public.tournament_match_result_audit(tournament_match_id,created_at);
create index tournament_result_audit_admin_idx on public.tournament_match_result_audit(admin_user_id);
alter table public.tournament_match_result_audit enable row level security;
alter table dominonline_private.tournament_result_receipts enable row level security;
revoke all on public.tournament_match_result_audit,dominonline_private.tournament_result_receipts from public,anon,authenticated,service_role;
grant select on public.tournament_match_result_audit to authenticated;
grant select,insert,update,delete on public.tournament_match_result_audit,dominonline_private.tournament_result_receipts to service_role;
create policy tournament_result_audit_admin_read on public.tournament_match_result_audit for select to authenticated using((select dominonline_private.tournament_admin()));

-- Effective database role, not editable JWT metadata. Public wrappers additionally grant only service_role.
create function dominonline_private.tournament_server() returns boolean language sql stable set search_path='' as $$
 select current_setting('role',true)='service_role';
$$;

-- Keep a single reward implementation; extend its existing rank selection to whole placement ranges.
do $$ declare definition text;begin
 select pg_get_functiondef('dominonline_private.finalize_tournament_rewards(uuid)'::regprocedure) into definition;
 definition:=replace(definition,'if not dominonline_private.tournament_admin() then','if not dominonline_private.tournament_admin() and not dominonline_private.tournament_server() then');
 definition:=replace(definition,'and x.rank is null','and x.rank is null and x.placement_from is null');
 definition:=replace(definition,'p.rank between x.placement_from and x.placement_to','coalesce(p.placement_from,p.rank)>=x.placement_from and coalesce(p.placement_to,p.rank)<=x.placement_to');
 execute definition;
end $$;
create function dominonline_private.retry_tournament_rewards(tournament_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;r jsonb;begin
 if not dominonline_private.tournament_server() and not dominonline_private.tournament_admin() then raise exception using errcode='42501',message='tournament_trusted_denied';end if;
 select * into t from public.tournaments x where x.id=tournament_id for update;
 if t.id is null or t.status<>'completed' then raise exception 'tournament_not_completed';end if;
 if t.rewards_finalized_at is not null then update public.tournaments set reward_distribution_status='completed',reward_error_code=null where id=t.id;return jsonb_build_object('tournament_id',t.id,'status','completed','duplicate',true);end if;
 update public.tournaments set reward_distribution_status='processing',reward_attempts=reward_attempts+1 where id=t.id;
 begin
  r:=dominonline_private.finalize_tournament_rewards(t.id);
  update public.tournaments set reward_distribution_status='completed',reward_error_code=null where id=t.id;
 exception when others then
  -- Subtransaction rolls back the entire existing Coin/XP/inventory package, not match completion.
  update public.tournaments set reward_distribution_status='failed',reward_error_code=sqlstate where id=t.id;
 end;
 return jsonb_build_object('tournament_id',t.id,'status',(select reward_distribution_status from public.tournaments where id=t.id),'delivery',r);
end $$;

create function dominonline_private.advance_tournament_bracket(tournament_id uuid) returns void language plpgsql security definer set search_path='' as $$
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
   if a.status not in('completed','forfeit') or b.status not in('completed','forfeit') then continue;end if;
   wa:=coalesce(a.winner_participant_id,a.winner_team_id);wb:=coalesce(b.winner_participant_id,b.winner_team_id);
   if wa is null or wb is null or wa=wb then raise exception 'tournament_bracket_inconsistent';end if;
   if (coalesce(m.participant_a_id,m.team_a_id) is not null and coalesce(m.participant_a_id,m.team_a_id)<>wa) or
      (coalesce(m.participant_b_id,m.team_b_id) is not null and coalesce(m.participant_b_id,m.team_b_id)<>wb) then raise exception 'tournament_slot_conflict';end if;
   update public.tournament_matches set participant_a_id=case when t.team_mode='solo_1v1' then wa end,participant_b_id=case when t.team_mode='solo_1v1' then wb end,
    team_a_id=case when t.team_mode='team_2v2' then wa end,team_b_id=case when t.team_mode='team_2v2' then wb end,status=case when m.status='pending' then 'ready' else m.status end where id=m.id;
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

create function dominonline_private.generate_tournament_bracket(tournament_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;slots uuid[];size integer:=2;r integer:=1;n integer;wa uuid;wb uuid;begin
 if not dominonline_private.tournament_admin() and not dominonline_private.tournament_server() then raise exception using errcode='42501',message='tournament_trusted_denied';end if;
 select * into t from public.tournaments x where x.id=tournament_id for update;
 if t.id is null or t.format<>'single_elimination' then raise exception 'tournament_bracket_unavailable';end if;
 if t.bracket_version=2 then return jsonb_build_object('tournament_id',t.id,'duplicate',true,'bracket_size',t.bracket_size);end if;
 if t.status<>'registration_closed' then raise exception 'tournament_bracket_unavailable';end if;
 if exists(select 1 from public.tournament_matches x where x.tournament_id=t.id and (x.status not in('pending','ready') or x.game_session_id is not null)) then raise exception 'tournament_bracket_locked';end if;
 if t.team_mode='solo_1v1' then
  select array_agg(p.id order by p.seed nulls last,p.registered_at,p.id) into slots from public.tournament_participants p where p.tournament_id=t.id and p.registration_status in('registered','checked_in');
 else
  if exists(select 1 from public.tournament_participants p where p.tournament_id=t.id and p.registration_status in('registered','checked_in') and p.team_id is null) or
   exists(select 1 from public.tournament_teams z where z.tournament_id=t.id and (select count(*) from public.tournament_participants p where p.team_id=z.id and p.registration_status in('registered','checked_in'))<>2) then raise exception 'tournament_invalid_team';end if;
  select array_agg(z.id order by z.id) into slots from public.tournament_teams z where z.tournament_id=t.id;
 end if;
 if coalesce(cardinality(slots),0)<2 then raise exception 'tournament_not_enough_participants';end if;
 while size<cardinality(slots) loop size:=size*2;end loop;
 -- Upgrade only an unstarted legacy scaffold; no played result is deleted.
 delete from public.tournament_matches where tournament_matches.tournament_id=t.id;
 update public.tournaments set bracket_version=2,bracket_size=size,bracket_entrants=cardinality(slots) where id=t.id;
 n:=size;
 while n>=2 loop
  for i in 1..n/2 loop
   wa:=case when r=1 then slots[i] end;wb:=case when r=1 then slots[size-i+1] end;
   insert into public.tournament_matches(tournament_id,round_number,match_number,participant_a_id,participant_b_id,team_a_id,team_b_id)
    values(t.id,r,i,case when t.team_mode='solo_1v1' then wa end,case when t.team_mode='solo_1v1' then wb end,case when t.team_mode='team_2v2' then wa end,case when t.team_mode='team_2v2' then wb end);
  end loop;n:=n/2;r:=r+1;
 end loop;
 perform dominonline_private.advance_tournament_bracket(t.id);
 insert into dominonline_private.tournament_admin_audit(tournament_id,actor_id,action,payload) values(t.id,auth.uid(),'generate_authoritative_bracket',jsonb_build_object('size',size,'seeding','seed_registered_at_uuid'));
 return jsonb_build_object('tournament_id',t.id,'duplicate',false,'bracket_size',size);
end $$;

create function dominonline_private.assign_tournament_match(tournament_match_id uuid,game_session_id uuid,match_instance_id uuid,server_result_reference uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;m public.tournament_matches;begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='tournament_server_denied';end if;
 if game_session_id is null or match_instance_id is null or server_result_reference is null or '00000000-0000-0000-0000-000000000000'::uuid in(game_session_id,match_instance_id,server_result_reference) then raise exception 'tournament_invalid_session';end if;
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_matches where id=tournament_match_id) for update;
 select * into m from public.tournament_matches where id=tournament_match_id;
 if m.id is null or t.bracket_version<>2 then raise exception 'tournament_match_unavailable';end if;
 if m.game_session_id is not null then
  if m.game_session_id<>game_session_id or m.match_instance_id<>match_instance_id or m.server_result_reference<>server_result_reference then raise exception 'tournament_session_conflict';end if;
  return to_jsonb(m)||jsonb_build_object('duplicate',true);
 end if;
 if t.status<>'in_progress' or m.status<>'ready' or m.is_bye then raise exception 'tournament_match_not_ready';end if;
 update public.tournament_matches set game_session_id=assign_tournament_match.game_session_id,match_instance_id=assign_tournament_match.match_instance_id,
  server_result_reference=assign_tournament_match.server_result_reference,status='in_progress',started_at=clock_timestamp() where id=m.id returning * into m;
 return to_jsonb(m)||jsonb_build_object('duplicate',false);
end $$;

create function dominonline_private.record_tournament_match_result(tournament_match_id uuid,authoritative_game_session_id uuid,match_instance_id uuid,server_result_reference uuid,winner_participant_id uuid default null,winner_team_id uuid default null,result_reason text default 'normal',result_metadata jsonb default '{}') returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;m public.tournament_matches;old dominonline_private.tournament_result_receipts;payload jsonb;receipt jsonb;winner uuid;loser uuid;lo integer;hi integer;begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='tournament_server_denied';end if;
 if result_reason not in('normal','forfeit','disconnect_forfeit') or result_reason is null or result_metadata is null or jsonb_typeof(result_metadata)<>'object' or octet_length(result_metadata::text)>4096 then raise exception 'tournament_invalid_result';end if;
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_matches where id=tournament_match_id) for update;
 select * into m from public.tournament_matches where id=tournament_match_id;
 if m.id is null or t.bracket_version<>2 then raise exception 'tournament_match_unavailable';end if;
 if authoritative_game_session_id is null or match_instance_id is null or server_result_reference is null or m.game_session_id is distinct from authoritative_game_session_id or m.match_instance_id is distinct from match_instance_id or m.server_result_reference is distinct from server_result_reference then raise exception 'tournament_session_mismatch';end if;
 payload:=jsonb_build_object('match_id',m.id,'game_session_id',authoritative_game_session_id,'match_instance_id',match_instance_id,'server_result_reference',server_result_reference,'winner_participant_id',winner_participant_id,'winner_team_id',winner_team_id,'reason',result_reason,'metadata',result_metadata);
 select * into old from dominonline_private.tournament_result_receipts x where x.match_id=m.id;
 if old.match_id is not null then
  if old.result_payload=payload then return old.receipt||jsonb_build_object('duplicate',true);end if;
  -- Return a rejected receipt instead of raising, so the conflict audit survives the transaction.
  insert into public.tournament_match_result_audit(tournament_match_id,source,submitted_result,previous_result) values(m.id,'conflict',payload,old.result_payload);
  return jsonb_build_object('accepted',false,'conflict',true,'code','tournament_result_conflict','match_id',m.id);
 end if;
 if t.status<>'in_progress' or m.status<>'in_progress' or m.is_bye then raise exception 'tournament_match_not_ready';end if;
 if (t.team_mode='solo_1v1' and (winner_participant_id is null or winner_team_id is not null or (winner_participant_id is distinct from m.participant_a_id and winner_participant_id is distinct from m.participant_b_id))) or
    (t.team_mode='team_2v2' and (winner_team_id is null or winner_participant_id is not null or (winner_team_id is distinct from m.team_a_id and winner_team_id is distinct from m.team_b_id))) then raise exception 'tournament_invalid_winner';end if;
 winner:=coalesce(winner_participant_id,winner_team_id);
 loser:=case when winner=coalesce(m.participant_a_id,m.team_a_id) then coalesce(m.participant_b_id,m.team_b_id) else coalesce(m.participant_a_id,m.team_a_id) end;
 if loser is null then raise exception 'tournament_invalid_opponent';end if;
 if t.team_mode='team_2v2' and (select count(*) from public.tournament_participants p where p.tournament_id=t.id and p.team_id in(winner,loser) and p.registration_status='active')<>4 then raise exception 'tournament_invalid_team';end if;
 if t.team_mode='solo_1v1' and (select count(*) from public.tournament_participants p where p.tournament_id=t.id and p.id in(winner,loser) and p.registration_status='active')<>2 then raise exception 'tournament_invalid_participant';end if;
 lo:=(t.bracket_size/(2^m.round_number)::integer)+1;hi:=least(t.bracket_entrants,t.bracket_size/(2^(m.round_number-1))::integer);
 update public.tournament_participants p set wins=wins+1 where p.tournament_id=t.id and (p.id=winner_participant_id or p.team_id=winner_team_id);
 update public.tournament_participants p set losses=losses+1,registration_status='eliminated',eliminated_at=clock_timestamp(),placement_from=lo,placement_to=hi,rank=case when lo=hi then lo end
  where p.tournament_id=t.id and (case when t.team_mode='solo_1v1' then p.id=loser else p.team_id=loser end);
 update public.tournament_matches set status=case when result_reason='normal' then 'completed' else 'forfeit' end,winner_participant_id=record_tournament_match_result.winner_participant_id,winner_team_id=record_tournament_match_result.winner_team_id,completion_reason=result_reason,completed_at=clock_timestamp() where id=m.id;
 perform dominonline_private.advance_tournament_bracket(t.id);
 receipt:=jsonb_build_object('accepted',true,'conflict',false,'duplicate',false,'match_id',m.id,'tournament_id',t.id,'game_session_id',authoritative_game_session_id,'server_result_reference',server_result_reference,'winner_participant_id',winner_participant_id,'winner_team_id',winner_team_id,'reason',result_reason,'tournament_status',(select status from public.tournaments where id=t.id));
 insert into dominonline_private.tournament_result_receipts(match_id,result_payload,receipt) values(m.id,payload,receipt);
 insert into public.tournament_match_result_audit(tournament_match_id,source,submitted_result) values(m.id,'server',payload);
 return receipt;
end $$;

-- Keep legacy lifecycle for unmanaged/league tournaments, but freeze the managed bracket roster and results.
alter function dominonline_private.admin_tournament_action(uuid,text,jsonb) rename to foundation_admin_tournament_action;
revoke all on function dominonline_private.foundation_admin_tournament_action(uuid,text,jsonb) from public,anon,authenticated,service_role;
create function dominonline_private.admin_tournament_action(tournament_id uuid,action text,payload jsonb default '{}') returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;r jsonb;begin
 if not dominonline_private.tournament_admin() then raise exception using errcode='42501',message='tournament_admin_denied';end if;
 select * into t from public.tournaments x where x.id=tournament_id for update;
 if t.bracket_version=2 and action in('team','bracket','placement','complete') then raise exception 'tournament_authoritative_locked';end if;
 r:=dominonline_private.foundation_admin_tournament_action(tournament_id,action,payload);
 if action='start' and t.bracket_version=2 then perform dominonline_private.advance_tournament_bracket(t.id);end if;
 return r;
end $$;
-- Rebind the public SQL wrapper after the rename, otherwise its dependency follows the legacy OID.
create or replace function public.admin_tournament_action(tournament_id uuid,action text,payload jsonb default '{}') returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.admin_tournament_action(tournament_id,action,payload);$$;
grant execute on function dominonline_private.admin_tournament_action(uuid,text,jsonb) to authenticated;
revoke execute on function dominonline_private.admin_tournament_action(uuid,text,jsonb) from public,anon,service_role;

create function dominonline_private.report_tournament_dispute(tournament_match_id uuid,reason text) returns jsonb language plpgsql security definer set search_path='' as $$
declare m public.tournament_matches;aid uuid;begin
 if not dominonline_private.tournament_admin() then raise exception using errcode='42501',message='tournament_admin_denied';end if;
 if reason is null or char_length(btrim(reason)) not between 10 and 1000 then raise exception 'tournament_dispute_reason_required';end if;
 perform id from public.tournaments where id=(select tournament_id from public.tournament_matches where id=tournament_match_id) for update;
 select * into m from public.tournament_matches where id=tournament_match_id;
 if m.id is null then raise exception 'tournament_match_unavailable';end if;
 insert into public.tournament_match_result_audit(tournament_match_id,source,admin_user_id,reason,previous_result) values(m.id,'admin_dispute',auth.uid(),btrim(reason),(select result_payload from dominonline_private.tournament_result_receipts where match_id=m.id)) returning id into aid;
 return jsonb_build_object('audit_id',aid,'match_id',m.id,'destructive_correction',false);
end $$;

-- Extend the existing privacy-checked read model; full bracket labels do not depend on participant pagination.
alter function dominonline_private.get_tournament_details(uuid,integer) rename to foundation_get_tournament_details;
revoke all on function dominonline_private.foundation_get_tournament_details(uuid,integer) from public,anon,authenticated,service_role;
create function dominonline_private.get_tournament_details(tournament_id uuid,page_offset integer default 0) returns jsonb language plpgsql security definer set search_path='' as $$
declare r jsonb;begin
 r:=dominonline_private.foundation_get_tournament_details(tournament_id,page_offset);
 return r||jsonb_build_object('participant_labels',coalesce((select jsonb_object_agg(p.id::text,v.display_name||' (@'||v.username||')') from public.tournament_participants p join public.profiles v on v.id=p.user_id where p.tournament_id=get_tournament_details.tournament_id),'{}'),
 'match_audit',case when dominonline_private.tournament_admin() then coalesce((select jsonb_agg(j) from(select to_jsonb(a) j from public.tournament_match_result_audit a join public.tournament_matches m on m.id=a.tournament_match_id where m.tournament_id=get_tournament_details.tournament_id order by a.created_at desc,a.id limit 100) q),'[]') else '[]'::jsonb end);
end $$;
create or replace function public.get_tournament_details(tournament_id uuid,page_offset integer default 0) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.get_tournament_details(tournament_id,page_offset);$$;
revoke all on function dominonline_private.get_tournament_details(uuid,integer) from public,anon,service_role;
grant execute on function dominonline_private.get_tournament_details(uuid,integer) to authenticated;

create function public.generate_tournament_bracket(tournament_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.generate_tournament_bracket(tournament_id);$$;
create function public.assign_tournament_match(tournament_match_id uuid,game_session_id uuid,match_instance_id uuid,server_result_reference uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.assign_tournament_match(tournament_match_id,game_session_id,match_instance_id,server_result_reference);$$;
create function public.record_tournament_match_result(tournament_match_id uuid,authoritative_game_session_id uuid,match_instance_id uuid,server_result_reference uuid,winner_participant_id uuid default null,winner_team_id uuid default null,result_reason text default 'normal',result_metadata jsonb default '{}') returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.record_tournament_match_result(tournament_match_id,authoritative_game_session_id,match_instance_id,server_result_reference,winner_participant_id,winner_team_id,result_reason,result_metadata);$$;
create function public.retry_tournament_rewards(tournament_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.retry_tournament_rewards(tournament_id);$$;
create function public.report_tournament_dispute(tournament_match_id uuid,reason text) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.report_tournament_dispute(tournament_match_id,reason);$$;
do $$ declare f record;begin
 for f in select p.oid::regprocedure sig,p.proname from pg_proc p join pg_namespace n on n.oid=p.pronamespace where n.nspname in('public','dominonline_private') and p.proname in('tournament_server','advance_tournament_bracket','generate_tournament_bracket','assign_tournament_match','record_tournament_match_result','retry_tournament_rewards','report_tournament_dispute') loop
  execute format('revoke all on function %s from public,anon,authenticated,service_role',f.sig);
  if f.proname in('generate_tournament_bracket','retry_tournament_rewards','report_tournament_dispute') then execute format('grant execute on function %s to authenticated',f.sig);end if;
  if f.proname in('generate_tournament_bracket','assign_tournament_match','record_tournament_match_result','retry_tournament_rewards') then execute format('grant execute on function %s to service_role',f.sig);end if;
 end loop;
end $$;
comment on table public.tournament_matches is 'Authoritative version-2 bracket. Session UUIDs identify a match but confer no write authority; service_role-only result RPC.';
comment on table public.tournament_match_result_audit is 'Admin-only audit. Conflicts return accepted=false to retain audit; destructive downstream corrections are deferred.';
notify pgrst,'reload schema';
commit;
