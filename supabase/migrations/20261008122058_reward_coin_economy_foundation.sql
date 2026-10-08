-- Only trusted backend completion records are claimable. No local match/ad trust.
begin;
create table public.xp_reward_rules (
 source text primary key check(source in ('vs_computer_complete','online_match_complete','online_match_win','tournament_match_complete','tournament_win','admin_grant')),
 xp_amount bigint not null check(xp_amount>=0), enabled boolean not null default true,
 description text check(description is null or char_length(description)<=256), updated_at timestamptz not null default now()
);
insert into public.xp_reward_rules(source,xp_amount,enabled) values
 ('vs_computer_complete',5,true),('online_match_complete',10,true),('online_match_win',15,true),
 ('tournament_match_complete',0,false),('tournament_win',0,false),('admin_grant',0,false);
create table public.coin_reward_rules (
 source text primary key check(source in ('vs_computer_complete','online_match_complete','tournament_match_complete')),
 normal_amount bigint not null check(normal_amount>=0), rewarded_total_amount bigint not null check(rewarded_total_amount>=normal_amount),
 enabled boolean not null default false, rewarded_enabled boolean not null default false,
 updated_at timestamptz not null default now(), check(not enabled or normal_amount>0)
);
insert into public.coin_reward_rules(source,normal_amount,rewarded_total_amount,enabled,rewarded_enabled) values
 ('vs_computer_complete',1,10,true,false),('online_match_complete',0,0,false,false),('tournament_match_complete',0,0,false,false);
alter table public.xp_reward_rules enable row level security;
alter table public.coin_reward_rules enable row level security;
revoke all on public.xp_reward_rules,public.coin_reward_rules from public,anon,authenticated,service_role;
grant select on public.xp_reward_rules,public.coin_reward_rules to authenticated;
grant select,insert,update,delete on public.xp_reward_rules,public.coin_reward_rules to service_role;
create policy xp_reward_rules_read on public.xp_reward_rules for select to authenticated using(true);
create policy coin_reward_rules_read on public.coin_reward_rules for select to authenticated using(true);
create trigger xp_reward_rules_updated before update on public.xp_reward_rules for each row execute function dominonline_private.set_profile_updated_at();
create trigger coin_reward_rules_updated before update on public.coin_reward_rules for each row execute function dominonline_private.set_profile_updated_at();

create table public.coin_transactions (
 id uuid primary key default gen_random_uuid(), user_id uuid not null references public.profiles(id) on delete cascade,
 amount bigint not null check(amount<>0), source text not null check(source in ('match_reward','admin_grant','purchase','correction','daily_reward','achievement')),
 reference_id text check(reference_id is null or char_length(reference_id) between 1 and 128),
 balance_after bigint not null check(balance_after>=0), created_at timestamptz not null default now()
);
create unique index coin_transactions_event_key on public.coin_transactions(user_id,source,reference_id) where reference_id is not null;
create index coin_transactions_user_created_idx on public.coin_transactions(user_id,created_at desc);
alter table public.coin_transactions enable row level security;
revoke all on public.coin_transactions from public,anon,authenticated,service_role;
grant select,insert on public.coin_transactions to service_role;

create table public.match_reward_events (
 id uuid primary key default gen_random_uuid(), user_id uuid not null references public.profiles(id) on delete cascade,
 match_id uuid not null, mode text not null check(mode in ('vs_computer','online','tournament')),
 xp_rule_source text not null references public.xp_reward_rules(source),
 coin_rule_source text not null references public.coin_reward_rules(source),
 reward_state text not null default 'pending' check(reward_state in ('pending','normal_claimed','rewarded_claimed')),
 created_at timestamptz not null default now(), claimed_at timestamptz,
 xp_gained bigint,coins_gained bigint,total_xp bigint,coin_balance bigint,level_before integer,level_after integer,
 unique(user_id,match_id),
 check((mode='vs_computer' and xp_rule_source='vs_computer_complete' and coin_rule_source='vs_computer_complete')
    or (mode='online' and xp_rule_source in ('online_match_complete','online_match_win') and coin_rule_source='online_match_complete')
    or (mode='tournament' and xp_rule_source in ('tournament_match_complete','tournament_win') and coin_rule_source='tournament_match_complete')),
 check((reward_state='pending' and claimed_at is null and xp_gained is null and coins_gained is null and total_xp is null and coin_balance is null and level_before is null and level_after is null)
    or (reward_state<>'pending' and claimed_at is not null and xp_gained is not null and xp_gained>=0 and coins_gained is not null and coins_gained>0
      and total_xp is not null and total_xp>=0 and coin_balance is not null and coin_balance>=0 and level_before is not null and level_before>=1 and level_after is not null and level_after>=level_before))
);
create index match_reward_events_xp_rule_idx on public.match_reward_events(xp_rule_source);
create index match_reward_events_coin_rule_idx on public.match_reward_events(coin_rule_source);
alter table public.match_reward_events enable row level security;
revoke all on public.match_reward_events from public,anon,authenticated,service_role;
grant select on public.match_reward_events to authenticated;
grant select,insert,update,delete on public.match_reward_events to service_role;
create policy match_reward_events_own on public.match_reward_events for select to authenticated using((select auth.uid())=user_id);

