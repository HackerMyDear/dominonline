-- Tournament configuration is data. No existing economy/ownership rules change.
begin;
create table public.tournaments (
 id uuid primary key default gen_random_uuid(), tournament_key text not null unique check(tournament_key ~ '^[a-z0-9_]{3,64}$'),
 name text not null check(char_length(name) between 1 and 100), description text check(char_length(description)<=2000),
 status text not null default 'draft' check(status in('draft','registration_open','registration_closed','in_progress','completed','cancelled')),
 format text not null check(format in('single_elimination','league')), team_mode text not null check(team_mode in('solo_1v1','team_2v2')),
 registration_start timestamptz not null,registration_end timestamptz not null,start_at timestamptz not null,end_at timestamptz,
 minimum_level integer not null default 1 check(minimum_level>0), maximum_level integer check(maximum_level>=minimum_level),
 max_participants integer not null check(max_participants between 2 and 1024), entry_coin_cost bigint not null default 0 check(entry_coin_cost>=0),
 allow_vs_computer boolean not null default false,allow_late_registration boolean not null default false,
 allow_withdrawal boolean not null default true,refund_policy text not null default 'none' check(refund_policy in('none','full_before_close','admin_only')),
 is_visible boolean not null default true,created_by uuid references auth.users(id) on delete set null,
 created_at timestamptz not null default now(),updated_at timestamptz not null default now(),rewards_finalized_at timestamptz,
 metadata jsonb not null default '{}' check(jsonb_typeof(metadata)='object' and octet_length(metadata::text)<=4096),
 check(registration_start<registration_end and registration_end<=start_at and (end_at is null or end_at>=start_at)),
 -- Late entry and bots are reserved configuration; foundation never admits either.
 check(not allow_late_registration and not allow_vs_computer),check(team_mode<>'team_2v2' or max_participants%2=0)
);
create index tournaments_status_start_idx on public.tournaments(status,start_at,id);
create index tournaments_creator_idx on public.tournaments(created_by);
create table public.tournament_teams(
 id uuid primary key default gen_random_uuid(), tournament_id uuid not null references public.tournaments(id) on delete cascade,
 name text check(char_length(name) between 1 and 80),captain_user_id uuid references auth.users(id) on delete set null,
 created_at timestamptz not null default now(),unique(tournament_id,id)
);
create index tournament_teams_captain_idx on public.tournament_teams(captain_user_id);
create table public.tournament_participants(
 id uuid primary key default gen_random_uuid(),tournament_id uuid not null references public.tournaments(id) on delete cascade,
 user_id uuid not null references auth.users(id) on delete cascade,team_id uuid,
 registration_status text not null default 'registered' check(registration_status in('registered','checked_in','active','eliminated','disqualified','withdrawn')),
 seed integer check(seed>0),score bigint not null default 0 check(score>=0),wins integer not null default 0 check(wins>=0),losses integer not null default 0 check(losses>=0),
 rank integer check(rank>0),registered_at timestamptz not null default now(),checked_in_at timestamptz,eliminated_at timestamptz,disqualified_at timestamptz,
 metadata jsonb not null default '{}' check(jsonb_typeof(metadata)='object' and octet_length(metadata::text)<=4096),
 unique(tournament_id,user_id),unique(tournament_id,id),foreign key(tournament_id,team_id) references public.tournament_teams(tournament_id,id)
);
create index tournament_participants_user_idx on public.tournament_participants(user_id,tournament_id);
create index tournament_participants_team_idx on public.tournament_participants(tournament_id,team_id);
create table public.tournament_reward_definitions(
 id uuid primary key default gen_random_uuid(),tournament_id uuid not null references public.tournaments(id) on delete cascade,
 placement_from integer not null check(placement_from>0),placement_to integer not null check(placement_to>=placement_from),
 coin_reward bigint not null default 0 check(coin_reward>=0),xp_reward bigint not null default 0 check(xp_reward>=0),
 cosmetic_item_id uuid references public.cosmetic_items(id),title_reward text references public.cosmetic_items(item_key),badge_key text references public.cosmetic_items(item_key),
 created_at timestamptz not null default now(),metadata jsonb not null default '{}' check(jsonb_typeof(metadata)='object' and octet_length(metadata::text)<=4096),unique(tournament_id,id)
);
create index tournament_rewards_item_idx on public.tournament_reward_definitions(cosmetic_item_id);
create index tournament_rewards_title_idx on public.tournament_reward_definitions(title_reward);
create index tournament_rewards_badge_idx on public.tournament_reward_definitions(badge_key);
create table public.tournament_reward_grants(
 id uuid primary key default gen_random_uuid(),tournament_id uuid not null references public.tournaments(id) on delete cascade,
 user_id uuid not null references auth.users(id) on delete cascade,reward_definition_id uuid not null,
 coin_amount bigint not null check(coin_amount>=0),xp_amount bigint not null check(xp_amount>=0),cosmetic_item_id uuid references public.cosmetic_items(id),
 status text not null default 'granted' check(status='granted'),granted_at timestamptz not null default now(),reference_id text not null unique,
 item_grants jsonb not null default '[]',unique(user_id,reward_definition_id),
 foreign key(tournament_id,reward_definition_id) references public.tournament_reward_definitions(tournament_id,id)
);
create index tournament_grants_definition_idx on public.tournament_reward_grants(tournament_id,reward_definition_id);
create index tournament_grants_item_idx on public.tournament_reward_grants(cosmetic_item_id);
create table public.tournament_matches(
 id uuid primary key default gen_random_uuid(),tournament_id uuid not null references public.tournaments(id) on delete cascade,
 round_number integer not null check(round_number between 1 and 10),match_number integer not null check(match_number>0),
 participant_a_id uuid,participant_b_id uuid,team_a_id uuid,team_b_id uuid,winner_participant_id uuid,winner_team_id uuid,
 status text not null default 'pending' check(status in('pending','ready','in_progress','completed','forfeit','cancelled')),
 scheduled_at timestamptz,started_at timestamptz,completed_at timestamptz,metadata jsonb not null default '{}' check(jsonb_typeof(metadata)='object' and octet_length(metadata::text)<=4096),
 unique(tournament_id,round_number,match_number),
 foreign key(tournament_id,participant_a_id) references public.tournament_participants(tournament_id,id),
 foreign key(tournament_id,participant_b_id) references public.tournament_participants(tournament_id,id),
 foreign key(tournament_id,winner_participant_id) references public.tournament_participants(tournament_id,id),
 foreign key(tournament_id,team_a_id) references public.tournament_teams(tournament_id,id),
 foreign key(tournament_id,team_b_id) references public.tournament_teams(tournament_id,id),
 foreign key(tournament_id,winner_team_id) references public.tournament_teams(tournament_id,id),
 check(participant_a_id is distinct from participant_b_id or participant_a_id is null),check(team_a_id is distinct from team_b_id or team_a_id is null),
 check((participant_a_id is null and participant_b_id is null and winner_participant_id is null) or (team_a_id is null and team_b_id is null and winner_team_id is null)),
 check(winner_participant_id is null or winner_participant_id is not distinct from participant_a_id or winner_participant_id is not distinct from participant_b_id),
 check(winner_team_id is null or winner_team_id is not distinct from team_a_id or winner_team_id is not distinct from team_b_id)
);
create table dominonline_private.tournament_registration_receipts(
 user_id uuid not null references auth.users(id) on delete cascade,request_id uuid not null,
 tournament_id uuid not null references public.tournaments(id) on delete cascade,participant_id uuid not null references public.tournament_participants(id) on delete cascade,
 fee_paid bigint not null check(fee_paid>=0),balance_after bigint not null check(balance_after>=0),refund_paid bigint not null default 0,
 registered_at timestamptz not null default now(),primary key(user_id,request_id),unique(participant_id)
);
create index tournament_receipts_tournament_idx on dominonline_private.tournament_registration_receipts(tournament_id);
create table dominonline_private.tournament_admin_audit(
 id uuid primary key default gen_random_uuid(),tournament_id uuid not null references public.tournaments(id) on delete cascade,
 actor_id uuid references auth.users(id) on delete set null,action text not null,payload jsonb not null,created_at timestamptz not null default now()
);
create index tournament_audit_tournament_idx on dominonline_private.tournament_admin_audit(tournament_id,created_at);
create index tournament_audit_actor_idx on dominonline_private.tournament_admin_audit(actor_id);

