-- Operational opt-in leaves existing solo/legacy tournaments and result mathematics intact.
begin;
alter table public.tournaments add column operations_enabled boolean not null default false,
 add column team_entry_fee_policy text not null default 'per_player' check(team_entry_fee_policy in('per_player','per_team')),
 add column check_in_required boolean not null default false,add column check_in_opens_at timestamptz,add column check_in_closes_at timestamptz,
 add column check_in_mode text not null default 'individual' check(check_in_mode in('individual','team')),
 add column no_show_policy text not null default 'manual_admin' check(no_show_policy in('manual_admin','auto_forfeit_after_grace')),
 add constraint tournament_check_window check((not check_in_required) or(check_in_opens_at is not null and check_in_closes_at is not null and check_in_opens_at<check_in_closes_at));
alter table public.tournament_teams add column status text not null default 'registered' check(status in('forming','ready','registered','locked','eliminated','withdrawn')),
 add column registered_at timestamptz,add column locked_at timestamptz;
update public.tournament_teams z set status='locked',locked_at=now() from public.tournaments t where t.id=z.tournament_id and t.status not in('draft','registration_open');
alter table public.tournament_matches add column ready_window_opens_at timestamptz,add column ready_deadline_at timestamptz,add column grace_deadline_at timestamptz,
 add column schedule_revision integer not null default 0 check(schedule_revision>=0),
 add constraint tournament_match_ready_window check((scheduled_at is null and ready_window_opens_at is null and ready_deadline_at is null and grace_deadline_at is null) or
 (ready_window_opens_at is null and ready_deadline_at is null and grace_deadline_at is null) or
 (scheduled_at is not null and ready_window_opens_at is not null and ready_deadline_at is not null and grace_deadline_at is not null and ready_window_opens_at<=scheduled_at and scheduled_at<=ready_deadline_at and ready_deadline_at<=grace_deadline_at));
create table public.tournament_team_members(
 tournament_id uuid not null references public.tournaments(id) on delete cascade,team_id uuid not null,user_id uuid not null references auth.users(id) on delete cascade,
 joined_at timestamptz not null default now(),primary key(tournament_id,user_id),unique(team_id,user_id),foreign key(tournament_id,team_id) references public.tournament_teams(tournament_id,id) on delete cascade
);
create index tournament_members_user_idx on public.tournament_team_members(user_id,team_id);
insert into public.tournament_team_members(tournament_id,team_id,user_id) select tournament_id,team_id,user_id from public.tournament_participants where team_id is not null;
create table public.tournament_team_invitations(
 id uuid primary key default gen_random_uuid(),tournament_id uuid not null references public.tournaments(id) on delete cascade,team_id uuid not null,
 inviter_user_id uuid not null references auth.users(id) on delete cascade,invitee_user_id uuid not null references auth.users(id) on delete cascade,
 status text not null default 'pending' check(status in('pending','accepted','declined','expired','cancelled')),request_id uuid not null,
 created_at timestamptz not null default now(),expires_at timestamptz not null,responded_at timestamptz,check(inviter_user_id<>invitee_user_id),
 foreign key(tournament_id,team_id) references public.tournament_teams(tournament_id,id) on delete cascade,unique(inviter_user_id,request_id)
);
create index tournament_invites_team_idx on public.tournament_team_invitations(team_id,status);
create index tournament_invites_recipient_idx on public.tournament_team_invitations(invitee_user_id,status,created_at desc);
create unique index tournament_invites_pending_idx on public.tournament_team_invitations(team_id,invitee_user_id) where status='pending';
create table public.tournament_check_ins(tournament_id uuid not null references public.tournaments(id) on delete cascade,user_id uuid not null references auth.users(id) on delete cascade,
 checked_in_at timestamptz not null default now(),primary key(tournament_id,user_id),foreign key(tournament_id,user_id) references public.tournament_participants(tournament_id,user_id) on delete cascade);
create index tournament_checkins_user_idx on public.tournament_check_ins(user_id,tournament_id);
create table public.tournament_match_readiness(match_id uuid not null references public.tournament_matches(id) on delete cascade,user_id uuid not null references auth.users(id) on delete cascade,
 schedule_revision integer not null,ready_at timestamptz not null default now(),primary key(match_id,user_id));
create index tournament_readiness_user_idx on public.tournament_match_readiness(user_id,match_id);
create table public.player_notifications(
 id uuid primary key default gen_random_uuid(),user_id uuid not null references auth.users(id) on delete cascade,
 type text not null check(type in('team_invite','team_invite_accepted','team_invite_declined','tournament_registered','check_in_open','check_in_reminder','match_scheduled','upcoming_match_reminder','match_ready_window','opponent_ready','match_starting','match_result','advanced_round','eliminated','tournament_completed','reward_received')),
 title text not null check(char_length(title) between 1 and 120),body text not null check(char_length(body)<=1000),
 reference_type text not null check(reference_type in('tournament','team','match')),reference_id uuid not null,tournament_id uuid not null references public.tournaments(id) on delete cascade,
 is_read boolean not null default false,created_at timestamptz not null default now(),expires_at timestamptz,
 metadata jsonb not null default '{}' check(jsonb_typeof(metadata)='object' and octet_length(metadata::text)<=2048),dedupe_key text not null check(char_length(dedupe_key)<=180),unique(user_id,dedupe_key)
);
create index player_notifications_feed_idx on public.player_notifications(user_id,created_at desc,id);
create index player_notifications_tournament_idx on public.player_notifications(tournament_id);
create table dominonline_private.tournament_operation_receipts(user_id uuid not null references auth.users(id) on delete cascade,request_id uuid not null,
 operation text not null,payload jsonb not null,receipt jsonb not null,tournament_id uuid not null references public.tournaments(id) on delete cascade,primary key(user_id,request_id));
create index tournament_operation_receipts_tournament_idx on dominonline_private.tournament_operation_receipts(tournament_id);
create table dominonline_private.tournament_operations_audit(id uuid primary key default gen_random_uuid(),tournament_id uuid not null references public.tournaments(id) on delete cascade,
 actor_id uuid references auth.users(id) on delete set null,action text not null,reference_id uuid,payload jsonb not null default '{}',created_at timestamptz not null default now());