-- A future verifier must authenticate provider callbacks before writing here.
-- No verification endpoint or client insertion exists. Automation inserts only
-- rollback-only simulated proofs and enables the ad rule only inside ROLLBACK.
create table dominonline_private.rewarded_ad_verifications (
 event_id uuid primary key references public.match_reward_events(id) on delete cascade,
 provider text not null check(char_length(provider) between 1 and 64),
 provider_transaction_id text not null check(char_length(provider_transaction_id) between 1 and 128),
 verified_at timestamptz not null default now(), expires_at timestamptz not null,
 consumed_at timestamptz, unique(provider,provider_transaction_id), check(expires_at>verified_at)
);
alter table dominonline_private.rewarded_ad_verifications enable row level security;
revoke all on dominonline_private.rewarded_ad_verifications from public,anon,authenticated,service_role;
grant select,insert,update on dominonline_private.rewarded_ad_verifications to service_role;

create function dominonline_private.apply_coins(target_user uuid,delta bigint,award_source text,event_reference text default null)
returns table(transaction_id uuid,coin_balance bigint)
language plpgsql security invoker set search_path='' as $$
declare previous bigint; next_balance numeric; written uuid;
begin
 if target_user is null or delta is null or delta=0 or award_source is null
    or award_source not in ('match_reward','admin_grant','purchase','correction','daily_reward','achievement')
    or (event_reference is not null and char_length(event_reference) not between 1 and 128) then
    raise exception using errcode='22023',message='Invalid coin transaction'; end if;
 select p.coins into previous from public.profiles p where p.id=target_user for update;
 if not found then raise exception using errcode='22023',message='Profile not found'; end if;
 next_balance:=previous::numeric+delta::numeric;
 if next_balance<0 or next_balance>9223372036854775807::numeric then raise exception using errcode='22003',message='Coin balance outside bigint range'; end if;
 insert into public.coin_transactions(user_id,amount,source,reference_id,balance_after)
 values(target_user,delta,award_source,event_reference,next_balance::bigint) returning id into written;
 update public.profiles p set coins=next_balance::bigint where p.id=target_user;
 return query select written,next_balance::bigint;
end $$;
revoke all on function dominonline_private.apply_coins(uuid,bigint,text,text) from public,anon,authenticated,service_role;
grant execute on function dominonline_private.apply_coins(uuid,bigint,text,text) to service_role;

create function dominonline_private.register_match_reward(target_user uuid,completed_match uuid,match_mode text,xp_source text)
returns uuid language plpgsql security invoker set search_path='' as $$
declare event_uuid uuid; coin_source text;
begin
 if target_user is null or completed_match is null or xp_source is null then raise exception using errcode='22023',message='Invalid verified completion'; end if;
 coin_source:=case match_mode when 'vs_computer' then 'vs_computer_complete' when 'online' then 'online_match_complete' when 'tournament' then 'tournament_match_complete' else null end;
 if coin_source is null then raise exception using errcode='22023',message='Invalid match mode'; end if;
 insert into public.match_reward_events(user_id,match_id,mode,xp_rule_source,coin_rule_source)
 values(target_user,completed_match,match_mode,xp_source,coin_source)
 on conflict(user_id,match_id) do nothing returning id into event_uuid;
 if event_uuid is null then
  select e.id into event_uuid from public.match_reward_events e where e.user_id=target_user and e.mode=match_mode and e.match_id=completed_match and e.xp_rule_source=xp_source;
  if event_uuid is null then raise exception using errcode='22023',message='Completion source conflict'; end if;
 end if;
 return event_uuid;
end $$;
revoke all on function dominonline_private.register_match_reward(uuid,uuid,text,text) from public,anon,authenticated,service_role;
grant execute on function dominonline_private.register_match_reward(uuid,uuid,text,text) to service_role;

create function dominonline_private.claim_own_match_reward(reward_event uuid,reward_choice text)
returns jsonb language plpgsql security definer set search_path='' as $$
declare caller uuid:=auth.uid(); event_row public.match_reward_events%rowtype;
 xp_rule public.xp_reward_rules%rowtype; coin_rule public.coin_reward_rules%rowtype;
 desired_state text; xp_source text; awarded_coins bigint; before_level integer; duplicate boolean:=false;