create function dominonline_private.tournament_admin() returns boolean language sql stable security definer set search_path='' as $$
 select auth.uid() is not null and exists(select 1 from public.user_roles where user_id=auth.uid() and role='admin');
$$;
-- Private identity-only helper used by RLS; no caller-selected identity.
revoke all on function dominonline_private.tournament_admin() from public,anon,authenticated,service_role;
grant execute on function dominonline_private.tournament_admin() to authenticated;
do $$ declare n text;c text; begin
 foreach n in array array['tournaments','tournament_teams','tournament_participants','tournament_reward_definitions','tournament_reward_grants','tournament_matches'] loop
  execute format('alter table public.%I enable row level security',n);
  execute format('revoke all on public.%I from public,anon,authenticated,service_role',n);
  execute format('grant select on public.%I to authenticated',n);
  execute format('grant select,insert,update,delete on public.%I to service_role',n);
 end loop;
 foreach n in array array['tournament_registration_receipts','tournament_admin_audit'] loop
  execute format('alter table dominonline_private.%I enable row level security',n);
  execute format('revoke all on dominonline_private.%I from public,anon,authenticated,service_role',n);
  execute format('grant select,insert,update,delete on dominonline_private.%I to service_role',n);
 end loop;
 foreach c in array array['participant_a_id','participant_b_id','team_a_id','team_b_id','winner_participant_id','winner_team_id'] loop
  execute format('create index %I on public.tournament_matches(tournament_id,%I)','tm_'||c||'_idx',c);
 end loop;