create index tournament_operations_audit_tournament_idx on dominonline_private.tournament_operations_audit(tournament_id,created_at desc);
create index tournament_operations_audit_actor_idx on dominonline_private.tournament_operations_audit(actor_id);
do $$declare n text;begin
 foreach n in array array['tournament_team_members','tournament_team_invitations','tournament_check_ins','tournament_match_readiness','player_notifications'] loop
  execute format('alter table public.%I enable row level security',n);execute format('revoke all on public.%I from public,anon,authenticated,service_role',n);
  execute format('grant select on public.%I to authenticated',n);execute format('grant select,insert,update,delete on public.%I to service_role',n);
 end loop;
 foreach n in array array['tournament_operation_receipts','tournament_operations_audit'] loop
  execute format('alter table dominonline_private.%I enable row level security',n);execute format('revoke all on dominonline_private.%I from public,anon,authenticated,service_role',n);
  execute format('grant select,insert,update,delete on dominonline_private.%I to service_role',n);
 end loop;
end$$;
create policy operations_members_read on public.tournament_team_members for select to authenticated using(user_id=(select auth.uid()) or(select dominonline_private.tournament_admin()));
create policy operations_invites_read on public.tournament_team_invitations for select to authenticated using(inviter_user_id=(select auth.uid()) or invitee_user_id=(select auth.uid()) or(select dominonline_private.tournament_admin()));
create policy operations_checkins_read on public.tournament_check_ins for select to authenticated using(user_id=(select auth.uid()) or(select dominonline_private.tournament_admin()));
create policy operations_ready_read on public.tournament_match_readiness for select to authenticated using(user_id=(select auth.uid()) or(select dominonline_private.tournament_admin()));
create policy own_notifications_read on public.player_notifications for select to authenticated using(user_id=(select auth.uid()));

create function dominonline_private.ops_auth() returns uuid language plpgsql security definer set search_path='' as $$declare u uuid:=auth.uid();begin
 if u is null or not exists(select 1 from public.profiles where id=u) then raise exception 'tournament_auth_required';end if;return u;end$$;
create function dominonline_private.ops_open(t public.tournaments) returns void language plpgsql set search_path='' as $$begin
 if t.id is null or not t.is_visible or t.status<>'registration_open' or clock_timestamp()<t.registration_start or clock_timestamp()>=t.registration_end then raise exception 'tournament_registration_closed';end if;end$$;
create function dominonline_private.ops_replay(req uuid,op text,data jsonb) returns jsonb language plpgsql security definer set search_path='' as $$declare r dominonline_private.tournament_operation_receipts;begin
 if req is null or req='00000000-0000-0000-0000-000000000000'::uuid then raise exception 'tournament_invalid_request';end if;
 select * into r from dominonline_private.tournament_operation_receipts where user_id=auth.uid() and request_id=req;
 if r.request_id is null then return null;end if;if r.operation<>op or r.payload<>data then raise exception 'tournament_request_conflict';end if;return r.receipt||jsonb_build_object('duplicate',true);end$$;
create function dominonline_private.ops_receipt(tid uuid,req uuid,op text,data jsonb,r jsonb) returns jsonb language plpgsql security definer set search_path='' as $$begin
 insert into dominonline_private.tournament_operation_receipts values(auth.uid(),req,op,data,r,tid);return r||jsonb_build_object('duplicate',false);end$$;
create function dominonline_private.ops_notify(u uuid,tid uuid,kind text,refkind text,ref uuid,key text,body text default '') returns void language sql security definer set search_path='' as $$
 insert into public.player_notifications(user_id,tournament_id,type,title,body,reference_type,reference_id,dedupe_key) values(u,tid,kind,kind,body,refkind,ref,key) on conflict(user_id,dedupe_key) do nothing;
$$;
create function dominonline_private.ops_team_json(team uuid) returns jsonb language sql stable security definer set search_path='' as $$
 select to_jsonb(z)||jsonb_build_object('members',coalesce((select jsonb_agg(jsonb_build_object('user_id',m.user_id,'username',p.username,'display_name',p.display_name,'captain',m.user_id=z.captain_user_id,'checked_in',c.user_id is not null) order by m.joined_at,m.user_id)
 from public.tournament_team_members m join public.profiles p on p.id=m.user_id left join public.tournament_check_ins c on c.tournament_id=m.tournament_id and c.user_id=m.user_id where m.team_id=z.id),'[]'),
 'checked_in_count',(select count(*) from public.tournament_team_members m join public.tournament_check_ins c on c.tournament_id=m.tournament_id and c.user_id=m.user_id where m.team_id=z.id)) from public.tournament_teams z where z.id=team;
