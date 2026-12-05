-- Computer ladder rewards, 2026-11-29 (owner's request): every level is open on the client and
-- each level pays its own coins and XP. The client sends the level when the offline match begins
-- (begin_offline_match(p_level)); finish_offline_match copies it onto the reward event and
-- claim_own_match_reward pays the level's amounts. A loss pays a small flat amount so winning
-- the harder level is what pays. The old begin_offline_match() stays for older app versions
-- and keeps the base vs_computer_complete rule (10 coins / 5 XP).
-- Amounts (win coins / win XP): L1 10/5, L2 12/6, L3 14/7, L4 16/8, L5 18/10, L6 21/12, L7 25/15;
-- loss 5 coins / 3 XP. Mirrored in Source/Dominonline/DominoComputerLevels.cpp (display only).
begin;

create table public.computer_level_rewards (
    level smallint primary key check (level between 1 and 7),
    win_coins integer not null check (win_coins > 0),
    win_xp integer not null check (win_xp >= 0),
    loss_coins integer not null check (loss_coins > 0),
    loss_xp integer not null check (loss_xp >= 0),
    check (win_coins >= loss_coins and win_xp >= loss_xp)
);
insert into public.computer_level_rewards(level, win_coins, win_xp, loss_coins, loss_xp) values
    (1, 10, 5, 5, 3), (2, 12, 6, 5, 3), (3, 14, 7, 5, 3), (4, 16, 8, 5, 3),
    (5, 18, 10, 5, 3), (6, 21, 12, 5, 3), (7, 25, 15, 5, 3);
alter table public.computer_level_rewards enable row level security;
revoke all on public.computer_level_rewards from public, anon, authenticated, service_role;
grant select on public.computer_level_rewards to authenticated;
grant select, insert, update, delete on public.computer_level_rewards to service_role;
create policy computer_level_rewards_read on public.computer_level_rewards for select to authenticated using (true);

alter table dominonline_private.offline_matches
    add column computer_level smallint check (computer_level between 1 and 7);
alter table public.match_reward_events
    add column computer_level smallint check (computer_level between 1 and 7),
    add column computer_won boolean,
    add constraint match_reward_events_computer_level_mode
        check (computer_level is null or (mode = 'vs_computer' and computer_won is not null));

create function public.begin_offline_match(p_level integer)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    created dominonline_private.offline_matches;
begin
    if caller is null then return jsonb_build_object('error', 'offline_auth_required'); end if;
    if p_level is null or p_level < 1 or p_level > 7 then return jsonb_build_object('error', 'offline_level_invalid'); end if;
    perform 1 from public.profiles p where p.id = caller for update;
    update dominonline_private.offline_matches m set status = 'cancelled'
    where m.user_id = caller and m.status = 'open';
    insert into dominonline_private.offline_matches(user_id, computer_level) values (caller, p_level::smallint)
    returning * into created;
    return jsonb_build_object('match_id', created.id, 'started_at', created.started_at, 'computer_level', created.computer_level);
end;
$$;
revoke all on function public.begin_offline_match(integer) from public, anon, authenticated, service_role;
grant execute on function public.begin_offline_match(integer) to authenticated;

create or replace function public.finish_offline_match(p_match uuid, p_won boolean)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    m dominonline_private.offline_matches;
    finished_now timestamptz;
    day_start timestamptz;
    paid_today integer;
    event_id uuid;
begin
    if caller is null then return jsonb_build_object('error', 'offline_auth_required'); end if;
    if p_match is null or p_won is null then return jsonb_build_object('error', 'offline_match_invalid'); end if;
    -- Lock order: profile, then match (begin_offline_match, apply_coins and friends_vs_bots
    -- results lock the profile too).
    perform 1 from public.profiles p where p.id = caller for update;
    select * into m from dominonline_private.offline_matches x where x.id = p_match for update;
    if m.id is null or m.user_id <> caller then return jsonb_build_object('error', 'offline_match_not_found'); end if;
    if m.status = 'finished' then
        return jsonb_build_object('finished', true, 'duplicate', true, 'match_id', m.id, 'won', m.won,
            'rewarded', m.rewarded, 'reward_event_id', m.reward_event_id);
    end if;
    if m.status = 'cancelled' then return jsonb_build_object('error', 'offline_match_cancelled'); end if;
    finished_now := clock_timestamp();
    if m.status = 'expired' or finished_now - m.started_at > interval '2 hours' then
        update dominonline_private.offline_matches x set status = 'expired' where x.id = m.id;
        return jsonb_build_object('error', 'offline_match_expired');
    end if;
    if finished_now - m.started_at < interval '3 minutes' then
        return jsonb_build_object('error', 'offline_match_too_short',
            'seconds_left', ceil(extract(epoch from (m.started_at + interval '3 minutes' - finished_now)))::integer);
    end if;
    day_start := dominonline_private.baku_today()::timestamp at time zone 'Asia/Baku';
    paid_today := dominonline_private.daily_paid_matches(caller, day_start);
    if paid_today < 15 then
        event_id := dominonline_private.register_match_reward(caller, m.id, 'vs_computer', 'vs_computer_complete');
    end if;
    if event_id is not null and m.computer_level is not null then
        update public.match_reward_events e set computer_level = m.computer_level, computer_won = p_won
        where e.id = event_id and e.reward_state = 'pending';
    end if;
    update dominonline_private.offline_matches x
    set status = 'finished', finished_at = finished_now, won = p_won,
        rewarded = event_id is not null, reward_event_id = event_id
    where x.id = m.id;
    return jsonb_build_object('finished', true, 'duplicate', false, 'match_id', m.id, 'won', p_won,
        'computer_level', m.computer_level,
        'rewarded', event_id is not null, 'reward_event_id', event_id,
        'paid_today', paid_today + case when event_id is null then 0 else 1 end, 'daily_paid_limit', 15);
end;
$$;


create or replace function dominonline_private.claim_own_match_reward(reward_event uuid, reward_choice text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := auth.uid();
    event_row public.match_reward_events%rowtype;
    xp_rule public.xp_reward_rules%rowtype;
    coin_rule public.coin_reward_rules%rowtype;
    desired_state text;
    xp_source text;
    awarded_coins bigint;
    before_level integer;
    duplicate boolean := false;
    xp_amount bigint;
    level_reward public.computer_level_rewards%rowtype;
begin
    if caller is null or dominonline_private.is_caller_anonymous() then
        raise exception using errcode = '42501', message = 'Authentication required';
    end if;
    if dominonline_private.is_user_banned(caller) then
        raise exception using errcode = '42501', message = 'player_banned';
    end if;
    if reward_event is null or reward_choice is null or reward_choice not in ('normal', 'rewarded') then
        raise exception using errcode = '22023', message = 'Invalid reward choice';
    end if;
    select e.* into event_row from public.match_reward_events e where e.id = reward_event and e.user_id = caller for update;
    if not found then raise exception using errcode = '42501', message = 'Reward event unavailable'; end if;
    desired_state := case reward_choice when 'normal' then 'normal_claimed' else 'rewarded_claimed' end;
    if event_row.reward_state <> 'pending' then
        if event_row.reward_state <> desired_state then raise exception using errcode = 'P0001', message = 'reward_outcome_conflict'; end if;
        duplicate := true;
    else
        select r.* into xp_rule from public.xp_reward_rules r where r.source = event_row.xp_rule_source for share;
        select r.* into coin_rule from public.coin_reward_rules r where r.source = event_row.coin_rule_source for share;
        if not xp_rule.enabled or not coin_rule.enabled then raise exception using errcode = 'P0001', message = 'reward_rule_disabled'; end if;
        if reward_choice = 'rewarded' then
            if not coin_rule.rewarded_enabled then raise exception using errcode = 'P0001', message = 'reward_ad_unavailable'; end if;
            perform 1 from dominonline_private.rewarded_ad_verifications v
            where v.event_id = event_row.id and v.consumed_at is null and v.expires_at > clock_timestamp() for update;
            if not found then raise exception using errcode = 'P0001', message = 'reward_ad_unverified'; end if;
            awarded_coins := coin_rule.rewarded_total_amount;
        else
            awarded_coins := coin_rule.normal_amount;
        end if;
        xp_amount := xp_rule.xp_amount;
        -- Computer ladder: each level pays its own amounts (win or loss), 20261129190000.
        if event_row.mode = 'vs_computer' and event_row.computer_level is not null then
            select r.* into level_reward from public.computer_level_rewards r where r.level = event_row.computer_level;
            if found then
                awarded_coins := case when event_row.computer_won then level_reward.win_coins else level_reward.loss_coins end;
                xp_amount := case when event_row.computer_won then level_reward.win_xp else level_reward.loss_xp end;
            end if;
        end if;
        select p.level into before_level from public.profiles p where p.id = caller for update;
        xp_source := case event_row.mode when 'vs_computer' then 'vs_computer' when 'online' then 'online_match' else 'tournament' end;
        if xp_amount > 0 then perform dominonline_private.apply_xp(caller, xp_amount, xp_source, event_row.id::text); end if;
        perform dominonline_private.apply_coins(caller, awarded_coins, 'match_reward', event_row.id::text);
        if reward_choice = 'rewarded' then update dominonline_private.rewarded_ad_verifications set consumed_at = clock_timestamp() where event_id = event_row.id; end if;
        update public.match_reward_events e set reward_state = desired_state, claimed_at = clock_timestamp(),
            xp_gained = xp_amount, coins_gained = awarded_coins, level_before = before_level,
            total_xp = p.xp, coin_balance = p.coins, level_after = p.level
        from public.profiles p
        where e.id = event_row.id and p.id = caller returning e.* into event_row;
    end if;
    return jsonb_build_object('event_id', event_row.id, 'match_id', event_row.match_id, 'user_id', caller, 'reward_state', event_row.reward_state,
        'xp_gained', event_row.xp_gained, 'coins_gained', event_row.coins_gained, 'total_xp', event_row.total_xp, 'coin_balance', event_row.coin_balance,
        'level_before', event_row.level_before, 'level', event_row.level_after, 'level_up', event_row.level_after > event_row.level_before, 'duplicate', duplicate);
end;
$$;


notify pgrst, 'reload schema';
commit;