end $$;
create policy tournaments_read on public.tournaments for select to authenticated using((is_visible and status<>'draft') or (select dominonline_private.tournament_admin()));
create policy tournament_participants_read on public.tournament_participants for select to authenticated using(user_id=(select auth.uid()) or (select dominonline_private.tournament_admin()));
create policy tournament_grants_read on public.tournament_reward_grants for select to authenticated using(user_id=(select auth.uid()) or (select dominonline_private.tournament_admin()));
create policy tournament_teams_read on public.tournament_teams for select to authenticated using(exists(select 1 from public.tournaments t where t.id=tournament_id));
create policy tournament_rewards_read on public.tournament_reward_definitions for select to authenticated using(exists(select 1 from public.tournaments t where t.id=tournament_id));
create policy tournament_matches_read on public.tournament_matches for select to authenticated using(exists(select 1 from public.tournaments t where t.id=tournament_id));

create function dominonline_private.tournament_json(t public.tournaments) returns jsonb language sql stable set search_path='' as $$
 select to_jsonb(t)||jsonb_build_object('participant_count',(select count(*) from public.tournament_participants p where p.tournament_id=t.id and p.registration_status not in('withdrawn','disqualified')),
 'rewards',coalesce((select jsonb_agg(to_jsonb(r)||jsonb_build_object('cosmetic_key',i.item_key,'cosmetic_name',i.display_name) order by r.placement_from,r.id)
 from public.tournament_reward_definitions r left join public.cosmetic_items i on i.id=r.cosmetic_item_id where r.tournament_id=t.id),'[]'::jsonb));
$$;
create function dominonline_private.get_tournaments(list_offset integer default 0,admin_view boolean default false) returns jsonb language plpgsql security definer set search_path='' as $$
declare result jsonb;begin
 if auth.uid() is null or not exists(select 1 from public.profiles where id=auth.uid()) then raise exception 'tournament_auth_required';end if;
 if list_offset is null or list_offset<0 or (admin_view and not dominonline_private.tournament_admin()) then raise exception 'tournament_admin_denied';end if;
 select coalesce(jsonb_agg(j order by start_at,id),'[]') into result from(select t.start_at,t.id,dominonline_private.tournament_json(t) j from public.tournaments t
 where admin_view or (t.is_visible and t.status<>'draft') order by t.start_at,t.id limit 50 offset list_offset) q;
 return jsonb_build_object('tournaments',result,'offset',list_offset,'has_more',(select count(*)>list_offset+50 from public.tournaments t where admin_view or(t.is_visible and t.status<>'draft')),
 'formats',jsonb_build_array('single_elimination','league'),'team_modes',jsonb_build_array('solo_1v1','team_2v2'),'refund_policies',jsonb_build_array('none','full_before_close','admin_only'));