$$;
create function dominonline_private.create_tournament_team(tournament_id uuid,team_name text,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;team uuid;r jsonb;data jsonb:=jsonb_build_object('tournament_id',tournament_id,'name',btrim(team_name));begin
 select * into t from public.tournaments where id=tournament_id for update;r:=dominonline_private.ops_replay(request_id,'create_team',data);if r is not null then return r;end if;
 perform dominonline_private.ops_open(t);if t.team_mode<>'team_2v2' then raise exception 'tournament_team_only';end if;
 if team_name is null or char_length(btrim(team_name)) not between 1 and 80 then raise exception 'tournament_invalid_team_name';end if;
 if exists(select 1 from public.tournament_team_members where tournament_team_members.tournament_id=t.id and user_id=u) or exists(select 1 from public.tournament_participants where tournament_participants.tournament_id=t.id and user_id=u) then raise exception 'tournament_already_in_team';end if;
 if (select count(*) from public.tournament_teams where tournament_teams.tournament_id=t.id)>=1024 then raise exception 'tournament_full';end if;
 if not t.operations_enabled and exists(select 1 from public.tournament_participants where tournament_participants.tournament_id=t.id) then raise exception 'tournament_config_locked';end if;
 update public.tournaments set operations_enabled=true,check_in_mode='team' where id=t.id;
 insert into public.tournament_teams(tournament_id,name,captain_user_id,status) values(t.id,btrim(team_name),u,'forming') returning id into team;
 insert into public.tournament_team_members values(t.id,team,u,now());
 return dominonline_private.ops_receipt(t.id,request_id,'create_team',data,jsonb_build_object('team_id',team,'tournament_id',t.id));end$$;

create function dominonline_private.invite_tournament_teammate(team_id uuid,username text,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;z public.tournament_teams;v uuid;inv uuid;r jsonb;data jsonb:=jsonb_build_object('team_id',team_id,'username',lower(btrim(username)));begin
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_teams where id=team_id) for update;
 r:=dominonline_private.ops_replay(request_id,'invite',data);if r is not null then return r;end if;perform dominonline_private.ops_open(t);
 select * into z from public.tournament_teams where id=team_id;
 if z.captain_user_id is distinct from u or z.status<>'forming' then raise exception 'tournament_captain_required';end if;
 select id into v from public.profiles where lower(profiles.username)=lower(btrim(invite_tournament_teammate.username));
 if v is null or v=u then raise exception 'tournament_invalid_invitee';end if;
 if exists(select 1 from public.tournament_team_members where tournament_id=t.id and user_id=v) or exists(select 1 from public.tournament_participants where tournament_id=t.id and user_id=v) then raise exception 'tournament_already_in_team';end if;
 update public.tournament_team_invitations set status='expired',responded_at=now() where tournament_team_invitations.team_id=z.id and status='pending' and expires_at<=clock_timestamp();
 select id into inv from public.tournament_team_invitations where tournament_team_invitations.team_id=z.id and invitee_user_id=v and status='pending';
 if inv is null then
  if (select count(*) from public.tournament_team_invitations where tournament_team_invitations.team_id=z.id and status='pending')>=10 then raise exception 'tournament_invite_limit';end if;
  insert into public.tournament_team_invitations(tournament_id,team_id,inviter_user_id,invitee_user_id,request_id,expires_at) values(t.id,z.id,u,v,request_id,least(t.registration_end,clock_timestamp()+interval '24 hour')) returning id into inv;
  perform dominonline_private.ops_notify(v,t.id,'team_invite','team',z.id,'invite:'||inv,z.name);
 end if;
 return dominonline_private.ops_receipt(t.id,request_id,'invite',data,jsonb_build_object('invitation_id',inv,'team_id',z.id));end$$;
create function dominonline_private.respond_to_team_invitation(invitation_id uuid,accept boolean) returns jsonb language plpgsql security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;i public.tournament_team_invitations;z public.tournament_teams;begin
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_team_invitations where id=invitation_id) for update;
 select * into i from public.tournament_team_invitations where id=invitation_id;
 if i.invitee_user_id is distinct from u or accept is null then raise exception 'tournament_invite_denied';end if;
 if i.status=(case when accept then 'accepted' else 'declined' end) then return jsonb_build_object('invitation_id',i.id,'status',i.status,'duplicate',true);end if;
 perform dominonline_private.ops_open(t);if i.status<>'pending' or i.expires_at<=clock_timestamp() then raise exception 'tournament_invite_expired';end if;
 select * into z from public.tournament_teams where id=i.team_id;
 if accept then
  if z.status<>'forming' or (select count(*) from public.tournament_team_members where team_id=z.id)>=2 then raise exception 'tournament_team_full';end if;
  if exists(select 1 from public.tournament_team_members where tournament_id=t.id and user_id=u) or exists(select 1 from public.tournament_participants where tournament_id=t.id and user_id=u) then raise exception 'tournament_already_in_team';end if;
  insert into public.tournament_team_members values(t.id,z.id,u,now());update public.tournament_teams set status='ready' where id=z.id;
  update public.tournament_team_invitations set status='cancelled',responded_at=now() where team_id=z.id and status='pending' and id<>i.id;
 end if;
 update public.tournament_team_invitations set status=case when accept then 'accepted' else 'declined' end,responded_at=now() where id=i.id;
 perform dominonline_private.ops_notify(i.inviter_user_id,t.id,case when accept then 'team_invite_accepted' else 'team_invite_declined' end,'team',z.id,'respond:'||i.id,z.name);
 return jsonb_build_object('invitation_id',i.id,'status',case when accept then 'accepted' else 'declined' end,'duplicate',false);end$$;
create function dominonline_private.manage_tournament_team(team_id uuid,action text,target_user_id uuid,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;z public.tournament_teams;r jsonb;data jsonb:=jsonb_build_object('team_id',team_id,'action',action,'target',target_user_id);begin
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_teams where id=team_id) for update;
 r:=dominonline_private.ops_replay(request_id,'manage_team',data);if r is not null then return r;end if;perform dominonline_private.ops_open(t);
 select * into z from public.tournament_teams where id=team_id;
 if z.status not in('forming','ready') or not exists(select 1 from public.tournament_team_members where tournament_team_members.team_id=z.id and user_id=u) then raise exception 'tournament_roster_locked';end if;
 if action='transfer_captain' then
  if z.captain_user_id<>u or target_user_id is null or target_user_id=u or not exists(select 1 from public.tournament_team_members where tournament_team_members.team_id=z.id and user_id=target_user_id) then raise exception 'tournament_captain_required';end if;
  update public.tournament_teams set captain_user_id=target_user_id where id=z.id;
 elsif action='leave' then
  if z.captain_user_id=u and (select count(*) from public.tournament_team_members where tournament_team_members.team_id=z.id)>1 then raise exception 'tournament_transfer_before_leave';end if;
  delete from public.tournament_team_members where tournament_team_members.team_id=z.id and user_id=u;
  if z.captain_user_id=u then delete from public.tournament_teams where id=z.id;else update public.tournament_teams set status='forming' where id=z.id;end if;
 else raise exception 'tournament_invalid_action';end if;
 insert into dominonline_private.tournament_operations_audit(tournament_id,actor_id,action,reference_id,payload) values(t.id,u,action,z.id,data);
 return dominonline_private.ops_receipt(t.id,request_id,'manage_team',data,jsonb_build_object('team_id',z.id,'action',action));end$$;

