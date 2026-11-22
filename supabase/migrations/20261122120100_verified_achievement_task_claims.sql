-- Audit 2026-11-22 (1.4): claim_achievement and claim_daily_task paid whatever the client
-- reported, so a fresh account could claim all 12 achievements (1,825 coins) and the day's
-- tasks within seconds and move the coins out with gift_cosmetic.
--
-- Every claim now needs matches the server recorded (decided 2026-11-22: offline play counts):
--   * online and tournament matches: match_reward_events written by the Worker / match server;
--   * offline matches: dominonline_private.offline_matches finished through
--     finish_offline_match (3-minute minimum, 20261122120050), paid or past the daily cap.
-- Requirements (min_matches, min_wins, online_only):
--   * regular_25, streak_3, streak_10 and online_10 are checked exactly; online_10 and the
--     play_online task count online matches only;
--   * hand-level achievements (closes, fish, big hand) need recorded matches that grow with
--     the reward; win achievements need recorded wins;
--   * daily tasks count matches of that Baku day: play_matches and win_match exactly, the
--     hand tasks at least one match.
-- Offline wins are the client's word (behind the 3-minute rule); they never pay coins directly.
-- The client still decides that a hand-level achievement is complete; the server decides
-- whether the account has the recorded play to be paid for it.
-- gift_cosmetic (the only way to move coin value to another account) now needs 5 completed
-- online matches; account age and offline matches do not count there.
begin;

alter table public.achievement_definitions
    add column min_matches integer not null default 0 check (min_matches between 0 and 1000),
    add column min_wins integer not null default 0 check (min_wins between 0 and 1000),
    add column online_only boolean not null default false;
update public.achievement_definitions d set min_matches = v.matches, min_wins = v.wins, online_only = v.online
from (values ('first_win', 1, 1, false), ('domino_close', 1, 0, false), ('fish', 1, 0, false),
             ('blitz_win', 1, 1, false), ('dry_win', 1, 1, false), ('big_hand', 2, 0, false),
             ('legend', 3, 1, false), ('streak_3', 3, 3, false), ('closer_50', 10, 0, false),
             ('streak_10', 10, 10, false), ('regular_25', 25, 0, false), ('online_10', 10, 0, true))
     as v(achievement_key, matches, wins, online)
where d.achievement_key = v.achievement_key;
-- Achievements added later must state their own requirement.
alter table public.achievement_definitions alter column min_matches drop default;

alter table public.daily_task_definitions
    add column min_matches_today integer not null default 1 check (min_matches_today between 1 and 100),
    add column min_wins_today integer not null default 0 check (min_wins_today between 0 and 100),
    add column online_only boolean not null default false;
update public.daily_task_definitions set min_matches_today = target where task_key = 'play_matches';
update public.daily_task_definitions set min_wins_today = target where task_key = 'win_match';
update public.daily_task_definitions set min_matches_today = target, online_only = true where task_key = 'play_online';

-- Online (Worker) matches and wins the server recorded for a player, optionally since a moment.
-- Used by the gift gate, which must not be passable with offline play.
create function dominonline_private.online_play_record(p_user uuid, p_since timestamptz default null)
returns table(matches bigint, wins bigint)
language sql stable security invoker set search_path = '' as $$
    select count(*), count(*) filter (where e.xp_rule_source = 'online_match_win')
    from public.match_reward_events e
    where e.user_id = p_user and e.mode = 'online' and (p_since is null or e.created_at >= p_since);
$$;

-- Every server-recorded completed match: online and tournament reward events plus finished
-- offline matches (paid or not). Paid offline matches also have a vs_computer reward event,
-- which is skipped here so they are not counted twice.
create function dominonline_private.completed_play_record(p_user uuid, p_since timestamptz default null,
    p_online_only boolean default false)
returns table(matches bigint, wins bigint)
language sql stable security invoker set search_path = '' as $$
    select sum(x.matches)::bigint, sum(x.wins)::bigint from (
        select count(*) as matches,
               count(*) filter (where e.xp_rule_source in ('online_match_win', 'tournament_win')) as wins
        from public.match_reward_events e
        where e.user_id = p_user and (e.mode = 'online' or (e.mode = 'tournament' and not p_online_only))
          and (p_since is null or e.created_at >= p_since)
        union all
        select count(*), count(*) filter (where o.won)
        from dominonline_private.offline_matches o
        where o.user_id = p_user and o.status = 'finished' and not p_online_only
          and (p_since is null or o.finished_at >= p_since)) x;
