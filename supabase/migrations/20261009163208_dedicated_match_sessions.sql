-- Provider-neutral allocation. Every privileged transition is serialized under tournament -> session locks.
create table public.match_sessions(
 id uuid primary key default gen_random_uuid(), tournament_id uuid references public.tournaments(id) on delete cascade,
 tournament_match_id uuid references public.tournament_matches(id) on delete cascade,
 session_type text not null check(session_type in('tournament','normal_online')),
 status text not null check(status in('requested','allocating','allocated','server_starting','ready','players_connecting','in_progress','completed','failed','expired','cancelled')),
 region text, server_instance_id uuid, host text, port integer check(port between 1024 and 65535),
 expected_player_count integer not null check(expected_player_count in(2,4)), connected_player_count integer not null default 0 check(connected_player_count between 0 and 4),
 build_version text not null default 'dominonline-1', protocol_version integer not null default 1,
 created_at timestamptz not null default clock_timestamp(), allocated_at timestamptz, ready_at timestamptz, started_at timestamptz,
 completed_at timestamptz, expires_at timestamptz not null default clock_timestamp()+interval '2 hour', last_heartbeat_at timestamptz,
 metadata jsonb not null default '{}', check(session_type<>'tournament' or (tournament_id is not null and tournament_match_id is not null)));
create unique index match_sessions_one_live_match on public.match_sessions(tournament_match_id) where status not in('failed','expired','cancelled','completed');
create index match_sessions_tournament on public.match_sessions(tournament_id);
create index match_sessions_expiration on public.match_sessions(expires_at) where status not in('failed','expired','cancelled','completed');
create table public.match_session_players(
 id uuid primary key default gen_random_uuid(), match_session_id uuid not null references public.match_sessions(id) on delete cascade,
 user_id uuid not null references auth.users(id) on delete cascade, seat_index integer not null check(seat_index between 0 and 3),
 team_index integer not null check(team_index=seat_index%2), participant_id uuid references public.tournament_participants(id) on delete cascade,
 tournament_team_id uuid references public.tournament_teams(id) on delete cascade,
 assignment_status text not null default 'assigned' check(assignment_status in('assigned','admitting','connected','disconnected','completed','revoked')),
 joined_at timestamptz, disconnected_at timestamptz, last_seen_at timestamptz,
 unique(match_session_id,user_id),unique(match_session_id,seat_index));
create index match_session_players_owner on public.match_session_players(user_id,match_session_id);
create index match_session_players_participant on public.match_session_players(participant_id);
create index match_session_players_team on public.match_session_players(tournament_team_id);
create table dominonline_private.match_server_credentials(
 session_id uuid primary key references public.match_sessions(id) on delete cascade, proof_hash bytea not null,
 instance_id uuid not null, result_reference uuid not null default gen_random_uuid(), startup_nonce uuid not null,
 registered_at timestamptz, revoked_at timestamptz);
create table dominonline_private.match_join_tickets(
 token_hash bytea primary key, session_id uuid not null references public.match_sessions(id) on delete cascade,
 user_id uuid not null references auth.users(id) on delete cascade, auth_session_id uuid not null,
 expires_at timestamptz not null, consumed_at timestamptz, admission_id uuid unique);
create index match_join_tickets_session on dominonline_private.match_join_tickets(session_id,user_id);
alter table public.match_sessions enable row level security;
alter table public.match_session_players enable row level security;
alter table dominonline_private.match_server_credentials enable row level security;
alter table dominonline_private.match_join_tickets enable row level security;
revoke all on public.match_sessions,public.match_session_players from anon,authenticated;
grant select on public.match_sessions,public.match_session_players to authenticated;
create policy assignment_read on public.match_session_players for select to authenticated using(user_id=(select auth.uid()) or (select dominonline_private.tournament_admin()));
create policy session_read on public.match_sessions for select to authenticated using((select dominonline_private.tournament_admin()) or exists(select 1 from public.match_session_players p where p.match_session_id=match_sessions.id and p.user_id=(select auth.uid())));
revoke all on dominonline_private.match_server_credentials,dominonline_private.match_join_tickets from public,anon,authenticated,service_role;