create function dominonline_private.register_team_for_tournament(team_id uuid,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;z public.tournament_teams;r jsonb;member public.profiles;pid uuid;fee bigint;balance bigint;receipts jsonb:='[]';data jsonb:=jsonb_build_object('team_id',team_id);begin
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_teams where id=team_id) for update;
 r:=dominonline_private.ops_replay(request_id,'register_team',data);if r is not null then return r;end if;
 select * into z from public.tournament_teams where id=team_id;
 if z.captain_user_id is distinct from u then raise exception 'tournament_captain_required';end if;perform dominonline_private.ops_open(t);
 if z.status<>'ready' or t.team_mode<>'team_2v2' or (select count(*) from public.tournament_team_members where tournament_team_members.team_id=z.id)<>2 then raise exception 'tournament_invalid_team';end if;
 if exists(select 1 from public.tournament_team_members m join public.tournament_participants p on p.tournament_id=m.tournament_id and p.user_id=m.user_id where m.team_id=z.id) then raise exception 'tournament_already_registered';end if;
 if (select count(*) from public.tournament_participants where tournament_id=t.id and registration_status not in('withdrawn','disqualified'))+2>t.max_participants then raise exception 'tournament_full';end if;
 -- Tournament lock first, then both economy rows in UUID order; one transaction owns the package.
 perform p.id from public.profiles p join public.tournament_team_members m on m.user_id=p.id where m.team_id=z.id order by p.id for update of p;
 if (select count(*) from public.profiles p join public.tournament_team_members m on m.user_id=p.id where m.team_id=z.id)<>2 then raise exception 'tournament_invalid_team';end if;
 for member in select p.* from public.profiles p join public.tournament_team_members m on m.user_id=p.id where m.team_id=z.id order by p.id loop
  if member.level<t.minimum_level or(t.maximum_level is not null and member.level>t.maximum_level) then raise exception 'tournament_level_required';end if;
  fee:=case when t.team_entry_fee_policy='per_player' or member.id=z.captain_user_id then t.entry_coin_cost else 0 end;
  if member.coins<fee then raise exception 'tournament_insufficient_coins';end if;
  if exists(select 1 from dominonline_private.tournament_registration_receipts where user_id=member.id and tournament_registration_receipts.request_id=register_team_for_tournament.request_id) then raise exception 'tournament_request_conflict';end if;
  balance:=member.coins;if fee>0 then select coin_balance into balance from dominonline_private.apply_coins(member.id,-fee,'purchase','tournament-team-entry:'||request_id::text||':'||member.id::text);end if;
  insert into public.tournament_participants(tournament_id,user_id,team_id) values(t.id,member.id,z.id) returning id into pid;
  insert into dominonline_private.tournament_registration_receipts(user_id,request_id,tournament_id,participant_id,fee_paid,balance_after) values(member.id,request_id,t.id,pid,fee,balance);
  receipts:=receipts||jsonb_build_array(jsonb_build_object('user_id',member.id,'participant_id',pid,'fee_paid',fee,'balance_after',balance));
  perform dominonline_private.ops_notify(member.id,t.id,'tournament_registered','tournament',t.id,'registered:'||pid,z.name);
 end loop;
 update public.tournament_teams set status='registered',registered_at=now() where id=z.id;
 insert into dominonline_private.tournament_operations_audit(tournament_id,actor_id,action,reference_id,payload) values(t.id,u,'register_team',z.id,jsonb_build_object('policy',t.team_entry_fee_policy,'receipts',receipts));
 return dominonline_private.ops_receipt(t.id,request_id,'register_team',data,jsonb_build_object('team_id',z.id,'tournament_id',t.id,'policy',t.team_entry_fee_policy,'receipts',receipts));end$$;