$$;

create function dominonline_private.baku_day_start(p_day date) returns timestamptz
language sql immutable set search_path = '' as $$
    select p_day::timestamp at time zone 'Asia/Baku';
$$;

create or replace function public.claim_daily_task(p_task_key text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    today date := dominonline_private.baku_today();
    task public.daily_task_definitions;
    played bigint;
    won bigint;
    inserted boolean := false;
    balance bigint;
begin
    if caller is null then return jsonb_build_object('error', 'daily_auth_required'); end if;
    select t.* into task from dominonline_private.todays_tasks(today) t where t.task_key = p_task_key;
    if task.task_key is null then return jsonb_build_object('error', 'daily_task_not_today'); end if;
    if exists (select 1 from dominonline_private.daily_task_claims c
               where c.user_id = caller and c.task_day = today and c.task_key = task.task_key) then
        return jsonb_build_object('already_claimed', true, 'key', task.task_key);
    end if;
    select r.matches, r.wins into played, won
    from dominonline_private.completed_play_record(caller, dominonline_private.baku_day_start(today), task.online_only) r;
    if played < task.min_matches_today or won < task.min_wins_today then
        return jsonb_build_object('error', 'daily_task_not_earned', 'key', task.task_key, 'online_only', task.online_only,
            'matches_today', played, 'matches_needed', task.min_matches_today,
            'wins_today', won, 'wins_needed', task.min_wins_today);
    end if;
    insert into dominonline_private.daily_task_claims(user_id, task_day, task_key)
    values (caller, today, task.task_key)
    on conflict do nothing
    returning true into inserted;
    if not coalesce(inserted, false) then
        return jsonb_build_object('already_claimed', true, 'key', task.task_key);
    end if;
    select a.coin_balance into balance
    from dominonline_private.apply_coins(caller, task.coins, 'daily_reward', 'task:' || today::text || ':' || task.task_key) a;
    return jsonb_build_object('claimed', true, 'key', task.task_key, 'coins', task.coins, 'coin_balance', balance);
end;
$$;

create or replace function public.claim_achievement(p_achievement_key text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    badge public.achievement_definitions;
    played bigint;
    won bigint;
    inserted boolean := false;
    balance bigint;
begin
    if caller is null then return jsonb_build_object('error', 'daily_auth_required'); end if;
    select d.* into badge from public.achievement_definitions d where d.achievement_key = p_achievement_key and d.enabled;
    if badge.achievement_key is null then return jsonb_build_object('error', 'achievement_unknown'); end if;
    if exists (select 1 from dominonline_private.achievement_claims c
               where c.user_id = caller and c.achievement_key = badge.achievement_key) then
        return jsonb_build_object('already_claimed', true, 'key', badge.achievement_key);
    end if;
    select r.matches, r.wins into played, won
    from dominonline_private.completed_play_record(caller, null, badge.online_only) r;
    if played < badge.min_matches or won < badge.min_wins then
        return jsonb_build_object('error', 'achievement_not_earned', 'key', badge.achievement_key, 'online_only', badge.online_only,
            'matches', played, 'matches_needed', badge.min_matches,
            'wins', won, 'wins_needed', badge.min_wins);
    end if;
    insert into dominonline_private.achievement_claims(user_id, achievement_key)
    values (caller, badge.achievement_key)
    on conflict do nothing
    returning true into inserted;
    if not coalesce(inserted, false) then
        return jsonb_build_object('already_claimed', true, 'key', badge.achievement_key);
    end if;
    select a.coin_balance into balance
    from dominonline_private.apply_coins(caller, badge.coins, 'achievement', 'ach:' || badge.achievement_key) a;
    return jsonb_build_object('claimed', true, 'key', badge.achievement_key, 'coins', badge.coins, 'coin_balance', balance);
end;
$$;

-- Same body as 20261008200803_gifting_shop_foundation.sql plus the new-sender gate
-- (only for new sends; replays of completed gifts still return their receipt).
create or replace function dominonline_private.gift_cosmetic(recipient_username text,cosmetic_key text,gift_reference uuid,gift_message text default null)
returns jsonb language plpgsql security definer set search_path='' as $$
declare
 who uuid:=auth.uid(); recipient uuid; sender public.profiles%rowtype; item public.cosmetic_items%rowtype;
 old public.gift_transactions%rowtype; owned public.player_inventory%rowtype;
 clean_name text:=lower(btrim(recipient_username)); clean_message text:=nullif(btrim(gift_message),'');
 grant_result jsonb; debit_id uuid; balance bigint; gift_id uuid:=gen_random_uuid();
begin
 if who is null then raise exception 'gift_auth_required'; end if;
 if gift_reference is null or gift_reference='00000000-0000-0000-0000-000000000000' then raise exception 'gift_invalid_reference'; end if;
 if clean_name is null or clean_name!~'^[a-z0-9_]{3,20}$' then raise exception 'gift_invalid_username'; end if;
 if length(clean_message)>80 or clean_message~'[[:cntrl:]<>]' then raise exception 'gift_invalid_message'; end if;
 select id into recipient from public.profiles where lower(username)=clean_name;
 select * into old from public.gift_transactions where sender_user_id=who and request_id=gift_reference;
 if old.id is not null then recipient:=old.recipient_user_id; end if;
 if recipient is null then raise exception 'gift_recipient_not_found'; end if;
 perform p.id from public.profiles p where p.id in(who,recipient) order by p.id for update;
 select * into sender from public.profiles where id=who;
 if sender.id is null then raise exception 'gift_auth_required'; end if;
 select * into old from public.gift_transactions where sender_user_id=who and request_id=gift_reference;
 if old.id is not null then
  if old.recipient_username<>clean_name or old.item_key is distinct from cosmetic_key or old.message is distinct from clean_message then raise exception 'gift_reference_conflict'; end if;
  if old.status<>'completed' then raise exception 'gift_not_completed'; end if;
  return dominonline_private.gift_receipt(old,true);
 end if;
 if who=recipient then raise exception 'gift_self_denied'; end if;
 -- Sender gate (audit 1.4): 5 completed online matches; account age does not count
 -- (main session decision 2026-11-22; 20261122130300 states the same rule again).
 if (select r.matches from dominonline_private.online_play_record(who) r)<5 then
  raise exception 'gift_sender_too_new';
 end if;
 select * into item from public.cosmetic_items where item_key=cosmetic_key for share;
 if item.id is null or not item.is_active or not exists(select 1 from public.cosmetic_categories c where c.category=item.category and c.is_active) then raise exception 'gift_item_unavailable'; end if;
 if not item.is_giftable or not item.is_purchasable_with_coins or item.coin_price is null or item.is_admin_grant_only
  or (item.is_tournament_exclusive and not item.allow_tournament_coin_purchase) then raise exception 'gift_not_giftable'; end if;
 if sender.level<item.required_level then raise exception 'gift_level_required'; end if;
 select * into owned from public.player_inventory where user_id=recipient and item_id=item.id for update;
 if owned.id is not null and (owned.expires_at is null or owned.expires_at>now()) and not item.is_stackable then raise exception 'gift_already_owned'; end if;
 if owned.id is not null and item.is_stackable and (owned.quantity=2147483647 or (item.max_owned is not null and owned.quantity>=item.max_owned)) then raise exception 'gift_quantity_limit'; end if;
 if sender.coins<item.coin_price then raise exception 'gift_insufficient_coins'; end if;
 perform dominonline_private.gift_throttle(who,'send',5);
 balance:=sender.coins;
 if item.coin_price>0 then
  select transaction_id,coin_balance into debit_id,balance from dominonline_private.apply_coins(who,-item.coin_price,'purchase','gift:'||gift_reference::text);
 end if;
 grant_result:=dominonline_private.grant_cosmetic(recipient,cosmetic_key,'gift',gift_id::text,1,null);
 insert into public.gift_transactions(id,sender_user_id,recipient_user_id,item_id,item_key,recipient_username,
 coin_cost,coin_balance,coin_transaction_id,inventory_id,status,request_id,message,completed_at)
 values(gift_id,who,recipient,item.id,item.item_key,clean_name,item.coin_price,balance,debit_id,
 (grant_result->>'inventory_id')::uuid,'completed',gift_reference,clean_message,now()) returning * into old;
 return dominonline_private.gift_receipt(old,false);
end $$;

revoke all on function dominonline_private.online_play_record(uuid, timestamptz),
    dominonline_private.completed_play_record(uuid, timestamptz, boolean), dominonline_private.baku_day_start(date)
    from public, anon, authenticated, service_role;
notify pgrst, 'reload schema';
commit;
