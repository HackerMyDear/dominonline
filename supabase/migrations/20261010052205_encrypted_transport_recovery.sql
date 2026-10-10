-- Per-connection keys live only in an unexposed RLS table. The cleartext UE
-- Hello carries an opaque reference, never the admission bearer or AES key.
alter table dominonline_private.match_join_tickets
 add column encryption_reference uuid unique,
 add column encryption_key bytea check(octet_length(encryption_key)=32),
 add column encryption_claimed_at timestamptz,
 add column seat_index integer,
 add column team_index integer;
alter table public.match_sessions alter column build_version set default 'dominonline-2';
alter table public.match_sessions alter column protocol_version set default 2;

alter function dominonline_private.request_match_join(uuid) rename to transport_legacy_request_join;
revoke all on function dominonline_private.transport_legacy_request_join(uuid) from public,anon,authenticated,service_role;
create function dominonline_private.request_match_join(match_session_id uuid) returns jsonb
language plpgsql security definer set search_path='' as $$
declare j jsonb; ref uuid:=gen_random_uuid(); k bytea:=extensions.gen_random_bytes(32);begin
 j:=dominonline_private.transport_legacy_request_join(match_session_id);
 if j->>'build_version'<>'dominonline-2' or (j->>'protocol_version')::integer<>2 then raise exception 'match_version_mismatch';end if;
 update dominonline_private.match_join_tickets set encryption_reference=ref,encryption_key=k,
  seat_index=(j->>'seat_index')::integer,team_index=(j->>'team_index')::integer
 where token_hash=extensions.digest(j->>'join_token','sha256');
 return j||jsonb_build_object('encryption_token',match_session_id::text||'.'||ref::text,'encryption_key',encode(k,'hex'),'encryption','aes-256-gcm');
