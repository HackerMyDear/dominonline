-- Economy hardening (2026-11-29, I8 + I10):
--   * I10: Offline (vs computer) matches keep their daily coin/XP cap (15/day, 10 coins / 5 XP),
--     and small achievements (< 100 coins) keep counting offline play. Achievements paying 100
--     coins or more now require server-verified online matches (online_only = true), and streak
--     achievements require consecutive wins in chronological order (min_streak). Already-claimed
--     achievements are never revoked.
--   * I8: Add list_my_pending_match_rewards() so clients can recover any unclaimed online match
--     rewards on sign-in or returning to the main menu.
begin;

alter table public.achievement_definitions
    add column min_streak integer not null default 0 check (min_streak between 0 and 1000);

update public.achievement_definitions
set online_only = true
where coins >= 100;

update public.achievement_definitions d
set min_streak = v.streak
from (values ('streak_3', 3), ('streak_10', 10)) as v(achievement_key, streak)
where d.achievement_key = v.achievement_key;

alter table public.achievement_definitions
    add constraint achievement_definitions_high_payout_online
    check (coins < 100 or online_only);

-- Longest consecutive win streak in chronological order across the same match sources as
-- dominonline_private.completed_play_record (20261122150000_friends_vs_bots_daily_limit.sql).
create or replace function dominonline_private.best_win_streak(
    p_user uuid,
    p_since timestamptz default null,
    p_online_only boolean default false
)
returns bigint
language sql stable security invoker set search_path = '' as $$
    with history as (
        select e.xp_rule_source in ('online_match_win', 'tournament_win') as won,
               coalesce(r.completed_at, e.created_at) as played_at,
               e.created_at as recorded_at,
               e.id::text as sort_id
        from public.match_reward_events e
        left join dominonline_private.online_match_results r on r.match_id = e.match_id
        where e.user_id = p_user
          and (e.mode = 'online' or (e.mode = 'tournament' and not p_online_only))
          and (p_since is null or e.created_at >= p_since)
        union all
        select o.won,
               o.finished_at as played_at,
               o.finished_at as recorded_at,
               o.id::text as sort_id
        from dominonline_private.offline_matches o
        where o.user_id = p_user
          and o.status = 'finished'
          and not p_online_only
          and (p_since is null or o.finished_at >= p_since)
        union all
        select f.won,
               coalesce(r.completed_at, f.recorded_at) as played_at,
               f.recorded_at as recorded_at,
               f.match_id::text as sort_id
        from dominonline_private.fvb_match_players f
        left join dominonline_private.online_match_results r on r.match_id = f.match_id
        where f.user_id = p_user
          and not f.paid
          and (p_since is null or f.recorded_at >= p_since)
    ),
    numbered as (
        select coalesce(h.won, false) as won,
               sum(case when coalesce(h.won, false) then 0 else 1 end)
                   over (order by h.played_at, h.recorded_at, h.sort_id rows unbounded preceding) as grp
        from history h
    ),
    runs as (
        select count(*) as run_len
        from numbered
        where won
        group by grp
    )
    select coalesce(max(run_len), 0)::bigint from runs;
$$;

-- Latest body from 20261122120100_verified_achievement_task_claims.sql, updated to also enforce
-- consecutive win streaks (min_streak) while preserving already-claimed achievements.
create or replace function public.claim_achievement(p_achievement_key text)
returns jsonb language plpgsql security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    badge public.achievement_definitions;
    played bigint;
    won bigint;
    streak bigint := 0;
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
    if badge.min_streak > 0 then
        streak := dominonline_private.best_win_streak(caller, null, badge.online_only);
    end if;
    if played < badge.min_matches or won < badge.min_wins or streak < badge.min_streak then
        return jsonb_build_object('error', 'achievement_not_earned', 'key', badge.achievement_key, 'online_only', badge.online_only,
            'matches', played, 'matches_needed', badge.min_matches,
            'wins', won, 'wins_needed', badge.min_wins,
            'streak', streak, 'streak_needed', badge.min_streak);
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

create index if not exists match_reward_events_user_pending_online_idx
    on public.match_reward_events(user_id, created_at desc)
    where mode = 'online' and reward_state = 'pending';

-- Returns up to 20 unclaimed online match rewards for the signed-in caller from the last 30 days.
create or replace function public.list_my_pending_match_rewards()
returns jsonb language plpgsql stable security definer set search_path = '' as $$
declare
    caller uuid := dominonline_private.daily_caller();
    items jsonb;
begin
    if caller is null then
        return jsonb_build_object('error', 'reward_auth_required');
    end if;
    select coalesce(jsonb_agg(s.item order by s.created_at desc, s.id desc), '[]'::jsonb)
      into items
      from (
          select e.id, e.created_at,
                 jsonb_build_object(
                     'id', e.id,
                     'match_id', e.match_id,
                     'coins', c.normal_amount,
                     'xp', x.xp_amount,
                     'created_at', e.created_at
                 ) as item
            from public.match_reward_events e
            join public.coin_reward_rules c on c.source = e.coin_rule_source
            join public.xp_reward_rules x on x.source = e.xp_rule_source
           where e.user_id = caller
             and e.mode = 'online'
             and e.reward_state = 'pending'
             and e.created_at >= now() - interval '30 days'
             and c.enabled and x.enabled
           order by e.created_at desc, e.id desc
           limit 20
      ) s;
    return jsonb_build_object('rewards', items);
end;
$$;

revoke all on function dominonline_private.best_win_streak(uuid, timestamptz, boolean)
    from public, anon, authenticated, service_role;
revoke all on function public.claim_achievement(text), public.list_my_pending_match_rewards()
    from public, anon, authenticated, service_role;
grant execute on function public.claim_achievement(text), public.list_my_pending_match_rewards()
    to authenticated;

notify pgrst, 'reload schema';
commit;