end $$;
create function dominonline_private.get_tournament_details(tournament_id uuid,page_offset integer default 0) returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments; result jsonb;who uuid:=auth.uid();begin
 if who is null or page_offset is null or page_offset<0 then raise exception 'tournament_auth_required';end if;
 select * into t from public.tournaments x where x.id=tournament_id and ((x.is_visible and x.status<>'draft') or dominonline_private.tournament_admin());
 if t.id is null then raise exception 'tournament_unavailable';end if;
 result:=jsonb_build_object('tournament',dominonline_private.tournament_json(t),
 'own_registration',(select to_jsonb(p)||jsonb_build_object('fee_paid',coalesce(r.fee_paid,0),'refund_paid',coalesce(r.refund_paid,0)) from public.tournament_participants p left join dominonline_private.tournament_registration_receipts r on r.participant_id=p.id where p.tournament_id=t.id and p.user_id=who),
 'participants',coalesce((select jsonb_agg(j order by rank nulls last,score desc,id) from(select p.rank,p.score,p.id,
 jsonb_build_object('id',p.id,'username',v.username,'display_name',v.display_name,'team_id',p.team_id,'registration_status',p.registration_status,'rank',p.rank,'score',p.score,'wins',p.wins,'losses',p.losses,'seed',p.seed) j
 from public.tournament_participants p join public.profiles v on v.id=p.user_id where p.tournament_id=t.id order by p.rank nulls last,p.score desc,p.id limit 100 offset page_offset) rows),'[]'),
 'matches',coalesce((select jsonb_agg(to_jsonb(m) order by round_number,match_number) from public.tournament_matches m where m.tournament_id=t.id),'[]'),
 'teams',coalesce((select jsonb_agg(to_jsonb(a) order by a.id) from public.tournament_teams a where a.tournament_id=t.id),'[]'),
 'own_rewards',coalesce((select jsonb_agg(to_jsonb(g) order by granted_at,id) from public.tournament_reward_grants g where g.tournament_id=t.id and g.user_id=who),'[]'),
 'page_offset',page_offset,'has_more',(select count(*)>page_offset+100 from public.tournament_participants p where p.tournament_id=t.id));
 return result;
end $$;
create function dominonline_private.tournament_receipt(r dominonline_private.tournament_registration_receipts,duplicate boolean) returns jsonb language sql stable set search_path='' as $$
 select jsonb_build_object('tournament_id',r.tournament_id,'participant_id',r.participant_id,'user_id',r.user_id,'request_id',r.request_id,'fee_paid',r.fee_paid,'balance_after',r.balance_after,'duplicate',duplicate,
 'registration_status',p.registration_status,'participant_count',(select count(*) from public.tournament_participants q where q.tournament_id=r.tournament_id and q.registration_status not in('withdrawn','disqualified'))) from public.tournament_participants p where p.id=r.participant_id;