create function dominonline_private.allocate_match_server(tournament_match_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
#variable_conflict use_variable
declare t public.tournaments; m public.tournament_matches; s public.match_sessions; n integer;
begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='match_allocator_denied';end if;
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_matches where id=tournament_match_id) for update;
 select * into m from public.tournament_matches where id=tournament_match_id;
 if m.id is null then raise exception 'match_unavailable';end if;
 select * into s from public.match_sessions where match_sessions.tournament_match_id=m.id and status not in('failed','expired','cancelled','completed');
 if s.id is not null then return to_jsonb(s)||jsonb_build_object('duplicate',true);end if;
 -- Recovery does not fabricate or erase a result/session binding. Failed assignments require reviewed recovery.
 if not coalesce((dominonline_private.ops_launch(m.id)->>'can_launch')::boolean,false) then raise exception 'match_launch_not_eligible';end if;
 n:=case when t.team_mode='team_2v2' then 4 else 2 end;
 insert into public.match_sessions(tournament_id,tournament_match_id,session_type,status,expected_player_count) values(t.id,m.id,'tournament','requested',n) returning * into s;
 insert into public.match_session_players(match_session_id,user_id,seat_index,team_index,participant_id,tournament_team_id)
 select s.id,p.user_id,(row_number() over(partition by side order by p.id)-1)*2+side,side,p.id,p.team_id
 from (select p.*,case when p.id=m.participant_a_id or p.team_id=m.team_a_id then 0 else 1 end side from public.tournament_participants p
 where p.tournament_id=t.id and p.registration_status in('active','registered','checked_in') and(p.id in(m.participant_a_id,m.participant_b_id) or p.team_id in(m.team_a_id,m.team_b_id))) p;
 if (select count(*) from public.match_session_players where match_session_id=s.id)<>n then raise exception 'match_assignment_invalid';end if;
 return to_jsonb(s)||jsonb_build_object('duplicate',false);
end$$;
-- The worker creates a random 256-bit proof locally. Only its hash is stored; retries use the same proof/nonce/instance.
create function dominonline_private.claim_match_server(session_id uuid,instance_id uuid,startup_nonce uuid,server_proof text) returns jsonb language plpgsql security definer set search_path='' as $$
#variable_conflict use_variable
declare s public.match_sessions; c dominonline_private.match_server_credentials;
begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='match_allocator_denied';end if;
 if server_proof is null or server_proof!~'^[a-f0-9]{64}$' or instance_id is null or startup_nonce is null then raise exception 'match_claim_invalid';end if;
 perform id from public.tournaments where id=(select tournament_id from public.match_sessions where id=session_id) for update;
 select * into s from public.match_sessions where id=session_id for update;
 if s.id is null or s.expires_at<=clock_timestamp() or s.status not in('requested','allocating','allocated','server_starting','ready','players_connecting','in_progress') then raise exception 'match_claim_invalid';end if;
 select * into c from dominonline_private.match_server_credentials where match_server_credentials.session_id=s.id;
 if c.session_id is not null then
  if c.instance_id<>instance_id or c.startup_nonce<>startup_nonce or c.proof_hash<>extensions.digest(server_proof,'sha256') or c.revoked_at is not null then raise exception 'match_claim_conflict';end if;
  return to_jsonb(s);
 end if;
 insert into dominonline_private.match_server_credentials(session_id,instance_id,startup_nonce,proof_hash) values(s.id,instance_id,startup_nonce,extensions.digest(server_proof,'sha256')) returning * into c;
 perform dominonline_private.assign_tournament_match(s.tournament_match_id,s.id,c.instance_id,c.result_reference);
 update public.match_sessions set status='server_starting',server_instance_id=instance_id,allocated_at=clock_timestamp() where id=s.id returning * into s;
 return to_jsonb(s);
