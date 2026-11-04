-- Social friends and invitations. Draft only: do not apply automatically.
begin;

create table public.friendships (
 id uuid primary key default gen_random_uuid(),
 requester uuid not null references auth.users(id) on delete cascade,
 addressee uuid not null references auth.users(id) on delete cascade,
 status text not null default 'pending' check(status in ('pending','accepted')),
 created_at timestamptz not null default clock_timestamp(),
 constraint friendships_not_self check(requester <> addressee)
);
create unique index friendships_unordered_pair on public.friendships
 (least(requester,addressee),greatest(requester,addressee));
create index friendships_requester_status on public.friendships(requester,status);
create index friendships_addressee_status on public.friendships(addressee,status);

create table public.social_presence (
 user_id uuid primary key references auth.users(id) on delete cascade,
 last_seen_at timestamptz not null default clock_timestamp()
);
create table public.room_invites (
 id uuid primary key default gen_random_uuid(),
 from_user uuid not null references auth.users(id) on delete cascade,
 to_user uuid not null references auth.users(id) on delete cascade,
 room_id uuid not null references dominonline_private.friend_rooms(id) on delete cascade,
 room_code text not null check(room_code ~ '^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{6}$'),
 created_at timestamptz not null default clock_timestamp(),
 expires_at timestamptz not null default clock_timestamp()+interval '10 minutes',
 accepted_at timestamptz,
 constraint room_invites_not_self check(from_user <> to_user)
);
create index room_invites_recipient_expiry on public.room_invites(to_user,expires_at);
create index room_invites_sender on public.room_invites(from_user);
create index room_invites_room on public.room_invites(room_id);
-- Separate audit budget: closing a room or removing a friend cannot reset it.
create table dominonline_private.social_invite_sends (
 id uuid primary key default gen_random_uuid(),
 sender_id uuid not null references auth.users(id) on delete cascade,
 sent_at timestamptz not null default clock_timestamp()
);
create index social_invite_sends_sender_time on dominonline_private.social_invite_sends(sender_id,sent_at);

alter table public.friendships enable row level security;
alter table public.social_presence enable row level security;
alter table public.room_invites enable row level security;
alter table dominonline_private.social_invite_sends enable row level security;
revoke all on public.friendships,public.social_presence,public.room_invites,
 dominonline_private.social_invite_sends from public,anon,authenticated,service_role;
grant select on public.friendships,public.social_presence,public.room_invites to authenticated;
create policy friendships_participants on public.friendships for select to authenticated
 using ((select auth.uid())=requester or (select auth.uid())=addressee);
create policy room_invites_participants on public.room_invites for select to authenticated
 using ((select auth.uid())=from_user or (select auth.uid())=to_user);
create policy social_presence_self on public.social_presence for select to authenticated
 using ((select auth.uid())=user_id);

create function dominonline_private.social_caller() returns uuid
language sql stable security definer set search_path='' as $$
 select p.id from public.profiles p join auth.users u on u.id=p.id
 where p.id=auth.uid() and not coalesce(u.is_anonymous,false)
 and coalesce(auth.jwt()->>'is_anonymous','false') <> 'true';
$$;
create function dominonline_private.social_friend_count(who uuid) returns bigint
language sql stable security invoker set search_path='' as $$
 select count(*) from public.friendships f where f.status='accepted' and (f.requester=$1 or f.addressee=$1);
$$;