$$;
create function dominonline_private.register_for_tournament(tournament_id uuid,request_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare who uuid:=auth.uid(); t public.tournaments;r dominonline_private.tournament_registration_receipts;p public.profiles;pid uuid;balance bigint;begin
 if who is null or tournament_id is null or request_id is null then raise exception 'tournament_auth_required';end if;
 if request_id='00000000-0000-0000-0000-000000000000'::uuid then raise exception 'tournament_invalid_request';end if;
 -- Global order: tournament, then profiles in UUID order. Capacity and receipts serialize.
 select * into t from public.tournaments x where x.id=tournament_id for update;
 if t.id is null then raise exception 'tournament_unavailable';end if;
 select * into p from public.profiles where id=who for update;
 if p.id is null then raise exception 'tournament_auth_required';end if;
 select * into r from dominonline_private.tournament_registration_receipts x where x.user_id=who and x.request_id=register_for_tournament.request_id;
 if r.participant_id is not null then
  if r.tournament_id<>t.id then raise exception 'tournament_request_conflict';end if;return dominonline_private.tournament_receipt(r,true);
 end if;
 if not t.is_visible or t.status<>'registration_open' then raise exception 'tournament_registration_closed';end if;
 if clock_timestamp()<t.registration_start or clock_timestamp()>=t.registration_end then raise exception 'tournament_outside_window';end if;
 if exists(select 1 from public.tournament_participants x where x.tournament_id=t.id and x.user_id=who) then raise exception 'tournament_already_registered';end if;
 if p.level<t.minimum_level or (t.maximum_level is not null and p.level>t.maximum_level) then raise exception 'tournament_level_required';end if;
 if (select count(*) from public.tournament_participants x where x.tournament_id=t.id and x.registration_status not in('withdrawn','disqualified'))>=t.max_participants then raise exception 'tournament_full';end if;
 if p.coins<t.entry_coin_cost then raise exception 'tournament_insufficient_coins';end if;
 balance:=p.coins;
 if t.entry_coin_cost>0 then select coin_balance into balance from dominonline_private.apply_coins(who,-t.entry_coin_cost,'purchase','tournament-entry:'||request_id::text);end if;
 insert into public.tournament_participants(tournament_id,user_id) values(t.id,who) returning id into pid;
 insert into dominonline_private.tournament_registration_receipts(user_id,request_id,tournament_id,participant_id,fee_paid,balance_after) values(who,request_id,t.id,pid,t.entry_coin_cost,balance) returning * into r;
 return dominonline_private.tournament_receipt(r,false);
end $$;
create function dominonline_private.withdraw_from_tournament(tournament_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare who uuid:=auth.uid();t public.tournaments;p public.tournament_participants;r dominonline_private.tournament_registration_receipts;refund bigint:=0;begin
 if who is null then raise exception 'tournament_auth_required';end if;
 select * into t from public.tournaments x where x.id=tournament_id for update;
 select * into p from public.tournament_participants x where x.tournament_id=t.id and x.user_id=who;
 if p.id is null then raise exception 'tournament_registration_missing';end if;
 if p.registration_status='withdrawn' then return jsonb_build_object('withdrawn',true,'refund_paid',(select refund_paid from dominonline_private.tournament_registration_receipts where participant_id=p.id),'duplicate',true);end if;
 if not t.allow_withdrawal or t.status<>'registration_open' or clock_timestamp()>=t.registration_end or p.registration_status not in('registered','checked_in') then raise exception 'tournament_withdrawal_closed';end if;
 select * into r from dominonline_private.tournament_registration_receipts where participant_id=p.id;
 if t.refund_policy='full_before_close' and r.fee_paid>0 then
  refund:=r.fee_paid;perform dominonline_private.apply_coins(who,refund,'correction','tournament-refund:'||p.id::text);
 end if;
 update public.tournament_participants set registration_status='withdrawn',team_id=null where id=p.id;
 update dominonline_private.tournament_registration_receipts set refund_paid=refund where participant_id=p.id;
 return jsonb_build_object('withdrawn',true,'refund_paid',refund,'duplicate',false);
end $$;

create function dominonline_private.admin_tournament_action(tournament_id uuid,action text,payload jsonb default '{}') returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;rid uuid;member uuid;members uuid[];team uuid;slots uuid[];round integer;n integer;size integer;item uuid;begin
 if not dominonline_private.tournament_admin() then raise exception using errcode='42501',message='tournament_admin_denied';end if;
 if payload is null or jsonb_typeof(payload)<>'object' or octet_length(payload::text)>8192 then raise exception 'tournament_invalid_config';end if;
 if action='create' then
  if tournament_id is not null then raise exception 'tournament_invalid_config';end if;
  insert into public.tournaments(tournament_key,name,description,format,team_mode,registration_start,registration_end,start_at,end_at,minimum_level,maximum_level,max_participants,entry_coin_cost,is_visible,allow_withdrawal,refund_policy,created_by,metadata)
  values(payload->>'tournament_key',payload->>'name',nullif(payload->>'description',''),payload->>'format',payload->>'team_mode',
   (payload->>'registration_start')::timestamptz,(payload->>'registration_end')::timestamptz,(payload->>'start_at')::timestamptz,nullif(payload->>'end_at','')::timestamptz,
   coalesce((payload->>'minimum_level')::integer,1),nullif(payload->>'maximum_level','')::integer,(payload->>'max_participants')::integer,
   coalesce((payload->>'entry_coin_cost')::bigint,0),coalesce((payload->>'is_visible')::boolean,true),coalesce((payload->>'allow_withdrawal')::boolean,true),coalesce(payload->>'refund_policy','none'),auth.uid(),coalesce(payload->'metadata','{}')) returning * into t;
 else
  select * into t from public.tournaments x where x.id=tournament_id for update;
  if t.id is null then raise exception 'tournament_unavailable';end if;
  if action='edit' then
   if t.status<>'draft' then raise exception 'tournament_draft_only';end if;
   update public.tournaments x set name=coalesce(payload->>'name',x.name),description=coalesce(payload->>'description',x.description),
    format=coalesce(payload->>'format',x.format),team_mode=coalesce(payload->>'team_mode',x.team_mode),
    registration_start=coalesce((payload->>'registration_start')::timestamptz,x.registration_start),registration_end=coalesce((payload->>'registration_end')::timestamptz,x.registration_end),start_at=coalesce((payload->>'start_at')::timestamptz,x.start_at),
    end_at=case when payload?'end_at' then nullif(payload->>'end_at','')::timestamptz else x.end_at end,
    minimum_level=coalesce((payload->>'minimum_level')::integer,x.minimum_level),maximum_level=case when payload?'maximum_level' then nullif(payload->>'maximum_level','')::integer else x.maximum_level end,
    max_participants=coalesce((payload->>'max_participants')::integer,x.max_participants),entry_coin_cost=coalesce((payload->>'entry_coin_cost')::bigint,x.entry_coin_cost),
    is_visible=coalesce((payload->>'is_visible')::boolean,x.is_visible),allow_withdrawal=coalesce((payload->>'allow_withdrawal')::boolean,x.allow_withdrawal),refund_policy=coalesce(payload->>'refund_policy',x.refund_policy),
    metadata=coalesce(payload->'metadata',x.metadata) where x.id=t.id;
  elsif action='reward' then
   if t.status not in('draft','registration_open','registration_closed') then raise exception 'tournament_rewards_locked';end if;
   rid:=(payload->>'id')::uuid;
   if rid is null or (exists(select 1 from public.tournament_reward_definitions where id=rid and tournament_reward_definitions.tournament_id<>t.id)) then raise exception 'tournament_invalid_reward';end if;
   if not exists(select 1 from public.tournament_reward_definitions where id=rid) and (select count(*) from public.tournament_reward_definitions r where r.tournament_id=t.id)>=32 then raise exception 'tournament_reward_limit';end if;
   if payload->>'title_reward' is not null and not exists(select 1 from public.cosmetic_items where item_key=payload->>'title_reward' and category='title' and is_active) then raise exception 'tournament_invalid_reward';end if;
   if payload->>'badge_key' is not null and not exists(select 1 from public.cosmetic_items where item_key=payload->>'badge_key' and category='badge' and is_active) then raise exception 'tournament_invalid_reward';end if;
   item:=nullif(payload->>'cosmetic_item_id','')::uuid;
   if item is not null and not exists(select 1 from public.cosmetic_items where id=item and is_active) then raise exception 'tournament_invalid_reward';end if;
   insert into public.tournament_reward_definitions(id,tournament_id,placement_from,placement_to,coin_reward,xp_reward,cosmetic_item_id,title_reward,badge_key,metadata)
   values(rid,t.id,(payload->>'placement_from')::integer,(payload->>'placement_to')::integer,coalesce((payload->>'coin_reward')::bigint,0),coalesce((payload->>'xp_reward')::bigint,0),item,nullif(payload->>'title_reward',''),nullif(payload->>'badge_key',''),coalesce(payload->'metadata','{}'))
   on conflict(id) do update set placement_from=excluded.placement_from,placement_to=excluded.placement_to,coin_reward=excluded.coin_reward,xp_reward=excluded.xp_reward,cosmetic_item_id=excluded.cosmetic_item_id,title_reward=excluded.title_reward,badge_key=excluded.badge_key,metadata=excluded.metadata;
  elsif action='remove_reward' then
   if t.status not in('draft','registration_open','registration_closed') then raise exception 'tournament_rewards_locked';end if;
   delete from public.tournament_reward_definitions r where r.tournament_id=t.id and r.id=(payload->>'id')::uuid;
  elsif action='team' then
   if t.team_mode<>'team_2v2' or t.status<>'registration_closed' then raise exception 'tournament_invalid_team';end if;
   select array_agg(value::uuid) into members from jsonb_array_elements_text(payload->'participant_ids');
   if cardinality(members)<>2 or members[1]=members[2] or (select count(*) from public.tournament_participants p where p.tournament_id=t.id and p.id=any(members) and p.team_id is null and p.registration_status in('registered','checked_in'))<>2 then raise exception 'tournament_invalid_team';end if;
   insert into public.tournament_teams(tournament_id,name,captain_user_id) values(t.id,payload->>'name',(select user_id from public.tournament_participants where id=members[1])) returning id into team;
   update public.tournament_participants set team_id=team where id=any(members);
  elsif action='bracket' then
   if t.format<>'single_elimination' or t.status<>'registration_closed' then raise exception 'tournament_bracket_unavailable';end if;
   if not exists(select 1 from public.tournament_matches m where m.tournament_id=t.id) then
    if t.team_mode='solo_1v1' then select array_agg(p.id order by p.seed nulls last,p.registered_at,p.id) into slots from public.tournament_participants p where p.tournament_id=t.id and p.registration_status in('registered','checked_in');
    else
     if exists(select 1 from public.tournament_participants p where p.tournament_id=t.id and p.registration_status in('registered','checked_in') and p.team_id is null) or exists(select 1 from public.tournament_teams z where z.tournament_id=t.id and (select count(*) from public.tournament_participants p where p.team_id=z.id and p.registration_status in('registered','checked_in'))<>2) then raise exception 'tournament_invalid_team';end if;
     select array_agg(z.id order by z.id) into slots from public.tournament_teams z where z.tournament_id=t.id;
    end if;
    if coalesce(cardinality(slots),0)<2 then raise exception 'tournament_not_enough_participants';end if;
    size:=2;while size<cardinality(slots) loop size:=size*2;end loop;round:=1;
    while size>=2 loop
     for n in 1..size/2 loop
      insert into public.tournament_matches(tournament_id,round_number,match_number,participant_a_id,participant_b_id,team_a_id,team_b_id,status,metadata)
      values(t.id,round,n,case when round=1 and t.team_mode='solo_1v1' then slots[2*n-1] end,case when round=1 and t.team_mode='solo_1v1' then slots[2*n] end,
       case when round=1 and t.team_mode='team_2v2' then slots[2*n-1] end,case when round=1 and t.team_mode='team_2v2' then slots[2*n] end,
       case when round=1 and slots[2*n] is not null then 'ready' else 'pending' end,jsonb_build_object('foundation_only',true,'bye',round=1 and slots[2*n] is null));
     end loop;size:=size/2;round:=round+1;
    end loop;
   end if;
  elsif action='placement' then
   if t.status<>'in_progress' then raise exception 'tournament_placement_locked';end if;
   member:=(payload->>'participant_id')::uuid;
   if not exists(select 1 from public.tournament_participants p where p.id=member and p.tournament_id=t.id and p.registration_status in('active','eliminated')) then raise exception 'tournament_invalid_placement';end if;
   if (payload->>'rank')::integer not between 1 and t.max_participants then raise exception 'tournament_invalid_placement';end if;
   if exists(select 1 from public.tournament_participants p where p.tournament_id=t.id and p.id<>member and p.rank=(payload->>'rank')::integer and (t.team_mode='solo_1v1' or p.team_id is distinct from (select team_id from public.tournament_participants where id=member))) then raise exception 'tournament_rank_conflict';end if;
   update public.tournament_participants p set rank=(payload->>'rank')::integer,score=coalesce((payload->>'score')::bigint,p.score),wins=coalesce((payload->>'wins')::integer,p.wins),losses=coalesce((payload->>'losses')::integer,p.losses)
    where p.tournament_id=t.id and (p.id=member or(t.team_mode='team_2v2' and p.team_id=(select team_id from public.tournament_participants where id=member)));
  elsif action in('open','close','start','complete','cancel') then
   if t.status in('completed','cancelled') then raise exception 'tournament_terminal';end if;
   if action='open' and t.status='draft' then
    if clock_timestamp()>=t.registration_end then raise exception 'tournament_outside_window';end if;
    update public.tournaments set status='registration_open' where id=t.id;
   elsif action='close' and t.status='registration_open' then update public.tournaments set status='registration_closed' where id=t.id;
   elsif action='start' and t.status='registration_closed' then
    if clock_timestamp()<t.start_at then raise exception 'tournament_not_started';end if;
    if (select count(*) from public.tournament_participants p where p.tournament_id=t.id and p.registration_status in('registered','checked_in'))<(case when t.team_mode='team_2v2' then 4 else 2 end) then raise exception 'tournament_not_enough_participants';end if;
    if t.team_mode='team_2v2' and (exists(select 1 from public.tournament_participants p where p.tournament_id=t.id and p.registration_status in('registered','checked_in') and p.team_id is null) or exists(select 1 from public.tournament_teams z where z.tournament_id=t.id and (select count(*) from public.tournament_participants p where p.team_id=z.id and p.registration_status in('registered','checked_in'))<>2)) then raise exception 'tournament_invalid_team';end if;
    update public.tournaments set status='in_progress' where id=t.id;update public.tournament_participants set registration_status='active' where tournament_participants.tournament_id=t.id and registration_status in('registered','checked_in');
   elsif action='complete' and t.status='in_progress' then
    if exists(select 1 from public.tournament_participants p where p.tournament_id=t.id and p.registration_status in('active','eliminated') and p.rank is null) then raise exception 'tournament_placements_missing';end if;
    update public.tournaments set status='completed',end_at=clock_timestamp() where id=t.id;
   elsif action='cancel' then
    update public.tournaments set status='cancelled' where id=t.id;update public.tournament_matches set status='cancelled' where tournament_matches.tournament_id=t.id and status not in('completed','forfeit');
   else raise exception 'tournament_invalid_transition';end if;
  else raise exception 'tournament_invalid_action';end if;
 end if;
 update public.tournaments set updated_at=clock_timestamp() where id=t.id returning * into t;
 insert into dominonline_private.tournament_admin_audit(tournament_id,actor_id,action,payload) values(t.id,auth.uid(),action,payload);
 return dominonline_private.tournament_json(t);
end $$;

create function dominonline_private.finalize_tournament_rewards(tournament_id uuid) returns jsonb language plpgsql security definer set search_path='' as $$
declare t public.tournaments;p record;r public.tournament_reward_definitions;k record;ref text;gid uuid;items jsonb;new_count integer:=0;begin
 if not dominonline_private.tournament_admin() then raise exception using errcode='42501',message='tournament_admin_denied';end if;
 select * into t from public.tournaments x where x.id=tournament_id for update;
 if t.id is null or t.status<>'completed' then raise exception 'tournament_not_completed';end if;
 if t.rewards_finalized_at is not null then return jsonb_build_object('tournament_id',t.id,'new_grants',0,'duplicate',true);end if;
 if exists(select 1 from public.tournament_participants x where x.tournament_id=t.id and x.registration_status in('active','eliminated') and x.rank is null) then raise exception 'tournament_placements_missing';end if;
 -- Prelock all profiles in stable order, matching gift lock order; whole package atomic.
 perform v.id from public.profiles v join public.tournament_participants x on x.user_id=v.id where x.tournament_id=t.id order by v.id for update of v;
 for p in select * from public.tournament_participants x where x.tournament_id=t.id and x.registration_status in('active','eliminated') order by x.user_id loop
  for r in select * from public.tournament_reward_definitions x where x.tournament_id=t.id and p.rank between x.placement_from and x.placement_to order by x.id loop
   ref:='tour:'||t.id::text||':'||r.id::text||':'||p.user_id::text;gid:=gen_random_uuid();items:='[]';
   if exists(select 1 from public.tournament_reward_grants g where g.user_id=p.user_id and g.reward_definition_id=r.id) then continue;end if;
   if r.coin_reward>0 then perform dominonline_private.apply_coins(p.user_id,r.coin_reward,'match_reward',ref);end if;
   if r.xp_reward>0 then perform dominonline_private.apply_xp(p.user_id,r.xp_reward,'tournament',ref);end if;
   for k in select i.item_key from public.cosmetic_items i where i.id=r.cosmetic_item_id or i.item_key in(r.title_reward,r.badge_key) order by i.id loop
    items:=items||jsonb_build_array(dominonline_private.grant_cosmetic(p.user_id,k.item_key,'tournament_reward',gid::text||':'||k.item_key,1,null));
   end loop;
   insert into public.tournament_reward_grants(id,tournament_id,user_id,reward_definition_id,coin_amount,xp_amount,cosmetic_item_id,reference_id,item_grants) values(gid,t.id,p.user_id,r.id,r.coin_reward,r.xp_reward,r.cosmetic_item_id,ref,items);new_count:=new_count+1;
  end loop;
 end loop;
 update public.tournaments set rewards_finalized_at=clock_timestamp(),updated_at=clock_timestamp() where id=t.id;
 insert into dominonline_private.tournament_admin_audit(tournament_id,actor_id,action,payload) values(t.id,auth.uid(),'finalize',jsonb_build_object('new_grants',new_count));
 return jsonb_build_object('tournament_id',t.id,'new_grants',new_count,'duplicate',false);
end $$;
create function public.get_tournaments(list_offset integer default 0,admin_view boolean default false) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.get_tournaments(list_offset,admin_view);$$;
create function public.get_tournament_details(tournament_id uuid,page_offset integer default 0) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.get_tournament_details(tournament_id,page_offset);$$;
create function public.register_for_tournament(tournament_id uuid,request_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.register_for_tournament(tournament_id,request_id);$$;
create function public.withdraw_from_tournament(tournament_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.withdraw_from_tournament(tournament_id);$$;
create function public.admin_tournament_action(tournament_id uuid,action text,payload jsonb default '{}') returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.admin_tournament_action(tournament_id,action,payload);$$;
create function public.finalize_tournament_rewards(tournament_id uuid) returns jsonb language sql security invoker set search_path='' as $$select dominonline_private.finalize_tournament_rewards(tournament_id);$$;
revoke all on function dominonline_private.tournament_json(public.tournaments),dominonline_private.tournament_receipt(dominonline_private.tournament_registration_receipts,boolean) from public,anon,authenticated,service_role;
do $$declare f record;begin
 for f in select p.oid::regprocedure sig from pg_proc p join pg_namespace n on n.oid=p.pronamespace where n.nspname in('public','dominonline_private') and p.proname in('get_tournaments','get_tournament_details','register_for_tournament','withdraw_from_tournament','admin_tournament_action','finalize_tournament_rewards') loop
  execute format('revoke all on function %s from public,anon,authenticated,service_role',f.sig);
  execute format('grant execute on function %s to authenticated',f.sig);
 end loop;
end $$;
comment on table public.tournament_matches is 'Bracket scaffold only; no client result writes, authoritative server integration and advancement pending.';
comment on table public.tournament_reward_grants is 'Atomic trusted placement rewards, frozen at start; cosmetics/badge/title reuse inventory ownership.';
comment on table public.tournaments is 'Fees/refunds/configuration are backend data. Cancellation never automatically refunds. Withdrawn entrants cannot rejoin in this foundation.';
notify pgrst,'reload schema';
commit;