end$$;
create function dominonline_private.match_server_command(session_id uuid,instance_id uuid,server_proof text,action text,payload jsonb default '{}') returns jsonb language plpgsql security definer set search_path='' as $$
#variable_conflict use_variable
declare s public.match_sessions;c dominonline_private.match_server_credentials;t public.tournaments;m public.tournament_matches;
 p public.match_session_players; ticket dominonline_private.match_join_tickets; token text; receipt jsonb; cnt integer; aid uuid;
begin
 if payload is null or jsonb_typeof(payload)<>'object' or octet_length(payload::text)>8192 then raise exception 'match_payload_invalid';end if;
 -- Secret is checked before any public state or assignment is disclosed.
 select * into c from dominonline_private.match_server_credentials where match_server_credentials.session_id=match_server_command.session_id;
 if c.session_id is null or c.instance_id is distinct from instance_id or c.revoked_at is not null or server_proof is null or c.proof_hash is distinct from extensions.digest(server_proof,'sha256') then raise exception using errcode='42501',message='match_server_denied';end if;
 select * into t from public.tournaments where id=(select tournament_id from public.match_sessions where id=session_id) for update;
 select * into s from public.match_sessions where id=session_id for update;
 select * into m from public.tournament_matches where id=s.tournament_match_id;
 if s.expires_at<=clock_timestamp() or s.status in('failed','expired','cancelled') or m.game_session_id is distinct from s.id or m.match_instance_id is distinct from c.instance_id then raise exception 'match_session_inactive';end if;
 if action='register' then
  if (payload->>'startup_nonce')::uuid is distinct from c.startup_nonce or payload->>'build_version' is distinct from s.build_version or (payload->>'protocol_version')::integer is distinct from s.protocol_version
    or payload->>'map' is distinct from '/Game/Maps/CafeGameplay_V2' or payload->>'host' is null or payload->>'host'!~'^[a-zA-Z0-9.-]{1,253}$' or payload->>'port' is null or (payload->>'port')::integer not between 1024 and 65535 then raise exception 'match_registration_invalid';end if;
  if c.registered_at is null then
   if s.status<>'server_starting' then raise exception 'match_transition_invalid';end if;
   update public.match_sessions set host=payload->>'host',port=(payload->>'port')::integer,status='ready',ready_at=clock_timestamp(),last_heartbeat_at=clock_timestamp() where id=s.id returning * into s;
   update dominonline_private.match_server_credentials set registered_at=clock_timestamp() where match_server_credentials.session_id=s.id;
  elsif s.host is distinct from payload->>'host' or s.port is distinct from (payload->>'port')::integer then raise exception 'match_registration_conflict';end if;
 elsif c.registered_at is null then raise exception 'match_server_not_registered';
 elsif action='validate_join' then
  if s.status not in('ready','players_connecting','in_progress') or s.last_heartbeat_at<clock_timestamp()-interval '90 second' then raise exception 'match_not_joinable';end if;
  token:=payload->>'join_token';
  if token is null or token!~'^[a-f0-9]{64}$' then raise exception 'match_join_denied';end if;
  select * into ticket from dominonline_private.match_join_tickets where token_hash=extensions.digest(token,'sha256') for update;
  if ticket.session_id is distinct from s.id or ticket.expires_at<=clock_timestamp() or ticket.consumed_at is not null
   or not exists(select 1 from auth.sessions where id=ticket.auth_session_id and user_id=ticket.user_id)
   or (payload->>'user_id')::uuid is distinct from ticket.user_id then raise exception 'match_join_denied';end if;
  select * into p from public.match_session_players where match_session_id=s.id and user_id=ticket.user_id for update;
  if p.assignment_status not in('assigned','disconnected') or (p.disconnected_at is not null and p.disconnected_at<clock_timestamp()-interval '120 second')
   or (payload->>'seat_index')::integer is distinct from p.seat_index or (payload->>'team_index')::integer is distinct from p.team_index then raise exception 'match_join_denied';end if;
  aid:=gen_random_uuid();update dominonline_private.match_join_tickets set consumed_at=clock_timestamp(),admission_id=aid where token_hash=ticket.token_hash;
  update public.match_session_players set assignment_status='admitting',last_seen_at=clock_timestamp() where id=p.id;
  return jsonb_build_object('admission_id',aid,'session_id',s.id,'user_id',p.user_id,'seat_index',p.seat_index,'team_index',p.team_index,'expires_at',clock_timestamp()+interval '30 second');
 elsif action='connected' then
  if s.status not in('ready','players_connecting','in_progress') then raise exception 'match_transition_invalid';end if;
  select * into ticket from dominonline_private.match_join_tickets where admission_id=(payload->>'admission_id')::uuid and match_join_tickets.session_id=s.id;
  if ticket.admission_id is null or ticket.consumed_at<clock_timestamp()-interval '30 second' then raise exception 'match_admission_expired';end if;
  update public.match_session_players set assignment_status='connected',joined_at=coalesce(joined_at,clock_timestamp()),disconnected_at=null,last_seen_at=clock_timestamp() where match_session_id=s.id and user_id=ticket.user_id and assignment_status='admitting';
  if not found then raise exception 'match_admission_denied';end if;
  update public.match_sessions set status=case when status='in_progress' then status else 'players_connecting' end where id=s.id;
 elsif action='disconnected' then
  update public.match_session_players set assignment_status='disconnected',disconnected_at=clock_timestamp(),last_seen_at=clock_timestamp() where match_session_id=s.id and user_id=(payload->>'user_id')::uuid and assignment_status in('connected','admitting');
 elsif action='heartbeat' then
  if s.status not in('ready','players_connecting','in_progress','completed') then raise exception 'match_transition_invalid';end if;
  select count(*) into cnt from public.match_session_players where match_session_id=s.id and assignment_status='connected';
  if (payload->>'connected_player_count')::integer is distinct from cnt then raise exception 'match_heartbeat_count_mismatch';end if;
  if payload->>'state'='in_progress' and s.status<>'in_progress' then
   if s.status<>'players_connecting' or cnt<>s.expected_player_count then raise exception 'match_start_denied';end if;
   update public.match_sessions set status='in_progress',started_at=clock_timestamp() where id=s.id;
  elsif payload->>'state' is distinct from s.status then raise exception 'match_transition_invalid';end if;
  update public.match_sessions set connected_player_count=cnt,last_heartbeat_at=clock_timestamp() where id=s.id;
 elsif action='result' then
  if s.status not in('in_progress','completed') or (s.status='in_progress' and s.last_heartbeat_at<clock_timestamp()-interval '90 second') then raise exception 'match_result_session_invalid';end if;
  if (payload->>'tournament_match_id')::uuid is distinct from m.id or (payload->>'authoritative_game_session_id')::uuid is distinct from s.id
   or (payload->>'match_instance_id')::uuid is distinct from c.instance_id or (payload->>'server_result_reference')::uuid is distinct from c.result_reference then raise exception 'tournament_session_mismatch';end if;
  -- Existing result function owns winner validation, idempotency, advancement and rewards. No duplicated rules.
  perform set_config('dominonline.scoped_session',s.id::text,true);
  perform set_config('dominonline.scoped_proof',server_proof,true);
  receipt:=dominonline_private.record_tournament_match_result(m.id,s.id,c.instance_id,c.result_reference,(payload->>'winner_participant_id')::uuid,(payload->>'winner_team_id')::uuid,payload->>'result_reason',coalesce(payload->'result_metadata','{}'));
  perform set_config('dominonline.scoped_session','',true);perform set_config('dominonline.scoped_proof','',true);
  if (receipt->>'accepted')::boolean then
   update public.match_sessions set status='completed',completed_at=coalesce(completed_at,clock_timestamp()) where id=s.id;
   update public.match_session_players set assignment_status='completed' where match_session_id=s.id;
  end if;return receipt;
 elsif action='failure' then
  if s.status='completed' then raise exception 'match_transition_invalid';end if;
  update public.match_sessions set status='failed',metadata=jsonb_build_object('reason','server_reported_failure','requires_review',s.started_at is not null) where id=s.id;
  update dominonline_private.match_server_credentials set revoked_at=clock_timestamp() where match_server_credentials.session_id=s.id;
 else raise exception 'match_action_invalid';end if;
 select * into s from public.match_sessions where id=session_id;
 return jsonb_build_object('session',to_jsonb(s),'match',to_jsonb(m),'team_mode',t.team_mode,'players',coalesce((select jsonb_agg(to_jsonb(p) order by p.seat_index) from public.match_session_players p where p.match_session_id=s.id),'[]'));