create function dominonline_private.send_friend_request(target_display_name text) returns jsonb
language plpgsql security definer set search_path='' as $$
declare
 caller uuid:=dominonline_private.social_caller();
 clean_name text:=btrim(target_display_name);
 targets uuid[];
 target uuid;
 relation public.friendships;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 if clean_name is null or char_length(clean_name) not between 1 and 64 or clean_name ~ '[[:cntrl:]]' then
  return jsonb_build_object('error','social_name_invalid');
 end if;
 -- Display names are not unique. Exact case-sensitive matches only; never pick
 -- an arbitrary account when several profiles share the requested name.
 select array_agg(p.id) into targets from public.profiles p join auth.users u on u.id=p.id
 where p.display_name collate "C"=clean_name collate "C" and not coalesce(u.is_anonymous,false);
 if coalesce(cardinality(targets),0)=0 then return jsonb_build_object('error','social_user_not_found'); end if;
 if cardinality(targets)<>1 then return jsonb_build_object('error','social_name_ambiguous'); end if;
 target:=targets[1];
 if target=caller then return jsonb_build_object('error','social_self_denied'); end if;
 -- Every social relationship mutation takes both profile locks in UUID order.
 -- Counts and inserts/accepts are serialized even for different friend pairs.
 perform p.id from public.profiles p where p.id in(caller,target) order by p.id for update;
 if not exists(select 1 from public.profiles p where p.id=caller)
 or not exists(select 1 from public.profiles p where p.id=target) then
  return jsonb_build_object('error','social_user_not_found');
 end if;
 select * into relation from public.friendships f
 where least(f.requester,f.addressee)=least(caller,target)
 and greatest(f.requester,f.addressee)=greatest(caller,target);
 if relation.id is null then
  if dominonline_private.social_friend_count(caller)>=200 or dominonline_private.social_friend_count(target)>=200 then
   return jsonb_build_object('error','social_friend_limit');
  end if;
  if (select count(*) from public.friendships f where f.requester=caller and f.status='pending')>=20 then
   return jsonb_build_object('error','social_pending_limit');
  end if;
  insert into public.friendships(requester,addressee) values(caller,target) returning * into relation;
 end if;
 return jsonb_build_object('id',relation.id,'friend_id',target,'status',relation.status,'direction',
  case when relation.status='accepted' then 'accepted' when relation.requester=caller then 'outgoing' else 'incoming' end);
end $$;

create function dominonline_private.respond_friend_request(p_id uuid,p_accept boolean) returns jsonb
language plpgsql security definer set search_path='' as $$
declare caller uuid:=dominonline_private.social_caller(); relation public.friendships;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 select * into relation from public.friendships f where f.id=p_id and f.addressee=caller;
 if relation.id is null or p_accept is null then return jsonb_build_object('error','social_request_denied'); end if;
 perform p.id from public.profiles p where p.id in(relation.requester,relation.addressee) order by p.id for update;
 select * into relation from public.friendships f where f.id=p_id and f.addressee=caller for update;
 if relation.id is null then return jsonb_build_object('error','social_request_denied'); end if;
 if relation.status='accepted' then
  if p_accept then return jsonb_build_object('id',relation.id,'status','accepted'); end if;
  return jsonb_build_object('error','social_request_denied');
 end if;
 if not p_accept then
  delete from public.friendships f where f.id=relation.id;
  return jsonb_build_object('id',relation.id,'status','declined');
 end if;
 if dominonline_private.social_friend_count(relation.requester)>=200 or dominonline_private.social_friend_count(caller)>=200 then
  return jsonb_build_object('error','social_friend_limit');
 end if;
 update public.friendships f set status='accepted' where f.id=relation.id;
 return jsonb_build_object('id',relation.id,'status','accepted');
end $$;

create function dominonline_private.remove_friend(p_id uuid) returns jsonb
language plpgsql security definer set search_path='' as $$
declare caller uuid:=dominonline_private.social_caller(); relation public.friendships;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 select * into relation from public.friendships f where f.id=p_id and caller in(f.requester,f.addressee);
 if relation.id is null then return jsonb_build_object('error','social_friendship_denied'); end if;
 perform p.id from public.profiles p where p.id in(relation.requester,relation.addressee) order by p.id for update;
 select * into relation from public.friendships f where f.id=p_id and caller in(f.requester,f.addressee) for update;
 if relation.id is null then return jsonb_build_object('error','social_friendship_denied'); end if;
 delete from public.room_invites i where
  (i.from_user=relation.requester and i.to_user=relation.addressee)
  or (i.from_user=relation.addressee and i.to_user=relation.requester);
 delete from public.friendships f where f.id=relation.id;
 return jsonb_build_object('id',relation.id,'removed',true);
end $$;

create function dominonline_private.list_friends() returns jsonb
language plpgsql security definer set search_path='' as $$
declare caller uuid:=dominonline_private.social_caller(); result jsonb;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 select coalesce(jsonb_agg(jsonb_build_object('id',f.id,'friend_id',p.id,'display_name',p.display_name,
  'level',p.level,'online',coalesce(s.last_seen_at>clock_timestamp()-interval '2 minutes',false),
  'status',f.status,'direction',case when f.status='accepted' then 'accepted' when f.requester=caller then 'outgoing' else 'incoming' end)
  order by f.status,p.display_name,f.id),'[]'::jsonb) into result
 from public.friendships f join public.profiles p on p.id=case when f.requester=caller then f.addressee else f.requester end
 left join public.social_presence s on s.user_id=p.id
 where caller in(f.requester,f.addressee);
 return jsonb_build_object('friends',result);
end $$;