end$$;
revoke all on function dominonline_private.request_match_join(uuid) from public,anon,authenticated,service_role;
grant execute on function dominonline_private.request_match_join(uuid) to authenticated;
create or replace function public.request_match_join(match_session_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.request_match_join(match_session_id)$$;

alter function dominonline_private.match_server_command(uuid,uuid,text,text,jsonb) rename to transport_legacy_server_command;
-- The existing function qualifies its parameter with the old function name.
do $$begin execute replace(pg_get_functiondef('dominonline_private.transport_legacy_server_command(uuid,uuid,text,text,jsonb)'::regprocedure),'match_server_command.session_id','transport_legacy_server_command.session_id');end$$;
revoke all on function dominonline_private.transport_legacy_server_command(uuid,uuid,text,text,jsonb) from public,anon,authenticated,service_role;
create function dominonline_private.match_server_command(session_id uuid,instance_id uuid,server_proof text,action text,payload jsonb default '{}') returns jsonb
language plpgsql security definer set search_path='' as $$
#variable_conflict use_variable
declare s public.match_sessions;c dominonline_private.match_server_credentials;k dominonline_private.match_join_tickets;p public.match_session_players;r jsonb;ref text;
begin
 if payload is null or jsonb_typeof(payload)<>'object' or octet_length(payload::text)>8192 then raise exception 'match_payload_invalid';end if;
 select * into c from dominonline_private.match_server_credentials where match_server_credentials.session_id=match_server_command.session_id;
 if c.session_id is null or c.instance_id is distinct from instance_id or c.revoked_at is not null or server_proof is null or c.proof_hash is distinct from extensions.digest(server_proof,'sha256') then raise exception using errcode='42501',message='match_server_denied';end if;
 perform id from public.tournaments where id=(select tournament_id from public.match_sessions where id=session_id) for update;
 select * into s from public.match_sessions where id=session_id for update;
 -- Recheck the proof after the lock: recovery may have revoked it while we waited.
 select * into c from dominonline_private.match_server_credentials where match_server_credentials.session_id=s.id;
 if c.revoked_at is not null or s.expires_at<=clock_timestamp() or s.status in('failed','expired','cancelled') or not exists(select 1 from public.tournament_matches where id=s.tournament_match_id and game_session_id=s.id and match_instance_id=c.instance_id) then raise exception 'match_session_inactive';end if;
 if action='register' and (payload->>'encryption' is distinct from 'aes-256-gcm' or payload->>'build_version' is distinct from 'dominonline-2' or (payload->>'protocol_version')::integer is distinct from 2) then raise exception 'match_version_mismatch';end if;
 if action in('encryption_key','validate_join') then
  if s.build_version<>'dominonline-2' or s.protocol_version<>2 or c.registered_at is null or s.status not in('ready','players_connecting','in_progress') or s.last_heartbeat_at<clock_timestamp()-interval '90 second' then raise exception 'match_not_joinable';end if;
  ref:=payload->>'encryption_token';
  if ref is null or ref!~'^[a-f0-9-]{36}\.[a-f0-9-]{36}$' or split_part(ref,'.',1)<>s.id::text then raise exception 'match_encryption_denied';end if;
  select * into k from dominonline_private.match_join_tickets where encryption_reference=split_part(ref,'.',2)::uuid for update;
  select * into p from public.match_session_players where match_session_id=s.id and user_id=k.user_id for update;
  if k.session_id is distinct from s.id or k.encryption_key is null or k.consumed_at is not null or k.expires_at<=clock_timestamp() or not exists(select 1 from auth.sessions where id=k.auth_session_id and user_id=k.user_id)
   or p.id is null or p.assignment_status not in('assigned','disconnected') or (p.disconnected_at is not null and p.disconnected_at<clock_timestamp()-interval '120 second') or p.seat_index is distinct from k.seat_index or p.team_index is distinct from k.team_index then raise exception 'match_encryption_denied';end if;
  if action='encryption_key' then
   if k.encryption_claimed_at is not null then raise exception 'match_encryption_replayed';end if;
   update dominonline_private.match_join_tickets set encryption_claimed_at=clock_timestamp() where token_hash=k.token_hash;
   return jsonb_build_object('session_id',s.id,'encryption_key',encode(k.encryption_key,'hex'));
  end if;
  if k.encryption_claimed_at is null or k.token_hash is distinct from extensions.digest(payload->>'join_token','sha256') then raise exception 'match_encryption_denied';end if;
  if payload->>'build_version' is distinct from s.build_version or (payload->>'protocol_version')::integer is distinct from s.protocol_version then raise exception 'match_version_mismatch';end if;
 elsif action='completion_ack' then
  if s.status<>'completed' or not exists(select 1 from dominonline_private.tournament_result_receipts where match_id=s.tournament_match_id and receipt->>'game_session_id'=s.id::text and receipt->>'server_result_reference'=c.result_reference::text and (receipt->>'accepted')::boolean) then raise exception 'match_completion_unconfirmed';end if;
  return jsonb_build_object('session_id',s.id,'session_completed',true);
 end if;
 r:=dominonline_private.transport_legacy_server_command(session_id,instance_id,server_proof,action,payload);
 if action='validate_join' then update dominonline_private.match_join_tickets set encryption_key=null where token_hash=k.token_hash;end if;
 return r;
end$$;
revoke all on function dominonline_private.match_server_command(uuid,uuid,text,text,jsonb) from public,anon,authenticated,service_role;
grant execute on function dominonline_private.match_server_command(uuid,uuid,text,text,jsonb) to anon,authenticated,service_role;
create or replace function public.match_server_command(session_id uuid,instance_id uuid,server_proof text,action text,payload jsonb default '{}') returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.match_server_command(session_id,instance_id,server_proof,action,payload)$$;

-- Replacement is allowed only for a terminal session that never began gameplay.
-- Freeze/copy the original assignment; never recompute seeds, advance a bracket,
-- create a result or pay a reward. Started games always require human review.
create function dominonline_private.replace_pre_match_session(failed_session_id uuid) returns jsonb
language plpgsql security definer set search_path='' as $$
declare old public.match_sessions;next public.match_sessions;m public.tournament_matches;t public.tournaments;begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='match_allocator_denied';end if;
 select * into t from public.tournaments where id=(select tournament_id from public.match_sessions where id=failed_session_id) for update;
 select * into old from public.match_sessions where id=failed_session_id for update;
 if old.id is null or old.status not in('failed','expired') or old.started_at is not null then raise exception 'match_recovery_requires_review';end if;
 if old.metadata ? 'replacement_session_id' then
  select * into next from public.match_sessions where id=(old.metadata->>'replacement_session_id')::uuid;
  return to_jsonb(next)||jsonb_build_object('duplicate',true);
 end if;
 select * into m from public.tournament_matches where id=old.tournament_match_id for update;
 if t.status<>'in_progress' or m.status<>'in_progress' or m.game_session_id is distinct from old.id or m.match_instance_id is distinct from old.server_instance_id
  or m.winner_participant_id is not null or m.winner_team_id is not null or exists(select 1 from dominonline_private.tournament_result_receipts where match_id=m.id)
  or exists(select 1 from public.match_sessions where tournament_match_id=m.id and status not in('failed','expired','cancelled','completed')) then raise exception 'match_recovery_denied';end if;
 if (select count(*) from public.match_session_players where match_session_id=old.id)<>old.expected_player_count then raise exception 'match_assignment_invalid';end if;
 insert into public.match_sessions(tournament_id,tournament_match_id,session_type,status,expected_player_count,region,metadata)
 values(old.tournament_id,m.id,old.session_type,'requested',old.expected_player_count,old.region,jsonb_build_object('replaces_session_id',old.id)) returning * into next;
 insert into public.match_session_players(match_session_id,user_id,seat_index,team_index,participant_id,tournament_team_id)
 select next.id,user_id,seat_index,team_index,participant_id,tournament_team_id from public.match_session_players where match_session_id=old.id;
 update dominonline_private.match_server_credentials set revoked_at=coalesce(revoked_at,clock_timestamp()) where session_id=old.id;
 delete from dominonline_private.match_join_tickets where session_id=old.id;
 update public.match_session_players set assignment_status='revoked' where match_session_id=old.id;
 update public.match_sessions set metadata=metadata||jsonb_build_object('replacement_session_id',next.id) where id=old.id;
 -- Reset only the server assignment fields so the existing claim operation can
 -- assign the replacement. Opponents, round, slot, readiness and rules stay fixed.
 update public.tournament_matches set game_session_id=null,match_instance_id=null,server_result_reference=null,status='ready',started_at=null where id=m.id;
 return to_jsonb(next)||jsonb_build_object('duplicate',false);
end$$;
create function public.replace_pre_match_session(failed_session_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.replace_pre_match_session(failed_session_id)$$;
revoke all on function dominonline_private.replace_pre_match_session(uuid),public.replace_pre_match_session(uuid) from public,anon,authenticated,service_role;
grant execute on function dominonline_private.replace_pre_match_session(uuid),public.replace_pre_match_session(uuid) to service_role;