end$$;

create function dominonline_private.request_match_join(match_session_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
#variable_conflict use_variable
declare u uuid:=auth.uid(); a uuid; s public.match_sessions;p public.match_session_players; token text; expiry timestamptz;
begin
 a:=(auth.jwt()->>'session_id')::uuid;
 if u is null or a is null or not exists(select 1 from auth.sessions where id=a and user_id=u) then raise exception using errcode='42501',message='match_auth_session_required';end if;
 perform id from public.tournaments where id=(select tournament_id from public.match_sessions where id=match_session_id) for update;
 select * into s from public.match_sessions where id=match_session_id for update;
 select * into p from public.match_session_players where match_session_players.match_session_id=s.id and user_id=u for update;
 if p.assignment_status='admitting' and p.last_seen_at<clock_timestamp()-interval '30 second' then update public.match_session_players set assignment_status='disconnected',disconnected_at=clock_timestamp() where id=p.id returning * into p;end if;
 if s.id is null or p.id is null or s.status not in('ready','players_connecting','in_progress') or s.expires_at<=clock_timestamp() or s.last_heartbeat_at<clock_timestamp()-interval '90 second'
  or p.assignment_status not in('assigned','disconnected') or (p.disconnected_at is not null and p.disconnected_at<clock_timestamp()-interval '120 second')
  or not exists(select 1 from public.tournament_matches where id=s.tournament_match_id and game_session_id=s.id and status='in_progress') then raise exception 'match_join_denied';end if;
 -- At most one usable ticket per owner/session. Consumed tokens remain hashed for replay denial.
 delete from dominonline_private.match_join_tickets where session_id=s.id and user_id=u and consumed_at is null;
 token:=encode(extensions.gen_random_bytes(32),'hex');expiry:=clock_timestamp()+interval '90 second';
 insert into dominonline_private.match_join_tickets(token_hash,session_id,user_id,auth_session_id,expires_at) values(extensions.digest(token,'sha256'),s.id,u,a,expiry);
 return jsonb_build_object('session_id',s.id,'user_id',u,'host',s.host,'port',s.port,'join_token',token,'seat_index',p.seat_index,'team_index',p.team_index,'expires_at',expiry,'build_version',s.build_version,'protocol_version',s.protocol_version);
end$$;
create function dominonline_private.get_match_routing(tournament_match_id uuid) returns jsonb language plpgsql stable security definer set search_path='' as $$
#variable_conflict use_variable
declare s public.match_sessions;u uuid:=auth.uid();begin
 if u is null then raise exception using errcode='42501',message='match_auth_required';end if;
 select * into s from public.match_sessions where match_sessions.tournament_match_id=get_match_routing.tournament_match_id order by created_at desc,id limit 1;
 if s.id is null then return jsonb_build_object('state','awaiting_allocation');end if;
 if not dominonline_private.tournament_admin() and not exists(select 1 from public.match_session_players where match_session_id=s.id and user_id=u) then raise exception using errcode='42501',message='match_read_denied';end if;
 return jsonb_build_object('session',to_jsonb(s),'player',(select to_jsonb(p) from public.match_session_players p where p.match_session_id=s.id and p.user_id=u));
end$$;
create function dominonline_private.expire_match_sessions() returns jsonb language plpgsql security definer set search_path='' as $$
#variable_conflict use_variable
declare s public.match_sessions;n integer:=0;begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='match_allocator_denied';end if;
 for s in select * from public.match_sessions where status not in('completed','failed','expired','cancelled') and(expires_at<=clock_timestamp() or coalesce(last_heartbeat_at,allocated_at,created_at)<clock_timestamp()-(case when status in('requested','allocating','allocated','server_starting') then interval '3 minute' else interval '90 second' end)
  or (started_at is null and ready_at<clock_timestamp()-interval '3 minute')) order by tournament_id,id limit 100 loop
  perform id from public.tournaments where id=s.tournament_id for update;
  select * into s from public.match_sessions where id=s.id for update;
  if s.status in('completed','failed','expired','cancelled') then continue;end if;
  if s.expires_at>clock_timestamp() and coalesce(s.last_heartbeat_at,s.allocated_at,s.created_at)>=clock_timestamp()-(case when s.status in('requested','allocating','allocated','server_starting') then interval '3 minute' else interval '90 second' end) and not coalesce((s.started_at is null and s.ready_at<clock_timestamp()-interval '3 minute'),false) then continue;end if;
  update public.match_sessions set status=case when expires_at<=clock_timestamp() then 'expired' else 'failed' end,metadata=jsonb_build_object('reason','stale_or_start_timeout','requires_review',started_at is not null) where id=s.id;
  update dominonline_private.match_server_credentials set revoked_at=clock_timestamp() where session_id=s.id;
  update public.match_session_players set assignment_status='revoked' where match_session_id=s.id;
  n:=n+1;
 end loop;
 delete from dominonline_private.match_join_tickets where expires_at<clock_timestamp()-interval '1 hour';
 return jsonb_build_object('expired_count',n,'automatic_result_written',false);
end$$;
-- Public invoker wrappers. Scoped server proof endpoints deliberately accept a publishable API key, never a player identity as server authority.
create function public.allocate_match_server(tournament_match_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.allocate_match_server(tournament_match_id)$$;
create function public.claim_match_server(session_id uuid,instance_id uuid,startup_nonce uuid,server_proof text) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.claim_match_server(session_id,instance_id,startup_nonce,server_proof)$$;
create function public.match_server_command(session_id uuid,instance_id uuid,server_proof text,action text,payload jsonb default '{}') returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.match_server_command(session_id,instance_id,server_proof,action,payload)$$;
create function public.request_match_join(match_session_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.request_match_join(match_session_id)$$;
create function public.get_match_routing(tournament_match_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.get_match_routing(tournament_match_id)$$;
create function public.expire_match_sessions() returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.expire_match_sessions()$$;
do $$declare f record;roles text;begin
 for f in select p.oid,n.nspname,p.proname from pg_proc p join pg_namespace n on n.oid=p.pronamespace where n.nspname in('public','dominonline_private') and p.proname in('allocate_match_server','claim_match_server','match_server_command','request_match_join','get_match_routing','expire_match_sessions') loop
  execute format('revoke all on function %s from public,anon,authenticated,service_role',f.oid::regprocedure);
  roles:=case when f.proname='match_server_command' then 'anon,authenticated,service_role' when f.proname in('request_match_join','get_match_routing') then 'authenticated' else 'service_role' end;
  execute format('grant execute on function %s to %s',f.oid::regprocedure,roles);
 end loop;
end$$;

grant usage on schema dominonline_private to anon;

-- Protect the established service RPC too: scoped sessions cannot submit results before gameplay or after failure.
alter function dominonline_private.record_tournament_match_result(uuid,uuid,uuid,uuid,uuid,uuid,text,jsonb) rename to routing_legacy_record_result;
do $$begin execute replace(pg_get_functiondef('dominonline_private.routing_legacy_record_result(uuid,uuid,uuid,uuid,uuid,uuid,text,jsonb)'::regprocedure),'record_tournament_match_result.','routing_legacy_record_result.');end$$;
revoke all on function dominonline_private.routing_legacy_record_result(uuid,uuid,uuid,uuid,uuid,uuid,text,jsonb) from public,anon,authenticated,service_role;
create function dominonline_private.record_tournament_match_result(tournament_match_id uuid,authoritative_game_session_id uuid,match_instance_id uuid,server_result_reference uuid,winner_participant_id uuid default null,winner_team_id uuid default null,result_reason text default 'normal',result_metadata jsonb default '{}') returns jsonb language plpgsql security definer set search_path='' as $$
#variable_conflict use_variable
declare s public.match_sessions;begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='tournament_server_denied';end if;
 perform id from public.tournaments where id=(select tournament_id from public.tournament_matches where id=tournament_match_id) for update;
 select * into s from public.match_sessions where match_sessions.tournament_match_id=record_tournament_match_result.tournament_match_id order by created_at desc,id limit 1 for update;
 if s.id is not null and(s.id is distinct from authoritative_game_session_id or s.server_instance_id is distinct from match_instance_id or s.status not in('in_progress','completed')) then raise exception 'match_result_session_invalid';end if;
 return dominonline_private.routing_legacy_record_result(tournament_match_id,authoritative_game_session_id,match_instance_id,server_result_reference,winner_participant_id,winner_team_id,result_reason,result_metadata);
end$$;
create or replace function public.record_tournament_match_result(tournament_match_id uuid,authoritative_game_session_id uuid,match_instance_id uuid,server_result_reference uuid,winner_participant_id uuid default null,winner_team_id uuid default null,result_reason text default 'normal',result_metadata jsonb default '{}') returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.record_tournament_match_result(tournament_match_id,authoritative_game_session_id,match_instance_id,server_result_reference,winner_participant_id,winner_team_id,result_reason,result_metadata)$$;
revoke all on function dominonline_private.record_tournament_match_result(uuid,uuid,uuid,uuid,uuid,uuid,text,jsonb) from public,anon,authenticated;
grant execute on function dominonline_private.record_tournament_match_result(uuid,uuid,uuid,uuid,uuid,uuid,text,jsonb) to service_role;

-- Only the proof-gated command sets this context; direct client calls retain their existing EXECUTE denials.
create or replace function dominonline_private.tournament_server() returns boolean language sql stable security definer set search_path='' as $$
 select current_setting('role',true)='service_role' or exists(
 select 1 from dominonline_private.match_server_credentials c join public.match_sessions s on s.id=c.session_id
 where c.session_id::text=current_setting('dominonline.scoped_session',true)
 and c.proof_hash=extensions.digest(current_setting('dominonline.scoped_proof',true),'sha256')
 and c.revoked_at is null and s.expires_at>clock_timestamp() and s.status in('in_progress','completed'));
$$;

alter function dominonline_private.get_tournament_operations(uuid) rename to routing_legacy_operations;
revoke all on function dominonline_private.routing_legacy_operations(uuid) from public,anon,authenticated,service_role;
create function dominonline_private.get_tournament_operations(tournament_id uuid) returns jsonb language plpgsql stable security definer set search_path='' as $$
declare r jsonb;begin
 r:=dominonline_private.routing_legacy_operations(tournament_id);
 return jsonb_set(r,'{matches}',coalesce((select jsonb_agg(x||jsonb_build_object('session_status',s.status,'session_id',s.id,'connected_players',coalesce(s.connected_player_count,0),'server_heartbeat',s.last_heartbeat_at))
 from jsonb_array_elements(r->'matches') x left join lateral(select * from public.match_sessions where tournament_match_id=(x->>'match_id')::uuid order by created_at desc,id limit 1) s on true),'[]'));
end$$;
create or replace function public.get_tournament_operations(tournament_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.get_tournament_operations(tournament_id)$$;
revoke all on function dominonline_private.get_tournament_operations(uuid) from public,anon,service_role;
grant execute on function dominonline_private.get_tournament_operations(uuid) to authenticated;