create function dominonline_private.touch_presence() returns jsonb
language plpgsql security definer set search_path='' as $$
declare caller uuid:=dominonline_private.social_caller();
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 insert into public.social_presence(user_id,last_seen_at) values(caller,clock_timestamp())
 on conflict(user_id) do update set last_seen_at=excluded.last_seen_at;
 return jsonb_build_object('online',true);
end $$;

create function dominonline_private.send_room_invite(friend_id uuid,room_code text) returns jsonb
language plpgsql security definer set search_path='' as $$
declare
 caller uuid:=dominonline_private.social_caller();
 clean_code text:=upper(btrim(room_code));
 room dominonline_private.friend_rooms;
 invitation public.room_invites;
 checked_at timestamptz;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 if friend_id is null or friend_id=caller then return jsonb_build_object('error','social_self_denied'); end if;
 if clean_code is null or clean_code !~ '^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{6}$' then
  return jsonb_build_object('error','friend_room_code_invalid');
 end if;
 perform p.id from public.profiles p where p.id in(caller,friend_id) order by p.id for update;
 if not exists(select 1 from public.friendships f where f.status='accepted'
  and least(f.requester,f.addressee)=least(caller,friend_id) and greatest(f.requester,f.addressee)=greatest(caller,friend_id)) then
  return jsonb_build_object('error','social_friend_required');
 end if;
 select * into room from dominonline_private.friend_rooms r where r.code=clean_code for update;
 checked_at:=clock_timestamp();
 if room.id is null or room.owner_id<>caller then return jsonb_build_object('error','social_room_owner_required'); end if;
 if room.expires_at<=checked_at or room.status='starting' then return jsonb_build_object('error','friend_room_unavailable'); end if;
 if room.status='playing' then return jsonb_build_object('error','friend_room_playing'); end if;
 if room.player_count>=4 then return jsonb_build_object('error','friend_room_full'); end if;
 delete from public.room_invites i where i.from_user=caller and i.expires_at<=checked_at;
 delete from dominonline_private.social_invite_sends s where s.sender_id=caller and s.sent_at<=checked_at-interval '1 hour';
 if (select count(*) from dominonline_private.social_invite_sends s where s.sender_id=caller)>=30 then
  return jsonb_build_object('error','social_invite_limit');
 end if;
 insert into dominonline_private.social_invite_sends(sender_id,sent_at) values(caller,checked_at);
 insert into public.room_invites(from_user,to_user,room_id,room_code,created_at,expires_at)
 values(caller,friend_id,room.id,room.code,checked_at,checked_at+interval '10 minutes') returning * into invitation;
 return jsonb_build_object('id',invitation.id,'expires_at',invitation.expires_at);
end $$;

create function dominonline_private.list_my_invites() returns jsonb
language plpgsql security definer set search_path='' as $$
declare caller uuid:=dominonline_private.social_caller(); result jsonb;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 select coalesce(jsonb_agg(q.summary order by q.created_at desc,q.id),'[]'::jsonb) into result from (
  select i.id,i.created_at,jsonb_build_object('id',i.id,'from_user',i.from_user,'from_display_name',p.display_name,
   'room_code',i.room_code,'expires_at',i.expires_at) summary
  from public.room_invites i join public.profiles p on p.id=i.from_user
  join dominonline_private.friend_rooms r on r.id=i.room_id and r.owner_id=i.from_user and r.code=i.room_code
  where i.to_user=caller and i.accepted_at is null and i.expires_at>clock_timestamp()
   and r.expires_at>clock_timestamp() and r.status='open' and r.player_count<4
   and exists(select 1 from public.friendships f where f.status='accepted'
    and least(f.requester,f.addressee)=least(caller,i.from_user) and greatest(f.requester,f.addressee)=greatest(caller,i.from_user))
  order by i.created_at desc,i.id limit 50
 ) q;
 return jsonb_build_object('invites',result);
end $$;

create function dominonline_private.accept_room_invite(p_id uuid) returns jsonb
language plpgsql security definer set search_path='' as $$
declare
 caller uuid:=dominonline_private.social_caller();
 invitation public.room_invites;
 room dominonline_private.friend_rooms;
 checked_at timestamptz;