begin
 if caller is null then raise exception using errcode='42501',message='Authentication required'; end if;
 if reward_event is null or reward_choice is null or reward_choice not in ('normal','rewarded') then raise exception using errcode='22023',message='Invalid reward choice'; end if;
 select e.* into event_row from public.match_reward_events e where e.id=reward_event and e.user_id=caller for update;
 if not found then raise exception using errcode='42501',message='Reward event unavailable'; end if;
 desired_state:=case reward_choice when 'normal' then 'normal_claimed' else 'rewarded_claimed' end;
 if event_row.reward_state<> 'pending' then
  if event_row.reward_state<>desired_state then raise exception using errcode='P0001',message='reward_outcome_conflict'; end if;
  duplicate:=true;
 else
  select r.* into xp_rule from public.xp_reward_rules r where r.source=event_row.xp_rule_source for share;
  select r.* into coin_rule from public.coin_reward_rules r where r.source=event_row.coin_rule_source for share;
  if not xp_rule.enabled or not coin_rule.enabled then raise exception using errcode='P0001',message='reward_rule_disabled'; end if;
  if reward_choice='rewarded' then
   if not coin_rule.rewarded_enabled then raise exception using errcode='P0001',message='reward_ad_unavailable'; end if;
   perform 1 from dominonline_private.rewarded_ad_verifications v
    where v.event_id=event_row.id and v.consumed_at is null and v.expires_at>clock_timestamp() for update;
   if not found then raise exception using errcode='P0001',message='reward_ad_unverified'; end if;
   awarded_coins:=coin_rule.rewarded_total_amount;
  else awarded_coins:=coin_rule.normal_amount; end if;
  -- All reward paths lock event, then profile. Coin and XP ledgers commit together.
  select p.level into before_level from public.profiles p where p.id=caller for update;
  xp_source:=case event_row.mode when 'vs_computer' then 'vs_computer' when 'online' then 'online_match' else 'tournament' end;
  if xp_rule.xp_amount>0 then perform dominonline_private.apply_xp(caller,xp_rule.xp_amount,xp_source,event_row.id::text); end if;
  perform dominonline_private.apply_coins(caller,awarded_coins,'match_reward',event_row.id::text);
  if reward_choice='rewarded' then update dominonline_private.rewarded_ad_verifications set consumed_at=clock_timestamp() where event_id=event_row.id; end if;
  update public.match_reward_events e set reward_state=desired_state,claimed_at=clock_timestamp(),
   xp_gained=xp_rule.xp_amount,coins_gained=awarded_coins,level_before=before_level,
   total_xp=p.xp,coin_balance=p.coins,level_after=p.level from public.profiles p
   where e.id=event_row.id and p.id=caller returning e.* into event_row;
 end if;
 return jsonb_build_object('event_id',event_row.id,'match_id',event_row.match_id,'user_id',caller,'reward_state',event_row.reward_state,
  'xp_gained',event_row.xp_gained,'coins_gained',event_row.coins_gained,'total_xp',event_row.total_xp,'coin_balance',event_row.coin_balance,
  'level_before',event_row.level_before,'level',event_row.level_after,'level_up',event_row.level_after>event_row.level_before,'duplicate',duplicate);
end $$;
alter function dominonline_private.claim_own_match_reward(uuid,text) owner to postgres;
revoke all on function dominonline_private.claim_own_match_reward(uuid,text) from public,anon,authenticated,service_role;
-- Narrow invoker wrapper exposes this capability; other private functions remain revoked.
grant usage on schema dominonline_private to authenticated;
grant execute on function dominonline_private.claim_own_match_reward(uuid,text) to authenticated;
create function public.claim_my_match_reward(reward_event uuid,reward_choice text) returns jsonb
language sql security invoker set search_path='' as $$ select dominonline_private.claim_own_match_reward(reward_event,reward_choice); $$;
revoke all on function public.claim_my_match_reward(uuid,text) from public,anon,authenticated,service_role;
grant execute on function public.claim_my_match_reward(uuid,text) to authenticated;

create function public.get_my_match_reward(completed_match uuid) returns jsonb
language plpgsql stable security invoker set search_path='' as $$
declare caller uuid:=auth.uid(); result jsonb;
begin
 if caller is null then raise exception using errcode='42501',message='Authentication required'; end if;
 select jsonb_build_object('event_id',e.id,'match_id',e.match_id,'user_id',e.user_id,'reward_state',e.reward_state,
  'normal_coins',c.normal_amount,'rewarded_total_coins',c.rewarded_total_amount,'xp_amount',x.xp_amount,
  'ad_available',false,'enabled',x.enabled and c.enabled) into result
 from public.match_reward_events e join public.coin_reward_rules c on c.source=e.coin_rule_source
 join public.xp_reward_rules x on x.source=e.xp_rule_source where e.user_id=caller and e.match_id=completed_match;
 if result is null then raise exception using errcode='P0001',message='reward_completion_unverified'; end if;
 return result;
end $$;
revoke all on function public.get_my_match_reward(uuid) from public,anon,authenticated,service_role;
grant execute on function public.get_my_match_reward(uuid) to authenticated;

comment on table public.match_reward_events is 'Only trusted backend-verified completions may be registered. Client/local match outcomes are not evidence. One mutually exclusive coin outcome and one XP rule per match.';
comment on table dominonline_private.rewarded_ad_verifications is 'Backend verifier integration pending. Never accept client ad attestations. Automated proofs exist only in rollback tests; rewarded_enabled defaults false.';
comment on function public.get_my_match_reward(uuid) is 'Own verified event lookup; no event creation or client amount. Ad UI unavailable until real provider integration.';
commit;