create function dominonline_private.check_in_to_tournament(tournament_id uuid,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;p public.tournament_participants;r jsonb;data jsonb:=jsonb_build_object('tournament_id',tournament_id);begin
 select * into t from public.tournaments where id=tournament_id for update;r:=dominonline_private.ops_replay(request_id,'check_in',data);if r is not null then return r;end if;
 select * into p from public.tournament_participants where tournament_participants.tournament_id=t.id and user_id=u;
 if p.id is null or p.registration_status not in('registered','checked_in','active') or t.status not in('registration_open','registration_closed','in_progress') then raise exception 'tournament_check_in_denied';end if;
 if not t.operations_enabled or not t.check_in_required then raise exception 'tournament_check_in_not_required';end if;
 if exists(select 1 from public.tournament_check_ins where tournament_check_ins.tournament_id=t.id and user_id=u) then return dominonline_private.ops_receipt(t.id,request_id,'check_in',data,jsonb_build_object('checked_in',true,'tournament_id',t.id));end if;
 if clock_timestamp()<t.check_in_opens_at or clock_timestamp()>=t.check_in_closes_at then raise exception 'tournament_check_in_outside_window';end if;
 insert into public.tournament_check_ins values(t.id,u,clock_timestamp());
 update public.tournament_participants set checked_in_at=clock_timestamp(),registration_status=case when registration_status='registered' then 'checked_in' else registration_status end where id=p.id;
 return dominonline_private.ops_receipt(t.id,request_id,'check_in',data,jsonb_build_object('checked_in',true,'tournament_id',t.id));end$$;

create function dominonline_private.ops_match_users(mid uuid) returns setof uuid language sql stable security definer set search_path='' as $$
 select p.user_id from public.tournament_matches m join public.tournament_participants p on p.tournament_id=m.tournament_id and (p.id in(m.participant_a_id,m.participant_b_id) or p.team_id in(m.team_a_id,m.team_b_id)) where m.id=mid;
$$;
create function dominonline_private.ops_launch(mid uuid) returns jsonb language plpgsql stable security definer set search_path='' as $$
declare m public.tournament_matches;t public.tournaments;n integer;c integer;r integer;state text;eligible boolean:=false;begin
 select * into m from public.tournament_matches where id=mid;select * into t from public.tournaments where id=m.tournament_id;
 n:=case when t.team_mode='team_2v2' then 4 else 2 end;
 select count(*) into c from public.tournament_check_ins where tournament_id=t.id and user_id in(select dominonline_private.ops_match_users(mid));
 select count(*) into r from public.tournament_match_readiness where match_id=mid and schedule_revision=m.schedule_revision and user_id in(select dominonline_private.ops_match_users(mid));
 state:=case when m.status in('completed','forfeit','cancelled') then m.status when m.game_session_id is not null then 'launched' when m.scheduled_at is null then 'waiting_schedule'
 when clock_timestamp()<m.ready_window_opens_at then 'scheduled' when clock_timestamp()>m.grace_deadline_at then 'missed_ready_window'
 when r=n and(not t.check_in_required or c=n) and clock_timestamp()>=m.scheduled_at and t.status='in_progress' then 'ready_to_launch' when r>0 then 'waiting_opponent' else 'ready_window' end;
 eligible:=t.operations_enabled and t.status='in_progress' and m.status='ready' and not m.is_bye and m.game_session_id is null and m.scheduled_at is not null
 and clock_timestamp()>=m.scheduled_at and clock_timestamp()<=m.grace_deadline_at and r=n and(not t.check_in_required or c=n)
 and(select count(*) from public.tournament_participants p where p.user_id in(select dominonline_private.ops_match_users(mid)) and p.tournament_id=t.id and p.registration_status in('registered','checked_in','active'))=n;
 return jsonb_build_object('match_id',mid,'state',state,'can_launch',coalesce(eligible,false),'required_players',n,'ready_count',r,'checked_in_count',c,'schedule_revision',m.schedule_revision);end$$;
create function dominonline_private.mark_tournament_match_ready(match_id uuid,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;m public.tournament_matches;r jsonb;v uuid;data jsonb;begin
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_matches where id=match_id) for update;select * into m from public.tournament_matches where id=match_id;
 data:=jsonb_build_object('match_id',match_id,'revision',m.schedule_revision);r:=dominonline_private.ops_replay(request_id,'ready',data);if r is not null then return r;end if;
 if not t.operations_enabled or m.status<>'ready' or m.is_bye or not exists(select 1 from public.tournament_participants p where p.user_id=u and p.tournament_id=t.id and p.registration_status in('registered','checked_in','active') and(p.id in(m.participant_a_id,m.participant_b_id) or p.team_id in(m.team_a_id,m.team_b_id))) then raise exception 'tournament_ready_denied';end if;
 if m.ready_window_opens_at is null or clock_timestamp()<m.ready_window_opens_at or clock_timestamp()>m.ready_deadline_at then raise exception 'tournament_ready_outside_window';end if;
 if t.check_in_required and not exists(select 1 from public.tournament_check_ins where tournament_id=t.id and user_id=u) then raise exception 'tournament_check_in_required';end if;
 insert into public.tournament_match_readiness values(m.id,u,m.schedule_revision,clock_timestamp()) on conflict on constraint tournament_match_readiness_pkey do update set schedule_revision=excluded.schedule_revision,ready_at=excluded.ready_at;
 for v in select dominonline_private.ops_match_users(m.id) loop perform dominonline_private.ops_notify(v,t.id,'opponent_ready','match',m.id,'ready:'||m.id||':'||m.schedule_revision||':'||u);end loop;
 return dominonline_private.ops_receipt(t.id,request_id,'ready',data,dominonline_private.ops_launch(m.id)||jsonb_build_object('player_ready',true));end$$;

create function dominonline_private.tournament_operations_admin(tournament_id uuid,action text,payload jsonb default '{}') returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;m public.tournament_matches;v uuid;op timestamptz;cl timestamptz;sc timestamptz;rd timestamptz;gr timestamptz;req uuid;r jsonb;data jsonb;begin
 if not dominonline_private.tournament_admin() then raise exception using errcode='42501',message='tournament_admin_denied';end if;
 if payload is null or jsonb_typeof(payload)<>'object' or octet_length(payload::text)>4096 then raise exception 'tournament_invalid_config';end if;
 select * into t from public.tournaments where id=tournament_id for update;
 req:=nullif(payload->>'request_id','')::uuid;data:=jsonb_build_object('tournament_id',tournament_id,'action',action,'payload',payload-'request_id');
 if req is not null then r:=dominonline_private.ops_replay(req,'admin_operations',data);if r is not null then return r;end if;end if;
 if t.id is null or t.status in('completed','cancelled') then raise exception 'tournament_terminal';end if;
 if action='configure' then
  if t.status not in('draft','registration_open') or exists(select 1 from public.tournament_participants where tournament_participants.tournament_id=t.id) then raise exception 'tournament_config_locked';end if;
  update public.tournaments set operations_enabled=true,team_entry_fee_policy=coalesce(payload->>'team_entry_fee_policy',team_entry_fee_policy),check_in_required=coalesce((payload->>'check_in_required')::boolean,check_in_required),
  check_in_opens_at=coalesce((payload->>'check_in_opens_at')::timestamptz,check_in_opens_at),check_in_closes_at=coalesce((payload->>'check_in_closes_at')::timestamptz,check_in_closes_at),
  check_in_mode=case when team_mode='team_2v2' then 'team' else 'individual' end,no_show_policy=coalesce(payload->>'no_show_policy',no_show_policy) where id=t.id;
 elsif action='open_check_in' then
  if not t.operations_enabled then raise exception 'tournament_operations_disabled';end if;
  op:=coalesce((payload->>'opens_at')::timestamptz,clock_timestamp());cl:=(payload->>'closes_at')::timestamptz;
  if cl is null or cl<=clock_timestamp() or cl<=op then raise exception 'tournament_invalid_window';end if;
  if exists(select 1 from public.tournament_matches where tournament_matches.tournament_id=t.id and game_session_id is not null) then raise exception 'tournament_check_in_locked';end if;
  update public.tournaments set check_in_required=true,check_in_opens_at=op,check_in_closes_at=cl where id=t.id;
 elsif action='close_check_in' then
  if not t.check_in_required or clock_timestamp()<=t.check_in_opens_at then raise exception 'tournament_invalid_window';end if;
  update public.tournaments set check_in_closes_at=least(check_in_closes_at,clock_timestamp()) where id=t.id;
 elsif action='schedule' then
  if not t.operations_enabled then raise exception 'tournament_operations_disabled';end if;
  select * into m from public.tournament_matches where id=(payload->>'match_id')::uuid and tournament_matches.tournament_id=t.id;
  if m.id is null or m.status not in('pending','ready') or m.is_bye or m.game_session_id is not null then raise exception 'tournament_schedule_locked';end if;
  op:=(payload->>'ready_window_opens_at')::timestamptz;sc:=(payload->>'scheduled_at')::timestamptz;rd:=(payload->>'ready_deadline_at')::timestamptz;gr:=(payload->>'grace_deadline_at')::timestamptz;
  if op is null or sc is null or rd is null or gr is null or op>sc or sc>rd or rd>gr or gr<=clock_timestamp() or gr>sc+interval '1 day' then raise exception 'tournament_invalid_window';end if;
  update public.tournament_matches set scheduled_at=sc,ready_window_opens_at=op,ready_deadline_at=rd,grace_deadline_at=gr,schedule_revision=schedule_revision+1 where id=m.id returning * into m;
  delete from public.tournament_match_readiness where match_id=m.id;
  for v in select dominonline_private.ops_match_users(m.id) loop perform dominonline_private.ops_notify(v,t.id,'match_scheduled','match',m.id,'schedule:'||m.id||':'||m.schedule_revision,sc::text);end loop;
 else raise exception 'tournament_invalid_action';end if;
 insert into dominonline_private.tournament_operations_audit(tournament_id,actor_id,action,reference_id,payload) values(t.id,auth.uid(),action,m.id,payload);
 r:=jsonb_build_object('tournament_id',t.id,'action',action,'match_id',m.id);if req is not null then return dominonline_private.ops_receipt(t.id,req,'admin_operations',data,r);end if;return r;end$$;

create function dominonline_private.get_tournament_operations(tournament_id uuid) returns jsonb language plpgsql stable security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;team uuid;owncheck boolean;state text;begin
 select * into t from public.tournaments where id=tournament_id and ((is_visible and status<>'draft') or dominonline_private.tournament_admin());
 if t.id is null then raise exception 'tournament_unavailable';end if;
 select team_id into team from public.tournament_team_members where tournament_team_members.tournament_id=t.id and user_id=u;
 owncheck:=exists(select 1 from public.tournament_check_ins where tournament_check_ins.tournament_id=t.id and user_id=u);
 state:=case when not t.check_in_required then 'not_required' when owncheck then 'checked_in' when clock_timestamp()<t.check_in_opens_at then 'not_open' when clock_timestamp()>=t.check_in_closes_at then 'missed' else 'open' end;
 return jsonb_build_object('tournament_id',t.id,'operations_enabled',t.operations_enabled,'team_mode',t.team_mode,'entry_coin_cost',t.entry_coin_cost,'team_entry_fee_policy',t.team_entry_fee_policy,
 'check_in_state',state,'check_in_required',t.check_in_required,'check_in_opens_at',t.check_in_opens_at,'check_in_closes_at',t.check_in_closes_at,'check_in_mode',t.check_in_mode,'no_show_policy',t.no_show_policy,'server_time',clock_timestamp(),
 'own_team',dominonline_private.ops_team_json(team),
 'invitations',coalesce((select jsonb_agg(to_jsonb(i)||jsonb_build_object('team_name',z.name,'inviter_username',p.username,'status',case when i.status='pending' and i.expires_at<=clock_timestamp() then 'expired' else i.status end) order by i.created_at desc,i.id)
 from public.tournament_team_invitations i join public.tournament_teams z on z.id=i.team_id join public.profiles p on p.id=i.inviter_user_id where i.tournament_id=t.id and(i.inviter_user_id=u or i.invitee_user_id=u)),'[]'),
 'teams',case when t.operations_enabled and dominonline_private.tournament_admin() then coalesce((select jsonb_agg(dominonline_private.ops_team_json(z.id) order by z.id) from public.tournament_teams z where z.tournament_id=t.id),'[]') else '[]'::jsonb end,
 'matches',coalesce((select jsonb_agg(to_jsonb(m)||dominonline_private.ops_launch(m.id)||jsonb_build_object('player_ready',exists(select 1 from public.tournament_match_readiness r where r.match_id=m.id and r.user_id=u and r.schedule_revision=m.schedule_revision),
 'can_mark_ready',coalesce(t.operations_enabled and m.status='ready' and clock_timestamp()>=m.ready_window_opens_at and clock_timestamp()<=m.ready_deadline_at and (not t.check_in_required or owncheck) and u in(select dominonline_private.ops_match_users(m.id)),false),
 'team_ready_count',(select count(*) from public.tournament_match_readiness r join public.tournament_team_members a on a.user_id=r.user_id and a.team_id=team where r.match_id=m.id and r.schedule_revision=m.schedule_revision)) order by m.round_number,m.match_number)
 from public.tournament_matches m where m.tournament_id=t.id and(dominonline_private.tournament_admin() or u in(select dominonline_private.ops_match_users(m.id)))),'[]'),
 'admin_audit',case when dominonline_private.tournament_admin() then coalesce((select jsonb_agg(j) from(select to_jsonb(a) j from dominonline_private.tournament_operations_audit a where a.tournament_id=t.id order by a.created_at desc,a.id limit 100) q),'[]') else '[]'::jsonb end);
end$$;
create function dominonline_private.search_tournament_teammates(tournament_id uuid,query text) returns jsonb language plpgsql stable security definer set search_path='' as $$
declare u uuid:=dominonline_private.ops_auth();t public.tournaments;begin
 select * into t from public.tournaments where id=tournament_id;perform dominonline_private.ops_open(t);
 if t.team_mode<>'team_2v2' or char_length(btrim(query)) not between 3 and 32 or query!~'^[A-Za-z0-9_]+$' then raise exception 'tournament_invalid_search';end if;
 return jsonb_build_object('players',coalesce((select jsonb_agg(j) from(select jsonb_build_object('user_id',p.id,'username',p.username,'display_name',p.display_name,'level',p.level) j from public.profiles p
 where p.id<>u and left(lower(p.username),char_length(query))=lower(query) and not exists(select 1 from public.tournament_team_members m where m.tournament_id=t.id and m.user_id=p.id)
 and not exists(select 1 from public.tournament_participants a where a.tournament_id=t.id and a.user_id=p.id) order by lower(p.username),p.id limit 20) q),'[]'));end$$;
create function dominonline_private.get_player_notifications(page_offset integer default 0) returns jsonb language plpgsql stable security definer set search_path='' as $$declare u uuid:=dominonline_private.ops_auth();begin
 if page_offset is null or page_offset<0 or page_offset>100000 then raise exception 'tournament_invalid_page';end if;
 return jsonb_build_object('notifications',coalesce((select jsonb_agg(j) from(select to_jsonb(n) j from public.player_notifications n where user_id=u and(expires_at is null or expires_at>clock_timestamp()) order by created_at desc,id limit 50 offset page_offset) q),'[]'),
 'unread_count',(select count(*) from public.player_notifications where user_id=u and not is_read and(expires_at is null or expires_at>clock_timestamp())),
 'has_more',(select count(*)>page_offset+50 from public.player_notifications where user_id=u and(expires_at is null or expires_at>clock_timestamp())),'page_offset',page_offset);end$$;
create function dominonline_private.mark_player_notification_read(notification_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$declare u uuid:=dominonline_private.ops_auth();begin
 update public.player_notifications set is_read=true where id=notification_id and user_id=u;if not found then raise exception 'tournament_notification_denied';end if;return jsonb_build_object('notification_id',notification_id,'is_read',true);end$$;
create function dominonline_private.can_launch_tournament_match(match_id uuid) returns jsonb language plpgsql stable security definer set search_path='' as $$begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='tournament_server_denied';end if;return dominonline_private.ops_launch(match_id);end$$;

-- Provider-neutral, job-compatible durable reminders. Deployment of a scheduler is a separate operational step.
create function dominonline_private.process_tournament_operations(after_tournament_id uuid default null) returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;m public.tournament_matches;v uuid;state jsonb;last_id uuid;begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='tournament_server_denied';end if;
 for t in select * from public.tournaments where operations_enabled and status not in('draft','completed','cancelled') and(after_tournament_id is null or id>after_tournament_id) order by id limit 100 for update loop
  last_id:=t.id;
  update public.tournament_team_invitations set status='expired',responded_at=clock_timestamp() where tournament_id=t.id and status='pending' and expires_at<=clock_timestamp();
  if t.check_in_required and clock_timestamp()>=t.check_in_opens_at and clock_timestamp()<t.check_in_closes_at then
   for v in select user_id from public.tournament_participants where tournament_id=t.id and registration_status in('registered','checked_in','active') loop
    perform dominonline_private.ops_notify(v,t.id,'check_in_open','tournament',t.id,'check-open:'||t.id||':'||t.check_in_opens_at::text);
    if clock_timestamp()>=t.check_in_closes_at-interval '30 minute' and not exists(select 1 from public.tournament_check_ins where tournament_id=t.id and user_id=v) then perform dominonline_private.ops_notify(v,t.id,'check_in_reminder','tournament',t.id,'check-reminder:'||t.id||':'||t.check_in_opens_at::text);end if;
   end loop;
  end if;
  for m in select * from public.tournament_matches where tournament_id=t.id and status='ready' and scheduled_at is not null order by id loop
   state:=dominonline_private.ops_launch(m.id);
   for v in select dominonline_private.ops_match_users(m.id) loop
    if clock_timestamp()>=m.scheduled_at-interval '30 minute' and clock_timestamp()<=m.grace_deadline_at then perform dominonline_private.ops_notify(v,t.id,'upcoming_match_reminder','match',m.id,'upcoming:'||m.id||':'||m.schedule_revision,m.scheduled_at::text);end if;
    if clock_timestamp()>=m.ready_window_opens_at and clock_timestamp()<=m.ready_deadline_at then perform dominonline_private.ops_notify(v,t.id,'match_ready_window','match',m.id,'ready-window:'||m.id||':'||m.schedule_revision);end if;
    if (state->>'can_launch')::boolean then perform dominonline_private.ops_notify(v,t.id,'match_starting','match',m.id,'starting:'||m.id||':'||m.schedule_revision);end if;
   end loop;
  end loop;
 end loop;return jsonb_build_object('processed',true,'scheduler_deployed',false,'next_cursor',last_id);end$$;
create function dominonline_private.evaluate_tournament_no_show(match_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare m public.tournament_matches;t public.tournaments;r jsonb;begin
 if not dominonline_private.tournament_server() and not dominonline_private.tournament_admin() then raise exception using errcode='42501',message='tournament_trusted_denied';end if;
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_matches where id=match_id) for update;select * into m from public.tournament_matches where id=match_id;
 if not t.operations_enabled or m.status<>'ready' or m.grace_deadline_at is null or clock_timestamp()<=m.grace_deadline_at then raise exception 'tournament_no_show_not_due';end if;
 r:=dominonline_private.ops_launch(m.id)||jsonb_build_object('reason','no_show','policy',t.no_show_policy,'automatic_result_written',false,'requires_trusted_resolution',true);
 if not exists(select 1 from dominonline_private.tournament_operations_audit where reference_id=m.id and action='no_show' and payload->>'schedule_revision'=m.schedule_revision::text) then
  insert into dominonline_private.tournament_operations_audit(tournament_id,actor_id,action,reference_id,payload) values(t.id,auth.uid(),'no_show',m.id,r);
 end if;return r;end$$;

-- New operational guards delegate to the unchanged existing assignment/registration implementations.
alter function dominonline_private.assign_tournament_match(uuid,uuid,uuid,uuid) rename to operations_legacy_assign;
do $$begin execute replace(pg_get_functiondef('dominonline_private.operations_legacy_assign(uuid,uuid,uuid,uuid)'::regprocedure),'assign_tournament_match.','operations_legacy_assign.');end$$;
create function dominonline_private.assign_tournament_match(tournament_match_id uuid,game_session_id uuid,match_instance_id uuid,server_result_reference uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;m public.tournament_matches;begin
 if not dominonline_private.tournament_server() then raise exception using errcode='42501',message='tournament_server_denied';end if;
 select * into t from public.tournaments where id=(select tournament_id from public.tournament_matches where id=tournament_match_id) for update;select * into m from public.tournament_matches where id=tournament_match_id;
 if t.operations_enabled and m.game_session_id is null and not coalesce((dominonline_private.ops_launch(m.id)->>'can_launch')::boolean,false) then raise exception 'tournament_launch_not_eligible';end if;
 return dominonline_private.operations_legacy_assign(tournament_match_id,game_session_id,match_instance_id,server_result_reference);end$$;
create or replace function public.assign_tournament_match(tournament_match_id uuid,game_session_id uuid,match_instance_id uuid,server_result_reference uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.assign_tournament_match(tournament_match_id,game_session_id,match_instance_id,server_result_reference);$$;
alter function dominonline_private.register_for_tournament(uuid,uuid) rename to operations_legacy_register;
do $$begin execute replace(pg_get_functiondef('dominonline_private.operations_legacy_register(uuid,uuid)'::regprocedure),'register_for_tournament.','operations_legacy_register.');end$$;
create function dominonline_private.register_for_tournament(tournament_id uuid,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$declare t public.tournaments;begin
 perform dominonline_private.ops_auth();select * into t from public.tournaments where id=tournament_id for update;
 if t.operations_enabled and t.team_mode='team_2v2' then raise exception 'tournament_team_registration_required';end if;
 return dominonline_private.operations_legacy_register(tournament_id,request_id);end$$;
create or replace function public.register_for_tournament(tournament_id uuid,request_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.register_for_tournament(tournament_id,request_id);$$;
alter function dominonline_private.withdraw_from_tournament(uuid) rename to operations_legacy_withdraw;
create function dominonline_private.withdraw_from_tournament(tournament_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$declare t public.tournaments;begin
 perform dominonline_private.ops_auth();select * into t from public.tournaments where id=tournament_id for update;
 if t.operations_enabled and t.team_mode='team_2v2' then raise exception 'tournament_roster_locked';end if;return dominonline_private.operations_legacy_withdraw(tournament_id);end$$;
create or replace function public.withdraw_from_tournament(tournament_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.withdraw_from_tournament(tournament_id);$$;
alter function dominonline_private.admin_tournament_action(uuid,text,jsonb) rename to operations_legacy_admin;
create function dominonline_private.admin_tournament_action(tournament_id uuid,action text,payload jsonb default '{}') returns jsonb language plpgsql security definer set search_path='' as $$declare t public.tournaments;begin
 if not dominonline_private.tournament_admin() then raise exception using errcode='42501',message='tournament_admin_denied';end if;
 select * into t from public.tournaments where id=tournament_id for update;
 if t.operations_enabled and action='team' then raise exception 'tournament_roster_locked';end if;return dominonline_private.operations_legacy_admin(tournament_id,action,payload);end$$;
create or replace function public.admin_tournament_action(tournament_id uuid,action text,payload jsonb default '{}') returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.admin_tournament_action(tournament_id,action,payload);$$;

-- Only admission selection changes: incomplete forming teams are not bracket entrants. Advancement/result functions are untouched.
do $$declare s text;begin
 s:=pg_get_functiondef('dominonline_private.generate_tournament_bracket(uuid)'::regprocedure);
 if strpos(s,'public.tournament_teams z where z.tournament_id=t.id')=0 then raise exception 'operations_incompatible_bracket';end if;
 s:=replace(s,'public.tournament_teams z where z.tournament_id=t.id','public.tournament_teams z where z.tournament_id=t.id and z.status in(''registered'',''locked'')');execute s;
 s:=pg_get_functiondef('dominonline_private.foundation_admin_tournament_action(uuid,text,jsonb)'::regprocedure);
 if strpos(s,'public.tournament_teams z where z.tournament_id=t.id')=0 then raise exception 'operations_incompatible_lifecycle';end if;
 s:=replace(s,'public.tournament_teams z where z.tournament_id=t.id','public.tournament_teams z where z.tournament_id=t.id and z.status in(''registered'',''locked'')');execute s;
end$$;

create function dominonline_private.ops_lifecycle_signal() returns trigger language plpgsql security definer set search_path='' as $$declare v uuid;begin
 if not new.operations_enabled then return new;end if;
 if new.status='registration_closed' and old.status='registration_open' then
  update public.tournament_teams set status='locked',locked_at=clock_timestamp() where tournament_id=new.id and status='registered';
  update public.tournament_team_invitations set status='cancelled',responded_at=clock_timestamp() where tournament_id=new.id and status='pending';
 elsif new.status='completed' and old.status<>'completed' then
  for v in select user_id from public.tournament_participants where tournament_id=new.id loop perform dominonline_private.ops_notify(v,new.id,'tournament_completed','tournament',new.id,'complete:'||new.id);end loop;
 end if;return new;end$$;
create trigger tournament_operations_lifecycle after update on public.tournaments for each row execute function dominonline_private.ops_lifecycle_signal();
create function dominonline_private.ops_result_signal() returns trigger language plpgsql security definer set search_path='' as $$begin
 if not exists(select 1 from public.tournaments where id=new.tournament_id and operations_enabled) then return new;end if;
 if new.wins>old.wins then
  perform dominonline_private.ops_notify(new.user_id,new.tournament_id,'match_result','tournament',new.tournament_id,'result-win:'||new.id||':'||new.wins);
  perform dominonline_private.ops_notify(new.user_id,new.tournament_id,'advanced_round','tournament',new.tournament_id,'advance:'||new.id||':'||new.wins);
 end if;
 if new.losses>old.losses then perform dominonline_private.ops_notify(new.user_id,new.tournament_id,'match_result','tournament',new.tournament_id,'result-loss:'||new.id||':'||new.losses);end if;
 if new.registration_status='eliminated' and old.registration_status<>'eliminated' then
  perform dominonline_private.ops_notify(new.user_id,new.tournament_id,'eliminated','tournament',new.tournament_id,'eliminated:'||new.id);
  if new.team_id is not null then update public.tournament_teams set status='eliminated' where id=new.team_id;end if;
 end if;return new;end$$;
create trigger tournament_operations_results after update on public.tournament_participants for each row execute function dominonline_private.ops_result_signal();
create function dominonline_private.ops_reward_signal() returns trigger language plpgsql security definer set search_path='' as $$begin
 if exists(select 1 from public.tournaments where id=new.tournament_id and operations_enabled) then perform dominonline_private.ops_notify(new.user_id,new.tournament_id,'reward_received','tournament',new.tournament_id,'reward:'||new.id);end if;return new;end$$;
create trigger tournament_operations_rewards after insert on public.tournament_reward_grants for each row execute function dominonline_private.ops_reward_signal();

-- Public wrappers are invokers; all privileged code is private, explicitly granted, and identity/role checked.
do $$declare f record;server_only boolean;names text[]:=array['create_tournament_team','invite_tournament_teammate','respond_to_team_invitation','manage_tournament_team','register_team_for_tournament','check_in_to_tournament','mark_tournament_match_ready','tournament_operations_admin','get_tournament_operations','search_tournament_teammates','get_player_notifications','mark_player_notification_read','can_launch_tournament_match','process_tournament_operations','evaluate_tournament_no_show'];begin
 for f in select p.oid,p.proname,pg_get_function_arguments(p.oid) args,p.proargnames from pg_proc p join pg_namespace n on n.oid=p.pronamespace where n.nspname='dominonline_private' and p.proname=any(names) loop
  execute format('create function public.%I(%s) returns jsonb language sql security invoker set search_path='''' as $wrapper$select dominonline_private.%I(%s);$wrapper$',f.proname,f.args,f.proname,coalesce(array_to_string(f.proargnames,','),''));
 end loop;
 for f in select p.oid::regprocedure sig,p.proname from pg_proc p join pg_namespace n on n.oid=p.pronamespace where n.nspname in('public','dominonline_private') and(p.proname=any(names) or(n.nspname='dominonline_private' and p.proname like 'ops_%') or p.proname in('operations_legacy_assign','operations_legacy_register','operations_legacy_withdraw','assign_tournament_match','register_for_tournament','withdraw_from_tournament')) loop
  execute format('revoke all on function %s from public,anon,authenticated,service_role',f.sig);
  server_only:=f.proname in('can_launch_tournament_match','process_tournament_operations','assign_tournament_match');
  if server_only then execute format('grant execute on function %s to service_role',f.sig);
  elsif f.proname=any(names) or f.proname in('register_for_tournament','withdraw_from_tournament') then execute format('grant execute on function %s to authenticated',f.sig);end if;
 end loop;
end$$;
revoke all on function dominonline_private.operations_legacy_admin(uuid,text,jsonb) from public,anon,authenticated,service_role;
revoke all on function dominonline_private.admin_tournament_action(uuid,text,jsonb) from public,anon,service_role;
grant execute on function dominonline_private.admin_tournament_action(uuid,text,jsonb) to authenticated;
grant execute on function public.evaluate_tournament_no_show(uuid),dominonline_private.evaluate_tournament_no_show(uuid) to service_role;
comment on table public.player_notifications is 'Own-only provider-neutral durable events; server dedupe; mark-read RPC only. No push provider or scheduler deployed.';
comment on function public.evaluate_tournament_no_show(uuid) is 'Protected policy/audit foundation only. No automatic elimination, fake gameplay or result rewriting.';
notify pgrst,'reload schema';
commit;