begin
 if caller is null then return jsonb_build_object('error','social_auth_required'); end if;
 select * into invitation from public.room_invites i where i.id=p_id and i.to_user=caller;
 if invitation.id is null then return jsonb_build_object('error','social_invite_denied'); end if;
 perform p.id from public.profiles p where p.id in(caller,invitation.from_user) order by p.id for update;
 -- Lock room before invitation: close_friend_room locks room then cascades its
 -- invitations. Matching that order avoids a close-versus-accept deadlock.
 select * into room from dominonline_private.friend_rooms r where r.id=invitation.room_id for update;
 select * into invitation from public.room_invites i where i.id=p_id and i.to_user=caller for update;
 checked_at:=clock_timestamp();
 if invitation.id is null then return jsonb_build_object('error','social_invite_denied'); end if;
 if invitation.expires_at<=checked_at then return jsonb_build_object('error','social_invite_expired'); end if;
 if not exists(select 1 from public.friendships f where f.status='accepted'
  and least(f.requester,f.addressee)=least(caller,invitation.from_user)
  and greatest(f.requester,f.addressee)=greatest(caller,invitation.from_user)) then
  return jsonb_build_object('error','social_friend_required');
 end if;
 -- Bind the grant to the original UUID, code and authenticated host, not a
 -- later room that happens to reuse the public code.
 if room.id is null or room.owner_id<>invitation.from_user or room.code<>invitation.room_code
  or room.expires_at<=checked_at or room.status='starting' then
  return jsonb_build_object('error','friend_room_unavailable');
 end if;
 if room.status='playing' then return jsonb_build_object('error','friend_room_playing'); end if;
 if room.player_count>=4 then return jsonb_build_object('error','friend_room_full'); end if;
 update public.room_invites i set accepted_at=coalesce(i.accepted_at,checked_at) where i.id=invitation.id;
 -- Exact join_friend_room response contract, with the valid invite replacing
 -- only its password check. No password or password hash crosses this API.
 return jsonb_build_object('id',room.id,'name',room.name,'code',room.code,'host',room.host,'port',room.port,
  'encryption_reference',room.encryption_reference,'encryption_key',encode(room.encryption_key,'hex'),'expires_at',room.expires_at);
end $$;

create function public.send_friend_request(target_display_name text) returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.send_friend_request($1); $$;
create function public.respond_friend_request(id uuid,accept boolean) returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.respond_friend_request($1,$2); $$;
create function public.remove_friend(id uuid) returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.remove_friend($1); $$;
create function public.list_friends() returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.list_friends(); $$;
create function public.touch_presence() returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.touch_presence(); $$;
create function public.send_room_invite(friend_id uuid,room_code text) returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.send_room_invite($1,$2); $$;
create function public.list_my_invites() returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.list_my_invites(); $$;
create function public.accept_room_invite(id uuid) returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.accept_room_invite($1); $$;

revoke all on function dominonline_private.social_caller(),dominonline_private.social_friend_count(uuid)
 from public,anon,authenticated,service_role;
revoke all on function
 dominonline_private.send_friend_request(text),dominonline_private.respond_friend_request(uuid,boolean),
 dominonline_private.remove_friend(uuid),dominonline_private.list_friends(),dominonline_private.touch_presence(),
 dominonline_private.send_room_invite(uuid,text),dominonline_private.list_my_invites(),dominonline_private.accept_room_invite(uuid),
 public.send_friend_request(text),public.respond_friend_request(uuid,boolean),public.remove_friend(uuid),
 public.list_friends(),public.touch_presence(),public.send_room_invite(uuid,text),public.list_my_invites(),public.accept_room_invite(uuid)
 from public,anon,authenticated,service_role;
grant execute on function
 dominonline_private.send_friend_request(text),dominonline_private.respond_friend_request(uuid,boolean),
 dominonline_private.remove_friend(uuid),dominonline_private.list_friends(),dominonline_private.touch_presence(),
 dominonline_private.send_room_invite(uuid,text),dominonline_private.list_my_invites(),dominonline_private.accept_room_invite(uuid),
 public.send_friend_request(text),public.respond_friend_request(uuid,boolean),public.remove_friend(uuid),
 public.list_friends(),public.touch_presence(),public.send_room_invite(uuid,text),public.list_my_invites(),public.accept_room_invite(uuid)
 to authenticated;

comment on column public.friendships.id is 'Relationship UUID accepted by respond_friend_request and remove_friend.';
comment on function public.send_room_invite(uuid,text) is 'friend_id is the accepted friend Auth user UUID, not a friendship row UUID. Caller must host the current room.';
comment on table public.social_presence is 'Self-only raw presence. Friends see only the derived last-two-minutes online boolean through list_friends.';
comment on table public.room_invites is 'Recipient-only redemption; invitation substitutes for the room password. Lifecycle admission still validates the current host, original room identity, expiry, status and capacity.';
notify pgrst, 'reload schema';
commit;
